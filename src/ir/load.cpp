#include "ir/load.h"
#include "ir/low_bits.h"
#include "ir/mutex.h"
#include "ir/address_integers.h"
#include "ir/callee.h"
#include "ir/debug.h"
#include "ir/guarded_range.h"
#include "ir/pass_analyses.h"
#include "ir/recurrent.h"
#include "ir/sanitizer.h"
#include "util/assert.h"
#include "util/log.h"
#include "util/unsupported.h"

#include <csignal>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/DepthFirstIterator.h>
#include <llvm/ADT/Hashing.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/ADT/StringSwitch.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/CaptureTracking.h>
#include <llvm/Analysis/CycleAnalysis.h>
#include <llvm/Analysis/DemandedBits.h>
#include <llvm/Analysis/InstSimplifyFolder.h>
#include <llvm/Analysis/LazyValueInfo.h>
#include <llvm/Analysis/AliasAnalysis.h>
#include <llvm/Analysis/Loads.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/SimplifyQuery.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/AttributeMask.h>
#include <llvm/IR/Attributes.h>
#include <llvm/IR/DIBuilder.h>
#include <llvm/IR/DebugInfo.h>
#include <llvm/IR/DebugProgramInstruction.h>
#include <llvm/IR/ConstantFPRange.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/PatternMatch.h>
#include <llvm/IR/ReplaceConstant.h>
#include <llvm/IR/ValueHandle.h>
#include <llvm/IR/Verifier.h>
#include <llvm/ADT/StringSet.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Linker/Linker.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Regex.h>
#include <llvm/Support/KnownBits.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>
#include <llvm/Transforms/Utils/Local.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Scalar/TailRecursionElimination.h>
#include <llvm/Transforms/Scalar/CorrelatedValuePropagation.h>
#include <llvm/Transforms/InstCombine/InstCombine.h>
#include <llvm/Transforms/Utils/FixIrreducible.h>
#include <llvm/Transforms/Utils/Local.h>
#include <llvm/Transforms/Utils/LowerSwitch.h>
#include <llvm/Transforms/Utils/ValueMapper.h>
#include <llvm/Transforms/Utils/PromoteMemToReg.h>

#include <map>
#include <set>

using namespace llvm;

namespace vereda::ir {

bool needsThreadModel(const Module &module) {
  const Function *spawn = module.getFunction("pthread_create");
  if (spawn && hasLibrarySemantics(*spawn) && !spawn->use_empty()) return true;
  // pthread_exit runs key destructors even when main is the only thread.
  // An ordinary return from main ends the process without that cleanup.
  auto used = [&](StringRef name) {
    const Function *fn = module.getFunction(name);
    return fn && fn->isDeclaration() && !fn->use_empty();
  };
  return used("pthread_exit") && used("pthread_key_create");
}

// Keep the check even when mem2reg or InstCombine removes an unused division.
static void checkDivisors(Module &m, const SmallPtrSetImpl<Function *> *only = nullptr) {
  for (Function &f : m) {
    if (only && !only->contains(&f))
      continue;
    SmallVector<Instruction *, 16> divisions;
    for (Instruction &i : instructions(f))
      if (i.getOpcode() == Instruction::SDiv || i.getOpcode() == Instruction::UDiv ||
          i.getOpcode() == Instruction::SRem || i.getOpcode() == Instruction::URem)
        divisions.push_back(&i);
    if (divisions.empty())
      continue;
    DominatorTree dt(f);
    // Inserting before a dominance query invalidates instruction ordering
    // and can force LLVM to renumber the entire block for the next query.
    SmallVector<Instruction *, 16> pending;
    for (Instruction *i : divisions) {
      Value *divisor = i->getOperand(1);
      // Clang's sanitizer or a source branch may already exclude zero here.
      if (isKnownNonZero(divisor, SimplifyQuery(m.getDataLayout(), &dt, nullptr, i,
                                               /*UseInstrInfo=*/false, /*CanUseUndef=*/false)))
        continue;
      pending.push_back(i);
    }
    for (Instruction *i : pending) {
      IRBuilder<> b(i);
      Value *divisor = i->getOperand(1);
      Value *ok;
      if (auto *vt = dyn_cast<FixedVectorType>(divisor->getType())) {
        ok = b.getTrue();
        for (unsigned lane = 0; lane < vt->getNumElements(); ++lane) {
          Value *element = b.CreateExtractElement(divisor, b.getInt32(lane));
          ok = b.CreateAnd(ok, b.CreateICmpNE(element, Constant::getNullValue(element->getType())));
        }
      } else {
        ok = b.CreateICmpNE(divisor, Constant::getNullValue(divisor->getType()));
        if (ok->getType()->isVectorTy())
          ok = b.CreateAndReduce(ok);
      }
      if (auto *c = dyn_cast<ConstantInt>(ok); c && c->isOne())
        continue;
      FunctionCallee check = m.getOrInsertFunction("__vereda_check_divisor", b.getVoidTy(), b.getInt1Ty());
      b.CreateCall(check, {ok});
    }
  }
}

// Clang folds a constant global subscript into a byte offset modulo the
// pointer width. Its array-bounds guard still sees the source index. Keep
// a failed guard when the resulting address is inside a global, where the
// ordinary memory check cannot see the bad index. Leave GEP instructions
// and ordinary out-of-object accesses to their existing checks.
static bool foldedGlobalAddress(BasicBlock *cont, const DataLayout &dl) {
  auto next = cont->getFirstNonPHIOrDbgOrLifetime();
  for (Value *operand : next->operands()) {
    if (!isa<Constant>(operand) || !operand->getType()->isPointerTy())
      continue;
    int64_t offset = 0;
    auto *g = dyn_cast<GlobalVariable>(GetPointerBaseWithConstantOffset(operand, offset, dl));
    if (g && offset >= 0 && g->getValueType()->isSized() &&
        uint64_t(offset) < dl.getTypeAllocSize(g->getValueType()).getKnownMinValue())
      return true;
  }
  return false;
}

// -fno-sanitize-merge gives each subscript its own trap block. Undo
// these splits before loop recognition and remove dead guard arithmetic.
static void lowerArrayGuards(Module &m, bool enabled) {
  auto *trap = m.getFunction("llvm.ubsantrap");
  if (!trap)
    return;
  SmallVector<CondBrInst *> guards;
  for (auto *u : trap->users()) {
    auto *call = dyn_cast<CallInst>(u);
    auto *code = call ? dyn_cast<ConstantInt>(call->getArgOperand(0)) : nullptr;
    if (!code || !code->equalsInt(18)) // OutOfBounds
      continue;
    auto *block = call->getParent();
    auto *pred = block->getSinglePredecessor();
    auto *br = pred ? dyn_cast<CondBrInst>(pred->getTerminator()) : nullptr;
    if (br && br->getSuccessor(1) == block && br->hasMetadata(LLVMContext::MD_nosanitize) &&
        block->size() == 2 && isa<UnreachableInst>(block->getTerminator()))
      guards.push_back(br);
  }
  for (auto *br : guards) {
    auto *cont = br->getSuccessor(0), *block = br->getSuccessor(1);
    Value *cond = br->getCondition();
    if (enabled && match(cond, PatternMatch::m_Zero()) &&
        foldedGlobalAddress(cont, m.getDataLayout())) {
      IRBuilder<> b(br);
      auto check = m.getOrInsertFunction("__vereda_check_memory_extent", b.getVoidTy(),
                                         b.getInt32Ty(), b.getInt32Ty());
      b.CreateCall(check, {b.getInt32(0), b.getInt32(3)});
    }
    UncondBrInst::Create(cont, br->getIterator())->setDebugLoc(br->getDebugLoc());
    br->eraseFromParent();
    DeleteDeadBlock(block);
    RecursivelyDeleteTriviallyDeadInstructions(cond);
    MergeBlockIntoPredecessor(cont);
  }
}

// C17 6.5.6p8 leaves pointer arithmetic that goes outside the array undefined,
// which clang states with a getelementptr's nusw (inbounds implies it) and nuw
// flags: an index times its element size, and the sum of those offsets, do
// not wrap the index type in the signed or the unsigned sense (LangRef,
// getelementptr). An offset that wraps can land back inside the object, where
// no bounds check sees it, and once stripUBAssumptions has dropped the flags
// the passes fold the wrap away. So before that, each flagged getelementptr
// whose offset may wrap gets a __vereda_check_memory_extent(fits, 2).
//
// The offset must not wrap either when added to the base pointer's own
// (LangRef's last rule for nusw): a[i][j] with i = -2^59 and j = -2^61 has
// two offsets of -2^63 that sum to 0. A nusw getelementptr's offset is
// added to the sum of the chain of nusw getelementptrs it is based on, down
// to a root that is not one, in a __vereda_check_offset(root, sum, offset):
// sum plus offset must not wrap, nor the root's own offset plus that. A root
// into an alloca or a global at a constant offset puts that offset in the
// sum and passes null, and the call goes only where the addition may wrap.
// Any other root, whose offset only the walker knows, gets the call where
// the result is not constant: a constant one wraps only from a pointer
// already far outside every object.
static void checkIndexWraps(Module &m) {
  const DataLayout &dl = m.getDataLayout();
  LLVMContext &ctx = m.getContext();
  auto *i32 = Type::getInt32Ty(ctx);
  auto *check = cast<Function>(
      m.getOrInsertFunction("__vereda_check_memory_extent", Type::getVoidTy(ctx), i32, i32)
          .getCallee());
  check->setDoesNotThrow(); // as the dereference check
  check->setOnlyAccessesInaccessibleMemory();
  Function *offsetCheck = nullptr;
  // A processed nusw getelementptr: its chain's root, null for an alloca or
  // a global, and its offset from it.
  DenseMap<Value *, std::pair<Value *, Value *>> chains;
  SmallVector<GetElementPtrInst *, 16> geps;
  for (Function &f : m)
    if (!f.isDeclaration()) // dominating bases first
      for (BasicBlock *block : ReversePostOrderTraversal<Function *>(&f))
        for (Instruction &i : *block)
          if (auto *g = dyn_cast<GetElementPtrInst>(&i);
              g && !g->getType()->isVectorTy() &&
              (g->hasNoUnsignedSignedWrap() || g->hasNoUnsignedWrap()))
            geps.push_back(g);
  for (GetElementPtrInst *g : geps) {
    bool nusw = g->hasNoUnsignedSignedWrap(), nuw = g->hasNoUnsignedWrap();
    unsigned bits = dl.getIndexTypeSizeInBits(g->getType());
    auto *index = IntegerType::get(ctx, bits);
    IRBuilder<InstSimplifyFolder> b(ctx, InstSimplifyFolder(dl));
    b.SetInsertPoint(g);
    Value *fits = nullptr, *sum = nullptr;
    auto require = [&](Value *holds) { fits = fits ? b.CreateAnd(fits, holds) : holds; };
    auto add = [&](Value *offset) {
      if (auto *c = dyn_cast<ConstantInt>(offset); c && c->isZero())
        return;
      if (sum) {
        for (auto [flag, id] : {std::pair(nusw, Intrinsic::sadd_with_overflow),
                                std::pair(nuw, Intrinsic::uadd_with_overflow)})
          if (flag)
            require(b.CreateNot(b.CreateExtractValue(b.CreateBinaryIntrinsic(id, sum, offset), 1)));
        offset = b.CreateAdd(sum, offset);
      }
      sum = offset;
    };
    bool sized = true;
    for (gep_type_iterator it = gep_type_begin(g), e = gep_type_end(g); it != e; ++it) {
      Value *x = it.getOperand();
      if (StructType *st = it.getStructTypeOrNull()) {
        uint64_t field = cast<ConstantInt>(x)->getZExtValue();
        add(ConstantInt::get(index, dl.getStructLayout(st)->getElementOffset(field)));
        continue;
      }
      TypeSize stride = it.getSequentialElementStride(dl);
      if (stride.isScalable()) {
        sized = false;
        break;
      }
      APInt scale(bits, stride.getFixedValue());
      // The truncation of a wider index keeps the value: the instruction's
      // own, or clang's of a C index wider than the pointer, which it names
      // idxprom (a subscript) or idx.ext (pointer plus integer, negated for
      // minus). A cast the program wrote is named conv, and may truncate.
      bool wider = x->getType()->getIntegerBitWidth() > bits;
      Value *wide = x, *low = x, *negated;
      auto *tr = dyn_cast<TruncInst>(
          match(x, PatternMatch::m_Neg(PatternMatch::m_Value(negated))) ? negated : x);
      if (tr && (tr->getName().starts_with("idxprom") || tr->getName().starts_with("idx.ext"))) {
        wide = tr->getOperand(0);
        low = tr;
      } else if (wider) {
        low = b.CreateTrunc(x, index);
      }
      if (wide != low) {
        if (nusw)
          require(b.CreateICmpEQ(b.CreateSExt(low, wide->getType()), wide));
        if (nuw)
          require(b.CreateICmpEQ(b.CreateZExt(low, wide->getType()), wide));
      }
      x = wider ? low : b.CreateSExt(x, index);
      if (scale.ugt(1)) { // x * scale fits for x in a range
        if (nusw) { // a bit wider: a scale of half the address space is no negative divisor
          APInt wide = scale.zext(bits + 1);
          for (auto [pred, limit] : {std::pair(ICmpInst::ICMP_SGE, APInt::getSignedMinValue(bits)),
                                     std::pair(ICmpInst::ICMP_SLE, APInt::getSignedMaxValue(bits))})
            require(b.CreateICmp(pred, x, b.getInt(limit.sext(bits + 1).sdiv(wide).trunc(bits))));
        }
        if (nuw)
          require(b.CreateICmpULE(x, b.getInt(APInt::getMaxValue(bits).udiv(scale))));
      }
      add(b.CreateMul(x, b.getInt(scale)));
    }
    if (!sized)
      continue;
    if (nusw) {
      Value *base = g->getPointerOperand(), *offset = sum ? sum : b.getInt(APInt(bits, 0));
      APInt constant(bits, 0);
      Value *root = base->stripAndAccumulateInBoundsConstantOffsets(dl, constant);
      if (auto it = chains.find(base); it != chains.end()) {
        std::tie(root, sum) = it->second;
      } else {
        sum = b.getInt(constant);
        if (isa<AllocaInst, Constant>(root))
          root = nullptr;
      }
      Value *total = b.CreateAdd(sum, offset);
      chains[g] = {root, total};
      if ((root && !isa<Constant>(total)) ||
          computeOverflowForSignedAdd(sum, offset, SimplifyQuery(dl, g)) !=
              OverflowResult::NeverOverflows) {
        if (!offsetCheck) {
          offsetCheck = cast<Function>(
              m.getOrInsertFunction("__vereda_check_offset", Type::getVoidTy(ctx),
                                    PointerType::getUnqual(ctx), index, index)
                  .getCallee());
          offsetCheck->setDoesNotThrow();
          offsetCheck->setOnlyAccessesInaccessibleMemory();
          offsetCheck->addParamAttr(0, Attribute::getWithCaptureInfo(ctx, CaptureInfo::none()));
        }
        Value *null = ConstantPointerNull::get(PointerType::getUnqual(ctx));
        b.CreateCall(offsetCheck, {root ? root : null, sum, offset});
      }
    }
    if (!fits)
      continue;
    if (auto *c = dyn_cast<ConstantInt>(fits); c && c->isOne())
      continue;
    b.CreateCall(check, {b.CreateZExt(fits, i32), b.getInt32(2)});
  }
  if (check->use_empty())
    check->eraseFromParent();
}

// Drops the checks of checkIndexWraps that SCEV proves, once mem2reg has
// made the indices values: a loop counter below a constant bound cannot
// wrap. InstCombine shapes an address by how often its index is used, so a
// check left on such an index would change the addresses the loop summaries
// read.
static void dropProvenIndexChecks(Module &m) {
  Function *check = m.getFunction("__vereda_check_memory_extent");
  Function *offsetCheck = m.getFunction("__vereda_check_offset");
  if (!check && !offsetCheck)
    return;
  TargetLibraryInfoImpl tlii(m.getTargetTriple());
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    SmallVector<CallInst *, 8> calls;
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&i);
          c && c->getCalledFunction() && (c->getCalledFunction() == check ||
                                          c->getCalledFunction() == offsetCheck))
        calls.push_back(c);
    if (calls.empty())
      continue;
    TargetLibraryInfo tli(tlii, &f);
    AssumptionCache ac(f);
    DominatorTree dt(f);
    LoopInfo li(dt);
    ScalarEvolution se(f, tli, ac, dt, li);
    auto proven = [&](auto &&self, Value *v) -> bool {
      Value *a, *b;
      if (match(v, PatternMatch::m_ZExt(PatternMatch::m_Value(a))))
        return self(self, a);
      if (match(v, PatternMatch::m_And(PatternMatch::m_Value(a), PatternMatch::m_Value(b))))
        return self(self, a) && self(self, b);
      auto *cmp = dyn_cast<ICmpInst>(v);
      return cmp && se.isKnownPredicate(cmp->getPredicate(), se.getSCEV(cmp->getOperand(0)),
                                        se.getSCEV(cmp->getOperand(1)));
    };
    for (CallInst *c : calls) {
      if (c->getCalledFunction() == offsetCheck) {
        // An offset from an alloca or a global (a null root) that SCEV
        // shows does not wrap.
        Value *a = c->getArgOperand(1), *b = c->getArgOperand(2);
        if (!isa<ConstantPointerNull>(c->getArgOperand(0)) ||
            !se.willNotOverflow(Instruction::Add, true, se.getSCEV(a), se.getSCEV(b)))
          continue;
        c->eraseFromParent();
        RecursivelyDeleteTriviallyDeadInstructions(a);
        RecursivelyDeleteTriviallyDeadInstructions(b);
        continue;
      }
      Value *fits = c->getArgOperand(0);
      if (!proven(proven, fits))
        continue;
      c->eraseFromParent();
      RecursivelyDeleteTriviallyDeadInstructions(fits);
    }
  }
  for (Function *f : {check, offsetCheck})
    if (f && f->use_empty())
      f->eraseFromParent();
}

// C17 6.5.8p5 defines <, <=, > and >= on pointers only into one object, or
// one past its end. Before the passes fold such a comparison (with a
// constant it may become an equality) or the pointers lose their names,
// each goes through __vereda_check_same_object(p, q), on which the walker
// makes ESBMC's same-object check.
static void checkPointerRelations(Module &m) {
  LLVMContext &ctx = m.getContext();
  Function *check = nullptr;
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      auto *cmp = dyn_cast<ICmpInst>(&i);
      if (!cmp || cmp->isEquality() || !cmp->getOperand(0)->getType()->isPointerTy())
        continue;
      if (!check) {
        auto *ptr = PointerType::getUnqual(ctx);
        check = cast<Function>(
            m.getOrInsertFunction("__vereda_check_same_object", Type::getVoidTy(ctx), ptr, ptr)
                .getCallee());
        // As the dereference check: kept, and capturing nothing.
        check->setDoesNotThrow();
        check->setOnlyAccessesInaccessibleMemory();
        for (unsigned arg : {0, 1})
          check->addParamAttr(arg, Attribute::getWithCaptureInfo(ctx, CaptureInfo::none()));
      }
      CallInst *c = CallInst::Create(check, {cmp->getOperand(0), cmp->getOperand(1)}, "",
                                     cmp->getIterator());
      c->setDebugLoc(cmp->getDebugLoc());
      // The walker may ignore order here only when this check prunes failures.
      cmp->setMetadata("vereda.checked-pointer-relation", MDNode::get(ctx, {}));
    }
}

// The base an access's offsets start from: q->b reads at q + 4, which is
// not null when q is. A loop's pointer that only advances from where it
// starts has that start as its base: strcmp's s + k is not null when s is
// (it can only wrap to null), and the start, coming from before the loop,
// is defined at the access. Alloca and global return nullptr (never freed;
// stack lifetime is out of scope); otherwise the base is returned and
// maybeNull set to whether the base may be null (isKnownNonZero with the
// same SimplifyQuery as the null check).
static Value *derefBase(Value *p, const Instruction *at, const DominatorTree *dt,
                        bool &maybeNull) {
  Value *base = getUnderlyingObject(p);
  for (unsigned budget = 8; budget; --budget) {
    auto *phi = dyn_cast<PHINode>(base);
    Value *start = nullptr;
    for (Value *in : phi ? phi->incoming_values() : ArrayRef<Use>()) {
      if (getUnderlyingObject(in) == phi)
        continue;
      if (start && start != in) {
        start = nullptr;
        break;
      }
      start = in;
    }
    if (!start)
      break;
    base = getUnderlyingObject(start);
  }
  // Into an alloca or a global, also through a choice of them (p = c ? &h :
  // &g): never null, never freed.
  SmallVector<const Value *, 4> objects;
  getUnderlyingObjects(base, objects);
  if (all_of(objects, [](const Value *o) { return isa<AllocaInst, GlobalVariable>(o); }))
    return nullptr;
  maybeNull = !isKnownNonZero(base, SimplifyQuery(at->getModule()->getDataLayout(), dt, nullptr, at,
                                                  /*UseInstrInfo=*/false, /*CanUseUndef=*/false));
  return base;
}

// Keep a check that each access's pointer is not into the null object even
// when mem2reg or InstCombine removes the access (a read whose value is
// unused). The check takes the base pointer itself, not a comparison with
// null, which on a pointer a loop advances would capture its address and
// make the objects passed to the function exposed. A second argument says
// whether the base may be null, so the walker makes the null claim only
// where it did before (an alloca or a global has a null arg and no claim).
// A memory operation (memcpy, memset, memcmp, ...) has a check per pointer
// operand, which the third argument, its length, makes hold where the
// length is 0; the fourth, a kind, picks ESBMC's wording for the null
// check: 0 an access or memset, 1 and 2 a copy's destination and source,
// 3 memcmp or bcmp, 4 memchr.
static Function *derefCheckFunction(Module &m) {
  LLVMContext &ctx = m.getContext();
  FunctionCallee check =
      m.getOrInsertFunction("__vereda_check_deref", Type::getVoidTy(ctx), PointerType::getUnqual(ctx),
                            Type::getInt1Ty(ctx), Type::getInt64Ty(ctx), Type::getInt32Ty(ctx));
  auto *fn = cast<Function>(check.getCallee());
  // Not willreturn: an access to null after it is undefined behaviour, and
  // LLVM removes a call that surely returns before it, as the divisor check
  // is kept by declaring nothing.
  fn->setDoesNotThrow();
  fn->setOnlyAccessesInaccessibleMemory();
  fn->addParamAttr(0, Attribute::getWithCaptureInfo(ctx, CaptureInfo::none()));
  return fn;
}

// With at given, checks only those instructions (the accesses
// lowerInlineAsm makes).
static void checkDereferences(Module &m, const SmallPtrSetImpl<Function *> *only = nullptr,
                              const SmallPtrSetImpl<Instruction *> *at = nullptr) {
  LLVMContext &ctx = m.getContext();
  auto *ptr = PointerType::getUnqual(ctx);
  auto *i64 = Type::getInt64Ty(ctx);
  Function *fn = derefCheckFunction(m), *check = fn;
  struct Access {
    Instruction *at;
    Value *p, *length;
    unsigned kind;
    bool maybeNull = false;
  };
  for (Function &f : m) {
    if (only && !only->contains(&f))
      continue;
    SmallVector<Access, 16> accesses;
    for (Instruction &i : instructions(f)) {
      if (at && !at->contains(&i))
        continue;
      Value *p = getLoadStorePointerOperand(&i);
      if (auto *rmw = dyn_cast<AtomicRMWInst>(&i))
        p = rmw->getPointerOperand();
      else if (auto *x = dyn_cast<AtomicCmpXchgInst>(&i))
        p = x->getPointerOperand();
      if (p) {
        accesses.push_back({&i, p, ConstantInt::get(i64, 1), 0});
        continue;
      }
      if (auto *mt = dyn_cast<MemTransferInst>(&i)) {
        accesses.push_back({&i, mt->getRawDest(), mt->getLength(), 1});
        accesses.push_back({&i, mt->getRawSource(), mt->getLength(), 2});
        continue;
      }
      if (auto *ms = dyn_cast<MemSetInst>(&i)) {
        accesses.push_back({&i, ms->getRawDest(), ms->getLength(), 0});
        continue;
      }
      // The library functions, as the models (built with -fno-builtin) and
      // a program call them: bodyless or a linked model. A program's own
      // memcpy is walked as written.
      auto *c = dyn_cast<CallInst>(&i);
      Function *callee = c ? calledFunction(*c) : nullptr;
      if (!callee || (!callee->isDeclaration() && !callee->getMetadata("vereda.linked.model")) ||
          c->arg_size() != 3 ||
          !c->getArgOperand(2)->getType()->isIntegerTy())
        continue;
      StringRef name = callee->getName();
      Value *n = c->getArgOperand(2);
      bool copy = name == "memcpy" || name == "memmove";
      bool compare = name == "memcmp" || name == "bcmp";
      if (copy || compare || name == "memset" || name == "memchr")
        accesses.push_back({&i, c->getArgOperand(0), n,
                            copy ? 1u : compare ? 3u : name == "memchr" ? 4u : 0u});
      if (copy || compare)
        accesses.push_back({&i, c->getArgOperand(1), n, copy ? 2u : 3u});
    }
    if (accesses.empty())
      continue;
    DominatorTree dt(f);
    for (auto &access : accesses) {
      access.p = derefBase(access.p, access.at, &dt, access.maybeNull);
    }
    for (const auto &access : accesses) {
      if (!access.p) continue;
      IRBuilder<> b(access.at);
      b.CreateCall(check, {b.CreatePointerCast(access.p, ptr), b.getInt1(access.maybeNull),
                           b.CreateZExtOrTrunc(access.length, i64), b.getInt32(access.kind)});
    }
  }
  if (fn->use_empty())
    fn->eraseFromParent();
}

// A load whose value is unused still reads its object, which must hold its
// bytes and be alive, but InstCombine erases it. After mem2reg, which
// leaves the loads of the locals it promotes unused, each such load becomes
// __vereda_check_access(p, size), on which the walker makes a load's checks
// and reads nothing. A volatile or atomic load stays, and so does one
// LLVM knows is inside a live object (a local's field at a constant offset).
//
// A load still used may lose its last use later, when InstCombine or BDCE
// removes a sum nothing reads, and die with it (#1137). With all set, after
// SROA, which would keep in memory a local such a call takes and deletes
// only loads inside their local (keepOverrunLocals), every load has the
// call before it too; dropLoadChecks erases the ones whose load survived
// the passes.
//
// SROA and InstCombine erase a memcpy, memmove or memset too, into a local
// nothing reads (#2686), or split it into loads of the parts read. The call
// before SROA, so with all unset, checks each pointer of one the same way.
static void checkUnusedLoads(Module &m, bool all) {
  LLVMContext &ctx = m.getContext();
  const DataLayout &dl = m.getDataLayout();
  Function *check = nullptr;
  // Checks the length bytes at p, unless LLVM knows they are in a live object.
  auto checkAccess = [&](Instruction *i, Value *p, Value *length) {
    // LLVM takes a local to be alive wherever it is read: one whose life
    // may have ended by then (keepExpiredLocals) keeps the check.
    auto *local = dyn_cast<AllocaInst>(getUnderlyingObject(p));
    auto *n = dyn_cast<ConstantInt>(length);
    if (n && (n->isZero() ||
              (!(local && local->getMetadata(AccessedAfterEnd)) &&
               isDereferenceablePointer(
                   p, APInt(dl.getIndexTypeSizeInBits(p->getType()), n->getZExtValue()),
                   SimplifyQuery(dl, i)))))
      return;
    if (!check) {
      check = cast<Function>(m.getOrInsertFunction("__vereda_check_access", Type::getVoidTy(ctx),
                                                   PointerType::getUnqual(ctx),
                                                   Type::getInt64Ty(ctx))
                                 .getCallee());
      check->setDoesNotThrow();
      check->setOnlyAccessesInaccessibleMemory();
      check->addParamAttr(0, Attribute::getWithCaptureInfo(ctx, CaptureInfo::none()));
    }
    IRBuilder<> b(i);
    b.CreateCall(check, {p, b.CreateZExtOrTrunc(length, b.getInt64Ty())});
  };
  for (Function &f : m)
    for (Instruction &i : make_early_inc_range(instructions(f))) {
      if (auto *mi = dyn_cast<MemIntrinsic>(&i); mi && !all && !mi->isVolatile()) {
        checkAccess(mi, mi->getRawDest(), mi->getLength());
        if (auto *mt = dyn_cast<MemTransferInst>(mi))
          checkAccess(mt, mt->getRawSource(), mt->getLength());
      }
      auto *l = dyn_cast<LoadInst>(&i);
      if (!l || !(all || l->use_empty()) || !l->isSimple())
        continue;
      checkAccess(l, l->getPointerOperand(),
                  ConstantInt::get(Type::getInt64Ty(ctx),
                                   dl.getTypeStoreSize(l->getType()).getFixedValue()));
      if (l->use_empty())
        l->eraseFromParent();
    }
}

// Once no later pass deletes a load: a __vereda_check_access repeats the
// checks of a load, store or memory intrinsic through its pointer, of at
// least its bytes, in its block, when only instructions that are not calls lie between them,
// so the object cannot have been freed or its life ended. That is the load
// itself when it survived, or the access InstCombine forwarded its value
// from. Other checks may lie between: a path the erased check fails on
// still fails, there or at the access.
static void dropLoadChecks(Module &m) {
  Function *check = m.getFunction("__vereda_check_access");
  if (!check)
    return;
  const DataLayout &dl = m.getDataLayout();
  for (User *u : make_early_inc_range(check->users())) {
    auto *c = dyn_cast<CallInst>(u);
    if (!c)
      continue;
    Value *p = c->getArgOperand(0), *length = c->getArgOperand(1);
    auto *bytes = dyn_cast<ConstantInt>(length);
    auto sameLength = [&](Value *n) {
      auto *wide = dyn_cast<ZExtInst>(length); // from 32 bits, by checkUnusedLoads
      return n == length || (wide && n == wide->getOperand(0));
    };
    auto repeats = [&](Instruction *i) {
      if (auto *mi = dyn_cast<MemIntrinsic>(i)) {
        auto *mt = dyn_cast<MemTransferInst>(mi);
        auto *n = dyn_cast<ConstantInt>(mi->getLength());
        return (mi->getRawDest() == p || (mt && mt->getRawSource() == p)) &&
               (sameLength(mi->getLength()) ||
                (n && bytes && n->getZExtValue() >= bytes->getZExtValue()));
      }
      return bytes && getLoadStorePointerOperand(i) == p &&
             dl.getTypeStoreSize(getLoadStoreType(i)).getFixedValue() >= bytes->getZExtValue();
    };
    auto between = [](Instruction *i) {
      auto *call = dyn_cast<CallBase>(i);
      Function *f = call ? calledFunction(*call) : nullptr;
      return !call || (f && f->getName().starts_with("__vereda_check_"));
    };
    Instruction *next = c->getNextNode(), *prev = c->getPrevNode();
    while (next && !repeats(next) && between(next))
      next = next->getNextNode();
    while (prev && !repeats(prev) && between(prev))
      prev = prev->getPrevNode();
    if ((next && repeats(next)) || (prev && repeats(prev)))
      c->eraseFromParent();
  }
}

// Puts a deref check of length 0, which claims nothing, before each
// lifetime.end of the locals keepExpiredLocals marked.
static void holdEnds(Module &m) {
  SmallVector<std::pair<IntrinsicInst *, AllocaInst *>, 8> ends;
  for (Function &f : m)
    if (!f.isDeclaration())
      for (Instruction &i : f.getEntryBlock())
        if (auto *a = dyn_cast<AllocaInst>(&i); a && a->getMetadata(AccessedAfterEnd))
          for (User *u : a->users())
            if (auto *ii = dyn_cast<IntrinsicInst>(u);
                ii && ii->getIntrinsicID() == Intrinsic::lifetime_end)
              ends.emplace_back(ii, a);
  // Made once they are all known: a call put in a block makes LLVM number the
  // block's instructions again for the next comesBefore.
  for (auto [end, a] : ends) {
    IRBuilder<> b(end);
    b.CreateCall(derefCheckFunction(m), {a, b.getInt1(false), b.getInt64(0), b.getInt32(0)});
  }
}

// After mem2reg, an access to a local where its life may have ended (a
// llvm.lifetime.end on some path to it with no lifetime.start after) is
// often a load or store of the alloca itself, as in p = &a; } *p. SROA
// would promote it, dropping the markers the walker ends its life by, and
// with them the expired-local check. A deref check of length 0, which
// claims nothing, on such an alloca keeps it in memory: SROA does not
// promote an alloca a call takes. Made before each lifetime.end, it also
// keeps InstCombine from erasing a start and an end with nothing between
// them. settleDerefChecks erases it after InstCombine. A call taking the
// alloca counts as an access, and such an alloca is marked
// (AccessedAfterEnd), so that the walker follows its life. For a program with
// pointer queries (queried), so is one whose address is stored or converted:
// a later pass may turn a load of that address into the alloca.
static void keepExpiredLocals(Module &m, bool queried) {
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    SmallVector<AllocaInst *, 8> expired;
    for (Instruction &i : f.getEntryBlock()) {
      auto *a = dyn_cast<AllocaInst>(&i);
      if (!a || none_of(a->users(), [](User *u) {
            auto *ii = dyn_cast<IntrinsicInst>(u);
            return ii && ii->getIntrinsicID() == Intrinsic::lifetime_end;
          }))
        continue;
      // Through phis and selects too: data = c ? &a : 0; *data loads through
      // a phi until InstCombine folds a constant c (#770).
      SmallPtrSet<Instruction *, 8> accesses;
      bool escapes = false;
      SmallPtrSet<Value *, 8> seen{a};
      SmallVector<Value *, 8> pointers{a};
      // Where the address goes into memory, to a callee that may keep it,
      // or anywhere else this search does not follow (a cast, a return, an
      // aggregate), an access through a pointer read back later is one it
      // does not see, and InstCombine may forward the stored address to
      // that access and drop the store, after which nothing shows that the
      // address ever left (#2633). Such a local counts as accessed after
      // its end, unless each end is followed only by other markers and the
      // function's return: nothing then runs between an end and the return,
      // where the walker ends the locals of the call anyway.
      while (!pointers.empty())
        for (Use &use : pointers.pop_back_val()->uses()) {
          User *u = use.getUser();
          if (isa<GetElementPtrInst, PHINode, SelectInst>(u)) {
            if (seen.insert(u).second)
              pointers.push_back(u);
          } else if (auto *call = dyn_cast<CallBase>(u)) {
            if (call->isLifetimeStartOrEnd())
              continue;
            if (call->getFunction() == &f)
              accesses.insert(call); // a call may read or write through it too
            if (call->isArgOperand(&use) &&
                !capturesAnyProvenance(CaptureComponents(
                    call->getCaptureInfo(call->getArgOperandNo(&use)))))
              continue;
            // No pass has inferred yet that a body does not keep its
            // argument, as an out-parameter's does not: follow it there.
            Function *callee = call->getCalledFunction();
            if (!call->isArgOperand(&use) || !callee || callee->isDeclaration() ||
                callee->isInterposable() || call->getArgOperandNo(&use) >= callee->arg_size())
              escapes = true;
            else if (Argument *arg = callee->getArg(call->getArgOperandNo(&use));
                     seen.insert(arg).second)
              pointers.push_back(arg);
          } else if (isa<LoadInst, StoreInst>(u)) {
            if (cast<Instruction>(u)->getFunction() == &f)
              accesses.insert(cast<Instruction>(u));
            escapes |= isa<StoreInst>(u) && use.getOperandNo() == 0;
          } else if (!isa<ICmpInst>(u)) {
            escapes = true;
          }
        }
      // a's markers and accesses, by block and in the block's order, so that
      // the analysis reads these and not every instruction of the function
      // once per local (#1234).
      DenseMap<BasicBlock *, SmallVector<Instruction *, 4>> events;
      for (User *u : a->users())
        if (auto *ii = dyn_cast<IntrinsicInst>(u); ii && ii->isLifetimeStartOrEnd())
          events[ii->getParent()].push_back(ii);
      for (Instruction *access : accesses)
        events[access->getParent()].push_back(access);
      // Whether some access may come after a's life has ended, with no
      // lifetime.start between. Two searches answer it, a step of each in
      // turn, and the first to run out of blocks settles it: forwards, the
      // blocks a may be dead at the start of, from the blocks that leave it
      // dead; backwards, the blocks an access may follow with no marker
      // between, from the blocks whose first event is an access. A local
      // that dies where the function returns ends the first at once, and
      // one that lives in a block scope ends the second at its start. A
      // block without events passes on what it gets.
      bool accessed = escapes && any_of(a->users(), [](User *u) {
        auto *ii = dyn_cast<IntrinsicInst>(u);
        if (!ii || ii->getIntrinsicID() != Intrinsic::lifetime_end)
          return false;
        Instruction *next = ii->getNextNode();
        while (isa<LifetimeIntrinsic>(next))
          next = next->getNextNode();
        return !isa<ReturnInst>(next);
      });
      auto ends = [](Instruction *e) -> std::optional<bool> {
        auto *ii = dyn_cast<IntrinsicInst>(e);
        if (!ii || !ii->isLifetimeStartOrEnd())
          return std::nullopt;
        return ii->getIntrinsicID() == Intrinsic::lifetime_end;
      };
      auto run = [&](ArrayRef<Instruction *> es, bool dead) {
        for (Instruction *e : es)
          if (auto end = ends(e))
            dead = *end;
          else if (dead)
            accessed = true;
        return dead;
      };
      SmallPtrSet<BasicBlock *, 16> deadIn, accessOut;
      SmallVector<BasicBlock *, 16> forwards, backwards;
      auto leave = [&](BasicBlock *b) {
        for (BasicBlock *next : successors(b))
          if (deadIn.insert(next).second)
            forwards.push_back(next);
      };
      auto enter = [&](BasicBlock *b) {
        for (BasicBlock *prev : predecessors(b))
          if (accessOut.insert(prev).second)
            backwards.push_back(prev);
      };
      for (auto &[b, es] : events) {
        sort(es, [](Instruction *x, Instruction *y) { return x->comesBefore(y); });
        if (run(es, false))
          leave(b);
        if (!ends(es.front()))
          enter(b);
      }
      while (!accessed && !forwards.empty() && !backwards.empty()) {
        BasicBlock *b = forwards.pop_back_val();
        auto it = events.find(b);
        if (it == events.end() || run(it->second, true))
          leave(b);
        b = backwards.pop_back_val();
        it = events.find(b);
        if (it == events.end())
          enter(b);
        else // without a marker, b's first event is an access: entered above
          for (Instruction *e : reverse(it->second))
            if (auto end = ends(e)) {
              accessed |= *end;
              break;
            }
      }
      if (accessed || (queried && escapes))
        expired.push_back(a);
    }
    for (AllocaInst *a : expired)
      a->setMetadata(AccessedAfterEnd, MDNode::get(m.getContext(), {}));
  }
  holdEnds(m);
}

// SROA splits a local that holds no array into scalars, drops a load or
// store at a constant offset outside it, and clamps one that crosses its
// end, or a memset, memcpy or memmove into or out of it, to its size. That
// drops the bytes past its end, and with them the walker's bounds or length
// check (#752, #860). Such a local stays in memory, held there by the
// no-op __vereda_uninitialised as a local holding an array is. After
// mem2reg, which turns a pointer to the local kept in another local into
// the alloca itself; before SROA.
static void keepOverrunLocals(Module &m) {
  const DataLayout &dl = m.getDataLayout();
  FunctionCallee keep =
      m.getOrInsertFunction("__vereda_uninitialised", Type::getVoidTy(m.getContext()),
                            PointerType::getUnqual(m.getContext()));
  SmallPtrSet<AllocaInst *, 4> kept;
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      SmallVector<Value *, 2> ptrs;
      uint64_t n = 0;
      if (Value *p = getLoadStorePointerOperand(&i)) {
        ptrs.push_back(p);
        n = dl.getTypeStoreSize(getLoadStoreType(&i)).getFixedValue();
      } else if (auto *mi = dyn_cast<MemIntrinsic>(&i);
                 mi && isa<ConstantInt>(mi->getLength())) {
        ptrs.push_back(mi->getRawDest());
        if (auto *mt = dyn_cast<MemTransferInst>(mi))
          ptrs.push_back(mt->getRawSource());
        n = cast<ConstantInt>(mi->getLength())->getZExtValue();
      }
      for (Value *p : ptrs) {
        APInt off(dl.getIndexTypeSizeInBits(p->getType()), 0);
        auto *a = dyn_cast<AllocaInst>(p->stripAndAccumulateConstantOffsets(dl, off, true));
        std::optional<TypeSize> size = a ? a->getAllocationSize(dl) : std::nullopt;
        if (!size || size->isScalable() || kept.contains(a))
          continue;
        int64_t begin = off.getSExtValue();
        uint64_t bytes = size->getFixedValue();
        if (begin >= 0 && uint64_t(begin) <= bytes && n <= bytes - uint64_t(begin))
          continue;
        kept.insert(a);
        IRBuilder<> b(a->getNextNode());
        b.SetCurrentDebugLocation(DebugLoc());
        b.CreateCall(keep, {a});
      }
    }
}

// The leak check takes a variable's pointer as a root for as long as the
// variable lives, though the program never reads it again. SROA and InstCombine
// delete a value that only a debug record uses, and InstCombine a local that is
// only written, and leave a record without a value. Bodyless calls hold both.
// Before SROA the values stored to locals count too, which it promotes one
// local at a time. dropLeakRootHolds removes the calls of the values.
static void holdLeakRoots(Module &m, bool promoted) {
  Type *ptr = PointerType::getUnqual(m.getContext());
  FunctionCallee keep = m.getOrInsertFunction("__vereda_uninitialised",
                                              Type::getVoidTy(m.getContext()), ptr);
  auto *hold = cast<Function>(m.getOrInsertFunction("__vereda_hold_root",
                                                    Type::getVoidTy(m.getContext()), ptr)
                                  .getCallee());
  hold->setMemoryEffects(MemoryEffects::inaccessibleMemOnly());
  hold->addFnAttr(Attribute::NoUnwind);
  hold->addParamAttr(0, Attribute::getWithCaptureInfo(m.getContext(), CaptureInfo::none()));
  for (Function &f : m) {
    SmallSetVector<Instruction *, 16> values;
    SmallVector<AllocaInst *, 8> locals;
    for (Instruction &i : instructions(f)) {
      auto add = [&](Value *v) {
        if (auto *def = dyn_cast_or_null<Instruction>(v); def && def->getType() == ptr)
          values.insert(def);
      };
      for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange()))
        if (d.isDbgValue())
          for (Value *v : d.location_ops())
            add(v);
      if (auto *st = dyn_cast<StoreInst>(&i);
          !promoted && st && isa<AllocaInst>(getUnderlyingObject(st->getPointerOperand())))
        add(st->getValueOperand());
      if (auto *a = dyn_cast<AllocaInst>(&i); promoted && a && a->hasMetadata(DeclaredVariable))
        locals.push_back(a);
    }
    auto held = [](Value *v, Value *by) {
      return any_of(v->users(), [&](User *u) {
        auto *c = dyn_cast<CallInst>(u);
        return c && c->getCalledOperand() == by;
      });
    };
    for (AllocaInst *a : locals)
      if (!held(a, keep.getCallee()))
        CallInst::Create(keep, {a}, "", std::next(a->getIterator()));
    for (Instruction *v : values)
      if (!isa<AllocaInst>(v) && !held(v, hold))
        if (auto at = v->getInsertionPointAfterDef())
          CallInst::Create(hold, {v}, "", *at);
  }
}

static void dropLeakRootHolds(Module &m) {
  Function *hold = m.getFunction("__vereda_hold_root");
  if (!hold)
    return;
  for (User *u : make_early_inc_range(hold->users()))
    cast<CallInst>(u)->eraseFromParent();
  hold->eraseFromParent();
}

// After mem2reg, a check made on a pointer read from a local
// (q = &p->a[k]; *q) has the access's own pointer: it checks its base
// instead, or goes where that is into an alloca or a global, or not null,
// as after an earlier access through it or a test that it is not. Before
// SROA, which leaves a local a check still uses in memory, and again after
// InstCombine. Replaces arg 0 with the base, and arg 1 with false when the
// base is known not null; erases the call when base is alloca or global.
static void settleDerefChecks(Module &m) {
  Function *check = m.getFunction("__vereda_check_deref");
  if (!check)
    return;
  MapVector<Function *, SmallVector<CallInst *, 8>> calls;
  for (User *user : check->users())
    if (auto *call = dyn_cast<CallInst>(user))
      calls[call->getFunction()].push_back(call);
  for (auto &[f, list] : calls) {
    DominatorTree dt(*f);
    for (CallInst *call : list) {
      bool maybeNull = false;
      if (Value *base = derefBase(call->getArgOperand(0), call, &dt, maybeNull)) {
        IRBuilder<> b(call);
        call->setArgOperand(0, b.CreatePointerCast(base, call->getArgOperand(0)->getType()));
        if (!maybeNull)
          call->setArgOperand(1, b.getInt1(false));
      } else {
        call->eraseFromParent();
      }
    }
  }
  if (check->use_empty())
    check->eraseFromParent();
}

// Preserve checks even when the result is unused or the operand is constant zero.
// Clang's defined-zero builtins mask the poison result with a select, sometimes
// after a cast (clzg/ctzg) or an add (ffs).
// A shared add can occur on exponentially many paths. Its uses depend only
// on the value and the original argument, so inspect them once per root.
static bool maskedCountZero(Value *root, Value *arg) {
  SmallPtrSet<Value *, 8> seen;
  SmallVector<Value *, 8> work{root};
  while (!work.empty()) {
    Value *v = work.pop_back_val();
    if (v->use_empty())
      return false;
    for (User *u : v->users()) {
      auto *op = dyn_cast<BinaryOperator>(u);
      if (isa<CastInst>(u) || (op && op->getOpcode() == Instruction::Add)) {
        if (seen.insert(u).second)
          work.push_back(u);
        continue;
      }
      auto *sel = dyn_cast<SelectInst>(u);
      auto *cmp = sel ? dyn_cast<ICmpInst>(sel->getCondition()) : nullptr;
      if (!cmp || !cmp->isEquality() || cmp->getOperand(0) != arg ||
          !isa<Constant>(cmp->getOperand(1)) ||
          !cast<Constant>(cmp->getOperand(1))->isNullValue())
        return false;
      bool zeroOnTrue = cmp->getPredicate() == ICmpInst::ICMP_EQ;
      if ((zeroOnTrue ? sel->getFalseValue() : sel->getTrueValue()) != v ||
          (zeroOnTrue ? sel->getTrueValue() : sel->getFalseValue()) == v)
        return false;
    }
  }
  return true;
}

static void checkCountZeros(Module &m, const SmallPtrSetImpl<Function *> *only = nullptr) {
  for (Function &f : m) {
    if (only && !only->contains(&f))
      continue;
    SmallVector<IntrinsicInst *, 8> calls;
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<IntrinsicInst>(&i);
          c && (c->getIntrinsicID() == Intrinsic::ctlz || c->getIntrinsicID() == Intrinsic::cttz) &&
          cast<ConstantInt>(c->getArgOperand(1))->isOne())
        calls.push_back(c);
    if (calls.empty())
      continue;
    DominatorTree dt(f);
    SmallVector<IntrinsicInst *, 8> pending;
    for (IntrinsicInst *c : calls) {
      Value *arg = c->getArgOperand(0);
      if (!arg->getType()->isIntegerTy() && !isa<FixedVectorType>(arg->getType()))
        continue;
      if (maskedCountZero(c, arg))
        continue;
      if (isKnownNonZero(arg, SimplifyQuery(m.getDataLayout(), &dt, nullptr, c,
                                           /*UseInstrInfo=*/false, /*CanUseUndef=*/false)))
        continue;
      pending.push_back(c);
    }
    for (IntrinsicInst *c : pending) {
      Value *arg = c->getArgOperand(0);
      IRBuilder<> b(c);
      b.SetCurrentDebugLocation(c->getDebugLoc());
      Value *ok = b.CreateICmpNE(arg, Constant::getNullValue(arg->getType()));
      if (auto *vt = dyn_cast<FixedVectorType>(arg->getType())) {
        Value *all = b.getTrue();
        for (unsigned lane = 0; lane < vt->getNumElements(); ++lane)
          all = b.CreateAnd(all, b.CreateExtractElement(ok, b.getInt32(lane)));
        ok = all;
      }
      FunctionCallee check = m.getOrInsertFunction("__vereda_check_count_zero",
                                                   b.getVoidTy(), b.getInt1Ty());
      b.CreateCall(check, {ok});
      // The check now owns the precondition; do not let LLVM exploit poison.
      c->setArgOperand(1, b.getFalse());
    }
  }
}

// The type a pointer to an alloca, a global or a GEP points to, else null.
static Type *pointee(const Value *p) {
  if (auto *a = dyn_cast<AllocaInst>(p))
    return a->getAllocatedType();
  if (auto *g = dyn_cast<GlobalVariable>(p))
    return g->getValueType();
  if (auto *g = dyn_cast<GEPOperator>(p))
    return g->getResultElementType();
  return nullptr;
}

// Clang gives an access through a cast of a declared object's address the
// alignment it proves from the declaration and offsets, not the type's
// (EmitPointerWithAlignment in its CGExpr.cpp): *(int *)(buf + 1) loads with
// align 1, and *(struct S *)(buf + o) copies with a memcpy of align 1, which
// -fsanitize=alignment misses too. In clang's unoptimised IR such a pointer
// is a chain of array or pointer-arithmetic GEPs from an alloca or a global.
// Clang's own accesses below the type's alignment are left out: a GEP into a
// struct field (packed members, argument coercions), a byte offset from a
// struct (bitfields of a packed struct) and a GEP to a struct (a member of a
// packed union, which has no field GEP).
static bool castFromDeclaration(const Value *p) {
  auto *outer = dyn_cast<GEPOperator>(p);
  if (!outer || isa<StructType>(outer->getResultElementType()) ||
      isa_and_present<StructType>(pointee(outer->getPointerOperand())))
    return false;
  while (auto *g = dyn_cast<GEPOperator>(p)) {
    for (gep_type_iterator i = gep_type_begin(g), e = gep_type_end(g); i != e; ++i)
      if (i.isStruct())
        return false;
    p = g->getPointerOperand();
  }
  return isa<AllocaInst>(p) || isa<GlobalVariable>(p);
}

static bool compiledByClang(const Module &m) {
  if (const NamedMDNode *ident = m.getNamedMetadata("llvm.ident"))
    for (const MDNode *n : ident->operands())
      if (auto *s = n->getNumOperands() ? dyn_cast_or_null<MDString>(n->getOperand(0)) : nullptr;
          s && s->getString().contains("clang"))
        return true;
  return false;
}

// Instrument typed memory accesses (load, store, atomicrmw, cmpxchg, and both
// sides of a memcpy or memmove) with their source-level alignment before
// SROA/InstCombine can eliminate misaligned accesses through pointers to
// packed members or raise alignment from UB assumptions. Direct accesses to
// allocas whose own alignment already satisfies the access alignment are
// skipped so mem2reg still promotes aligned locals; parameter 0 is marked
// non-capturing so it does not expose objects or block array ownership.
// fromClang: the module is clang's unoptimised IR, where a load, store or
// aggregate copy through castFromDeclaration needs the alignment clang dropped.
static void checkAlignments(Module &m, bool fromClang,
                            const SmallPtrSetImpl<Function *> *only = nullptr) {
  const DataLayout &dl = m.getDataLayout();
  Function *check = nullptr;
  auto getCheck = [&]() -> Function * {
    if (!check) {
      LLVMContext &ctx = m.getContext();
      check = cast<Function>(
          m.getOrInsertFunction("__vereda_check_alignment",
                                FunctionType::get(Type::getVoidTy(ctx),
                                                  {PointerType::getUnqual(ctx), Type::getInt64Ty(ctx)},
                                                  false))
              .getCallee());
      check->setMemoryEffects(MemoryEffects::none());
      check->addParamAttr(0, Attribute::getWithCaptureInfo(ctx, CaptureInfo::none()));
    }
    return check;
  };
  for (Function &f : m) {
    if (f.isDeclaration() || (only && !only->contains(&f)))
      continue;
    SmallVector<std::tuple<Instruction *, Value *, uint64_t>, 16> accesses;
    auto add = [&](Instruction *i, Value *ptr, uint64_t align) {
      if (align <= 1 || ptr->getType()->getPointerAddressSpace() != 0)
        return;
      // Direct access to an alloca whose own alignment already satisfies align.
      if (auto *a = dyn_cast<AllocaInst>(ptr); a && a->getAlign().value() >= align)
        return;
      accesses.emplace_back(i, ptr, align);
    };
    for (Instruction &i : instructions(f)) {
      Value *ptr = nullptr;
      uint64_t align = 1;
      if (auto *l = dyn_cast<LoadInst>(&i)) {
        ptr = l->getPointerOperand();
        align = l->getAlign().value();
      } else if (auto *s = dyn_cast<StoreInst>(&i)) {
        ptr = s->getPointerOperand();
        align = s->getAlign().value();
      } else if (auto *a = dyn_cast<AtomicRMWInst>(&i)) {
        ptr = a->getPointerOperand();
        align = a->getAlign().value();
      } else if (auto *c = dyn_cast<AtomicCmpXchgInst>(&i)) {
        ptr = c->getPointerOperand();
        align = c->getAlign().value();
      } else if (auto *c = dyn_cast<MemTransferInst>(&i)) {
        // A copy needs the alignment it claims for each side. A user's memcpy
        // makes no false claim: the front end makes it a library call, and
        // clang gives __builtin_memcpy the alignment of its argument's type
        // before the conversion to void *, which -fsanitize=alignment checks
        // too. Clang also drops the claim of an aggregate copy through
        // castFromDeclaration. Such a copy needs the aggregate's alignment, as
        // the other side has it: its type's, unless clang gave it less (a
        // packed aggregate whose layout is natural keeps its type's).
        auto *length = dyn_cast<ConstantInt>(c->getLength());
        for (auto [side, sideAlign, other, otherAlign] :
             {std::tuple(c->getRawDest(), c->getDestAlign().valueOrOne(), c->getRawSource(),
                         c->getSourceAlign().valueOrOne()),
              std::tuple(c->getRawSource(), c->getSourceAlign().valueOrOne(), c->getRawDest(),
                         c->getDestAlign().valueOrOne())}) {
          Align need = sideAlign;
          Type *t = pointee(other);
          if (fromClang && length && t && t->isAggregateType() && t->isSized() &&
              dl.getTypeAllocSize(t) == length->getZExtValue() && castFromDeclaration(side))
            need = std::max(need, std::min(dl.getABITypeAlign(t), otherAlign));
          add(&i, side, need.value());
        }
      }
      if (fromClang && (isa<LoadInst>(i) || isa<StoreInst>(i)) && castFromDeclaration(ptr))
        align = std::max(align, dl.getABITypeAlign(getLoadStoreType(&i)).value());
      if (ptr)
        add(&i, ptr, align);
    }
    for (auto &[inst, ptr, align] : accesses) {
      IRBuilder<> b(inst);
      b.SetCurrentDebugLocation(inst->getDebugLoc());
      b.CreateCall(getCheck(), {ptr, b.getInt64(align)});
    }
  }
}

// The values x may have where cond is holds, by the constants cond compares
// it with.
static ConstantFPRange rangeWhere(Value *cond, bool holds, const Value *x) {
  Value *a, *b;
  if (match(cond, PatternMatch::m_Not(PatternMatch::m_Value(a))))
    return rangeWhere(a, !holds, x);
  if (holds ? match(cond, PatternMatch::m_LogicalAnd(PatternMatch::m_Value(a),
                                                     PatternMatch::m_Value(b)))
            : match(cond, PatternMatch::m_LogicalOr(PatternMatch::m_Value(a),
                                                    PatternMatch::m_Value(b))))
    return rangeWhere(a, holds, x).intersectWith(rangeWhere(b, holds, x));
  auto *cmp = dyn_cast<FCmpInst>(cond);
  auto *c = cmp && cmp->getOperand(0) == x ? dyn_cast<ConstantFP>(cmp->getOperand(1)) : nullptr;
  if (!c)
    return ConstantFPRange::getFull(x->getType()->getFltSemantics());
  return ConstantFPRange::makeAllowedFCmpRegion(
      holds ? cmp->getPredicate() : cmp->getInversePredicate(), ConstantFPRange(c->getValueAPF()));
}

// Whether the branches that dominate cast leave its operand only values above
// loVal (loPred) and below hiVal, so that a check of the cast could not fail.
// Clang's own check of the cast does, alone or, once optimised, together with
// a comparison of the program that made half of it redundant. One that leaves
// a wider range (double to i32 before a cast to i8) does not.
static bool branchesProveCast(const CastInst &cast, const DominatorTree &dt,
                              const APFloat &loVal, CmpInst::Predicate loPred,
                              const APFloat &hiVal) {
  auto range = ConstantFPRange::getFull(loVal.getSemantics());
  for (const DomTreeNode *n = dt.getNode(cast.getParent()); n; n = n->getIDom())
    if (auto *br = dyn_cast<CondBrInst>(n->getBlock()->getTerminator()))
      for (unsigned i : {0, 1})
        if (dt.dominates(BasicBlockEdge(n->getBlock(), br->getSuccessor(i)), cast.getParent()))
          range = range.intersectWith(rangeWhere(br->getCondition(), i == 0, cast.getOperand(0)));
  return ConstantFPRange::makeSatisfyingFCmpRegion(loPred, ConstantFPRange(loVal))
      .intersectWith(ConstantFPRange::makeSatisfyingFCmpRegion(CmpInst::FCMP_OLT,
                                                               ConstantFPRange(hiVal)))
      .contains(range);
}

// Gives a check the comment ESBMC gives the same check (ir::checkComment).
static void nameCheck(Instruction &check, const Twine &comment) {
  LLVMContext &ctx = check.getContext();
  check.setMetadata("vereda.check", MDNode::get(ctx, MDString::get(ctx, comment.str())));
}

// ESBMC names the destination by its internal type: signedbv or unsignedbv.
static std::string floatCastComment(const Instruction &cast) {
  return std::string("floating-point conversion out of range of ") +
         (cast.getOpcode() == Instruction::FPToSI ? "signedbv" : "unsignedbv") + " on typecast";
}

// The operation a clang sanitizer check at call guards: the first of the
// kind it checks on from the branch into the check's block, past the checks
// clang chains in front of it (whose blocks end in unreachable). Optimised
// code moves an operation past the checks of others, and leaves their
// arithmetic unmarked, so operations of another kind are passed over.
static Instruction *guardedOperation(CallBase &call) {
  StringRef callee = calledFunction(call)->getName();
  unsigned code = callee == "llvm.ubsantrap"
                      ? cast<ConstantInt>(call.getArgOperand(0))->getZExtValue()
                  : callee == "__ubsan_handle_divrem_overflow_abort" ? 3
                                                                     : 5;
  BasicBlock *check = call.getParent();
  BasicBlock *pred = check->getSinglePredecessor();
  auto *br = pred ? dyn_cast<CondBrInst>(pred->getTerminator()) : nullptr;
  BasicBlock *next = br ? br->getSuccessor(br->getSuccessor(0) == check) : nullptr;
  for (unsigned n = 0; next && n < 8; ++n) {
    for (Instruction &i : *next) {
      if (i.hasMetadata(LLVMContext::MD_nosanitize))
        continue;
      switch (i.getOpcode()) {
      case Instruction::SDiv: case Instruction::SRem: case Instruction::UDiv:
      case Instruction::URem:
        if (code == 3) // DivremOverflow
          return &i;
        break;
      case Instruction::Shl: case Instruction::LShr: case Instruction::AShr:
        if (code == 20) // ShiftOutOfBounds
          return &i;
        break;
      case Instruction::FPToSI: case Instruction::FPToUI:
        if (code == 5) // FloatCastOverflow
          return &i;
        break;
      }
    }
    br = dyn_cast<CondBrInst>(next->getTerminator());
    if (!br)
      return nullptr;
    BasicBlock *a = br->getSuccessor(0), *b = br->getSuccessor(1);
    next = isa<UnreachableInst>(a->getTerminator())   ? b
           : isa<UnreachableInst>(b->getTerminator()) ? a
                                                      : nullptr;
  }
  return nullptr;
}

// Whether trap, clang's check of a negation, guards abs, labs or llabs: its
// branch tests the overflow of 0 - x, and a select that clang marks as its
// own chooses between the result and x. A select the program writes has no
// such mark, and that of abs(-x) chooses between -x and its negation.
static bool guardsAbs(const CallBase &trap) {
  const BasicBlock *pred = trap.getParent()->getSinglePredecessor();
  auto *br = pred ? dyn_cast<CondBrInst>(pred->getTerminator()) : nullptr;
  if (!br)
    return false;
  Value *overflow = br->getCondition();
  match(overflow, PatternMatch::m_Not(PatternMatch::m_Value(overflow)));
  auto *bit = dyn_cast<ExtractValueInst>(overflow);
  auto *sub = bit ? dyn_cast<IntrinsicInst>(bit->getAggregateOperand()) : nullptr;
  return sub && sub->getIntrinsicID() == Intrinsic::ssub_with_overflow &&
         any_of(sub->users(), [&](User *result) {
           return result != bit && any_of(result->users(), [&](User *u) {
             auto *select = dyn_cast<SelectInst>(u);
             return select && select->hasMetadata(LLVMContext::MD_nosanitize) &&
                    is_contained(select->operands(), sub->getArgOperand(1));
           });
         });
}

// The kinds a division trap's branch condition checks: a divisor compared
// with 0, or INT_MIN / -1, through ands, ors and selects.
static void divremKinds(Value *v, std::set<std::string> &names) {
  SmallVector<Value *, 4> conditions{v};
  DenseSet<const Value *> seen;
  while (!conditions.empty()) {
    auto *cond = dyn_cast<Instruction>(conditions.pop_back_val());
    if (!cond || !seen.insert(cond).second)
      continue;
    if (auto *cmp = dyn_cast<ICmpInst>(cond)) {
      if (auto *k = dyn_cast<ConstantInt>(cmp->getOperand(1)))
        names.insert(k->isZero() ? "integer-divide-by-zero" : "signed-integer-overflow");
    } else if (cond->getType()->isIntegerTy(1) &&
               (cond->getOpcode() == Instruction::And || cond->getOpcode() == Instruction::Or ||
                isa<SelectInst>(cond))) {
      conditions.append(cond->op_begin(), cond->op_end());
    }
  }
}

// cond, the condition under which a division passes its trap, without the
// conjuncts that check only kinds in off (#446). Null when none is left.
static Value *keptDivremCondition(Value *cond, const std::set<std::string> &off) {
  DenseMap<Value *, Value *> kept;
  SmallVector<std::pair<Value *, bool>, 8> work{{cond, false}};
  while (!work.empty()) {
    auto [v, ready] = work.pop_back_val();
    if (!ready) {
      if (kept.contains(v))
        continue;
      auto *i = dyn_cast<BinaryOperator>(v);
      if (!i || i->getOpcode() != Instruction::And) {
        std::set<std::string> names;
        divremKinds(v, names);
        bool dropped = !names.empty() &&
                       all_of(names, [&](const std::string &n) { return off.count(n); });
        kept[v] = dropped ? nullptr : v;
        continue;
      }
      // Placeholder breaks cycles from self-referencing `and`s in unreachable code.
      kept[v] = v;
      work.push_back({v, true});
      work.push_back({i->getOperand(1), false});
      work.push_back({i->getOperand(0), false});
      continue;
    }
    auto *i = cast<BinaryOperator>(v);
    Value *x = i->getOperand(0), *y = i->getOperand(1);
    Value *a = kept[x], *b = kept[y];
    if (a == x && b == y)
      kept[v] = v;
    else if (!a || !b)
      kept[v] = a ? a : b;
    else
      kept[v] = BinaryOperator::CreateAnd(a, b, "", i->getIterator());
  }
  return kept[cond];
}

// The sanitizers, as -fsanitize= names them, that the branch from pred
// into trap, a call to llvm.ubsantrap, checks.
static void trapSanitizers(const CallBase &trap, BasicBlock *pred,
                           std::set<std::string> &names) {
  auto *code = cast<ConstantInt>(trap.getArgOperand(0));
  switch (code->getZExtValue()) {
  case 24: // VLABoundNotPositive
    names.insert("vla-bound");
    break;
  case 20: // ShiftOutOfBounds
    names.insert("shift");
    break;
  case 3: // DivremOverflow: a divisor of zero, or INT_MIN / -1
    if (auto *br = dyn_cast<CondBrInst>(pred->getTerminator()))
      divremKinds(br->getCondition(), names);
    break;
  case 0: case 12: case 13: case 21: // Add, Mul, Negate and SubOverflow
    for (Instruction &p : *pred)
      if (auto *ii = dyn_cast<IntrinsicInst>(&p))
        switch (ii->getIntrinsicID()) {
        case Intrinsic::sadd_with_overflow:
        case Intrinsic::ssub_with_overflow:
        case Intrinsic::smul_with_overflow:
          names.insert("signed-integer-overflow");
          break;
        case Intrinsic::uadd_with_overflow:
        case Intrinsic::usub_with_overflow:
        case Intrinsic::umul_with_overflow:
          names.insert("unsigned-integer-overflow");
          break;
        default:
          break;
        }
    break;
  }
}

// Leaves out the sanitizer checks of the kinds in off: a branch into a
// trap that checks only those kinds goes straight to its other successor.
// A division trap's branch that also checks a kind still on, and passes on
// an and of checks, keeps only the conjuncts of kinds still on; any other
// such branch keeps the trap.
static void dropSanitizerChecks(Module &m, const std::set<std::string> &off) {
  if (off.empty())
    return;
  SmallVector<std::pair<BasicBlock *, BasicBlock *>, 8> drop, split; // {pred, trap block}
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      auto *c = dyn_cast<CallBase>(&i);
      Function *callee = c ? calledFunction(*c) : nullptr;
      if (!callee || callee->getName() != "llvm.ubsantrap")
        continue;
      for (BasicBlock *pred : predecessors(c->getParent())) {
        std::set<std::string> names;
        trapSanitizers(*c, pred, names);
        if (!isa<CondBrInst>(pred->getTerminator()) || names.empty())
          continue;
        auto isOff = [&](const std::string &n) { return off.count(n) > 0; };
        if (all_of(names, isOff))
          drop.push_back({pred, c->getParent()});
        else if (any_of(names, isOff) && cast<ConstantInt>(c->getArgOperand(0))->equalsInt(3) &&
                 cast<CondBrInst>(pred->getTerminator())->getSuccessor(1) == c->getParent())
          split.push_back({pred, c->getParent()});
      }
    }
  for (auto [pred, trap] : split) {
    auto *br = cast<CondBrInst>(pred->getTerminator());
    br->setCondition(keptDivremCondition(br->getCondition(), off));
  }
  for (auto [pred, trap] : drop) {
    auto *br = cast<CondBrInst>(pred->getTerminator());
    BasicBlock *other = br->getSuccessor(br->getSuccessor(0) == trap ? 1 : 0);
    trap->removePredecessor(pred);
    UncondBrInst::Create(other, br->getIterator())->setDebugLoc(br->getDebugLoc());
    br->eraseFromParent();
  }
}

// Records the clang sanitizers whose traps the module holds, as -fsanitize=
// names them, in the named metadata vereda.sanitized, for the driver's
// [INFO] Checks line. It runs on the IR as loaded, before the passes reshape
// it: an overflow trap is signed or unsigned by the overflow intrinsics in
// the blocks that branch to it (with optimisation, clang shares one trap
// block between the checks of a function), and a division trap checks a
// divisor of zero or a signed overflow by what their branches compare.
static void recordSanitizers(Module &m) {
  std::set<std::string> names;
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      auto *c = dyn_cast<CallBase>(&i);
      Function *callee = c ? calledFunction(*c) : nullptr;
      if (!callee || callee->getName() != "llvm.ubsantrap")
        continue;
      for (BasicBlock *pred : predecessors(c->getParent())) {
        std::set<std::string> predNames;
        trapSanitizers(*c, pred, predNames);
        names.merge(predNames);
      }
    }
  if (names.empty())
    return;
  NamedMDNode *md = m.getOrInsertNamedMetadata("vereda.sanitized");
  for (const std::string &name : names)
    md->addOperand(MDNode::get(m.getContext(), MDString::get(m.getContext(), name)));
}

// Clang omits the trap location for parameter VLA bounds. Recover the
// checked expression before optimization removes its load and debug records.
static void locateVlaBound(CallBase &call, DenseMap<Function *, DebugLoc> &fallbacks) {
  if (call.getDebugLoc())
    return;
  if (BasicBlock *pred = call.getParent()->getSinglePredecessor())
    if (auto *br = dyn_cast<CondBrInst>(pred->getTerminator()))
      if (auto *cmp = dyn_cast<ICmpInst>(br->getCondition()))
        if (cmp->getPredicate() == ICmpInst::ICMP_SGT &&
            br->getSuccessor(1) == call.getParent() &&
            br->getSuccessor(0) != call.getParent())
          if (auto *zero = dyn_cast<ConstantInt>(cmp->getOperand(1)); zero && zero->isZero())
            if (auto *bound = dyn_cast<Instruction>(cmp->getOperand(0)))
              if (bound->getDebugLoc()) {
                call.setDebugLoc(bound->getDebugLoc());
                return;
              }
  auto [slot, fresh] = fallbacks.try_emplace(call.getFunction());
  if (!fresh) {
    call.setDebugLoc(slot->second);
    return;
  }
  // A parameter line is unambiguous only when all parameter declarations
  // agree. DILocalVariable has no column; do not invent one.
  const DILocalVariable *parameter = nullptr;
  bool ambiguous = false;
  for (Instruction &i : instructions(call.getFunction()))
    for (DbgRecord &record : i.getDbgRecordRange())
      if (auto *value = dyn_cast<DbgVariableRecord>(&record)) {
        auto *var = value->getVariable();
        if (var->isParameter() && var->getLine()) {
          if (parameter && (parameter->getLine() != var->getLine() ||
                            parameter->getFile() != var->getFile()))
            ambiguous = true;
          parameter = var;
        }
      }
  auto *sp = call.getFunction()->getSubprogram();
  if (parameter && !ambiguous)
    call.setDebugLoc(DILocation::get(call.getContext(), parameter->getLine(), 0,
                                   parameter->getScope()));
  else if (sp)
    call.setDebugLoc(DILocation::get(call.getContext(), sp->getLine(), 0, sp));
  slot->second = call.getDebugLoc();
}

// Names clang's division-overflow, shift and float-cast checks as ESBMC
// does, by the operation each guards, which InstCombine may move or merge
// later. Clang checks a signed shl's exponent and base in one branch; ESBMC
// reports a non-negative base that loses bits as an arithmetic overflow
// and the rest as undefined behaviour, so its trap is split in two.
static void nameSanitizerChecks(Module &m) {
  DenseMap<Function *, DebugLoc> vlaFallbacks;
  SmallVector<CallBase *, 8> calls;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallBase>(&i))
        if (Function *callee = calledFunction(*c))
          if (isSanitizerTrap(callee->getName()))
            calls.push_back(c);
  for (CallBase *c : calls) {
    StringRef callee = calledFunction(*c)->getName();
    auto *code = callee == "llvm.ubsantrap" ? cast<ConstantInt>(c->getArgOperand(0)) : nullptr;
    if (code && code->equalsInt(24)) // VLABoundNotPositive
      locateVlaBound(*c, vlaFallbacks);
    if (code && code->equalsInt(13) && guardsAbs(*c)) { // NegateOverflow
      nameCheck(*c, "arithmetic overflow on abs");
      continue;
    }
    Instruction *op = guardedOperation(*c);
    if (!op)
      continue;
    switch (op->getOpcode()) {
    case Instruction::SDiv:
    case Instruction::SRem:
    case Instruction::UDiv:
    case Instruction::URem: {
      // A trap whose branches check only the divisor is a division by zero.
      // The operation does not tell: a signed one may be gone, its trap kept.
      std::set<std::string> names;
      if (code)
        for (BasicBlock *pred : predecessors(c->getParent()))
          trapSanitizers(*c, pred, names);
      if (names.size() == 1 && names.count("integer-divide-by-zero"))
        nameCheck(*c, DivisionByZero);
      else if (op->getOpcode() == Instruction::SDiv || op->getOpcode() == Instruction::SRem)
        nameCheck(*c, std::string("arithmetic overflow on ") +
                          (op->getOpcode() == Instruction::SDiv ? "div" : "modulus"));
      break;
    }
    case Instruction::Shl:
    case Instruction::LShr:
    case Instruction::AShr: {
      nameCheck(*c, Twine("undefined behavior on shift operation ") + op->getOpcodeName());
      // Split only clang's signed shl shape: the predecessor branches on
      // exponent-ok and a phi of the base check, straight into the shl's
      // block. The base, defined above that block, then dominates the
      // predecessor and so the check's block.
      BasicBlock *check = c->getParent();
      BasicBlock *pred = check->getSinglePredecessor();
      auto *br = cast<CondBrInst>(pred->getTerminator());
      auto *both = dyn_cast<BinaryOperator>(br->getCondition());
      Value *base = op->getOperand(0);
      auto *baseInst = dyn_cast<Instruction>(base);
      if (op->getOpcode() != Instruction::Shl || !both || both->getOpcode() != Instruction::And ||
          isa<PHINode>(both->getOperand(0)) == isa<PHINode>(both->getOperand(1)) ||
          op->getParent()->getSinglePredecessor() != pred ||
          (baseInst && baseInst->getParent() == op->getParent()) || c != &check->front())
        break;
      Value *exponentOk = isa<PHINode>(both->getOperand(0)) ? both->getOperand(1)
                                                             : both->getOperand(0);
      LLVMContext &ctx = m.getContext();
      Function *f = check->getParent();
      BasicBlock *overflow = BasicBlock::Create(ctx, "shl.overflow", f);
      BasicBlock *undefined = BasicBlock::Create(ctx, "shl.undefined", f);
      for (BasicBlock *to : {overflow, undefined}) {
        Instruction *copy = c->clone();
        copy->insertInto(to, to->end());
        new UnreachableInst(ctx, to);
        if (to == overflow)
          nameCheck(*copy, "arithmetic overflow on shl");
      }
      check->getTerminator()->eraseFromParent();
      c->eraseFromParent();
      // Overflow as the second successor walks first, so a run that stops at
      // the first failure reports it before the undefined shift, as ESBMC.
      IRBuilder<> b(check);
      b.SetCurrentDebugLocation(op->getDebugLoc());
      Value *negative = b.CreateICmpSLT(base, Constant::getNullValue(base->getType()));
      b.CreateCondBr(b.CreateOr(b.CreateNot(exponentOk), negative), undefined, overflow);
      break;
    }
    case Instruction::FPToSI:
    case Instruction::FPToUI:
      nameCheck(*c, floatCastComment(*op));
      break;
    }
  }
}

// Instrument raw fptosi/fptoui instructions with exact C11 6.3.1.4p1 range
// checks (open bounds on the truncated value, rejecting NaN and infinities)
// without rounded floating-point limit constants.
static void checkFloatCasts(Module &m, const SmallPtrSetImpl<Function *> *only = nullptr) {
  for (Function &f : m) {
    if (only && !only->contains(&f))
      continue;
    SmallVector<CastInst *, 8> casts;
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CastInst>(&i);
          c && (c->getOpcode() == Instruction::FPToSI || c->getOpcode() == Instruction::FPToUI))
        casts.push_back(c);
    std::optional<DominatorTree> dt;
    if (!casts.empty())
      dt.emplace(f);
    for (CastInst *c : casts) {
      Value *src = c->getOperand(0);
      Type *srcTy = src->getType(), *dstTy = c->getType();
      if (isa<ScalableVectorType>(srcTy) || isa<ScalableVectorType>(dstTy))
        continue;
      Type *fpScalar = srcTy->getScalarType();
      Type *intScalar = dstTy->getScalarType();
      if (!fpScalar->isFloatingPointTy() || fpScalar->isPPC_FP128Ty() || !intScalar->isIntegerTy())
        continue;
      const fltSemantics &sem = fpScalar->getFltSemantics();
      unsigned width = intScalar->getIntegerBitWidth();
      unsigned prec = APFloat::semanticsPrecision(sem);
      int maxExp = APFloat::semanticsMaxExponent(sem);
      bool isSigned = c->getOpcode() == Instruction::FPToSI;
      auto splat = [&](const APFloat &val) -> Constant * {
        Constant *sc = ConstantFP::get(m.getContext(), val);
        if (auto *vt = dyn_cast<FixedVectorType>(srcTy))
          return ConstantVector::getSplat(vt->getElementCount(), sc);
        return sc;
      };
      // Upper bound: trunc(x) <= 2^E - 1  <=>  x < 2^E (exact power of two, or +inf).
      unsigned hiExp = isSigned ? width - 1 : width;
      APFloat hiVal = hiExp <= static_cast<unsigned>(maxExp)
                          ? scalbn(APFloat(sem, 1), static_cast<int>(hiExp),
                                   APFloat::rmNearestTiesToEven)
                          : APFloat::getInf(sem, false);
      // Lower bound: unsigned is x > -1.0; signed is x > -(2^(W-1) + 1) when
      // exact in sem (W <= prec), else x >= -2^(W-1) (no float lies between
      // -2^(W-1) and -2^(W-1) - 1 when ULP >= 2), or x > -inf if W-1 > maxExp.
      APFloat loVal(sem);
      CmpInst::Predicate loPred = CmpInst::FCMP_OGT;
      if (!isSigned) {
        loVal = APFloat(sem, 1);
        loVal.changeSign();
      } else if (width - 1 > static_cast<unsigned>(maxExp)) {
        loVal = APFloat::getInf(sem, true);
      } else if (width <= prec) {
        APInt mag = APInt::getOneBitSet(width + 1, width - 1) + 1;
        loVal.convertFromAPInt(mag, /*IsSigned=*/false, APFloat::rmNearestTiesToEven);
        loVal.changeSign();
      } else {
        loVal = scalbn(APFloat(sem, 1), static_cast<int>(width - 1),
                       APFloat::rmNearestTiesToEven);
        loVal.changeSign();
        loPred = CmpInst::FCMP_OGE;
      }
      if (!isa<FixedVectorType>(srcTy) && branchesProveCast(*c, *dt, loVal, loPred, hiVal))
        continue;
      IRBuilder<> b(c);
      b.SetCurrentDebugLocation(c->getDebugLoc());
      Value *loOk = b.CreateFCmp(loPred, src, splat(loVal));
      Value *hiOk = b.CreateFCmpOLT(src, splat(hiVal));
      Value *ok = b.CreateAnd(loOk, hiOk);
      if (auto *vt = dyn_cast<FixedVectorType>(srcTy)) {
        Value *all = b.getTrue();
        for (unsigned lane = 0; lane < vt->getNumElements(); ++lane)
          all = b.CreateAnd(all, b.CreateExtractElement(ok, b.getInt32(lane)));
        ok = all;
      }
      FunctionCallee check = m.getOrInsertFunction("__vereda_check_float_cast_overflow",
                                                   b.getVoidTy(), b.getInt1Ty());
      nameCheck(*b.CreateCall(check, {ok}), floatCastComment(*c));
    }
  }
}

// Multi-property walking continues after failed sanitizer traps and the
// division/float-cast abort handlers the walker recognises. Keep their branch
// successors visible to InstCombine, which otherwise erases later checks in
// the continuation of a constant failure. The caller removes the temporary
// opaque identity calls after optimisation.
static Function *keepSanitizerContinuations(Module &m) {
  SmallPtrSet<BasicBlock *, 16> traps;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallBase>(&i))
        if (Function *callee = calledFunction(*c))
          if (isSanitizerTrap(callee->getName()))
            traps.insert(c->getParent());
  // nameSanitizerChecks splits a signed shl's trap into a branch between two.
  SmallVector<BasicBlock *, 4> splits;
  for (BasicBlock *trap : traps)
    for (BasicBlock *pred : predecessors(trap))
      if (auto *br = dyn_cast<CondBrInst>(pred->getTerminator()))
        if (traps.contains(br->getSuccessor(0)) && traps.contains(br->getSuccessor(1)))
          splits.push_back(pred);
  traps.insert(splits.begin(), splits.end());
  SmallPtrSet<CondBrInst *, 16> seen;
  SmallVector<CondBrInst *, 16> branches;
  for (BasicBlock *trap : traps)
    for (BasicBlock *pred : predecessors(trap))
      if (auto *br = dyn_cast<CondBrInst>(pred->getTerminator()))
        if (seen.insert(br).second)
          branches.push_back(br);
  if (branches.empty())
    return nullptr;
  Type *boolean = Type::getInt1Ty(m.getContext());
  Function *identity = Function::Create(FunctionType::get(boolean, {boolean}, false),
                                       GlobalValue::ExternalLinkage,
                                       "__vereda_keep_sanitizer_condition", m);
  for (CondBrInst *br : branches) {
    IRBuilder<> b(br);
    br->setCondition(b.CreateCall(identity, {br->getCondition()}));
  }
  return identity;
}

// Recover the reaching SSA value of a private memory load (static alloca or
// non-captured global, whole or constant-offset field) across arbitrary CFG
// merges. Callers use this to expose SSA recurrences and bounds to overflow
// checks without altering other uses of the load.
class PrivateLoadForwarder {
  Function &f;
  DominatorTree &dt;
  const DataLayout &dl;
  bool allowGlobals;
  SmallPtrSet<Instruction *, 8> indirectCalls;
  bool scannedIndirect = false;

  struct GlobalInfo {
    bool eligible = false;
    SmallPtrSet<Instruction *, 8> clobbers;
    SmallPtrSet<Instruction *, 8> values; // matching stores & loads in f
  };
  DenseMap<std::tuple<GlobalVariable *, int64_t, Type *>, GlobalInfo> globals;

  void ensureIndirectCalls() {
    if (scannedIndirect)
      return;
    scannedIndirect = true;
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallBase>(&i); c && !c->getCalledFunction())
        indirectCalls.insert(c);
  }

  static bool rangesOverlap(int64_t aOff, uint64_t aSize, int64_t bOff, uint64_t bSize) {
    return aOff < bOff + int64_t(bSize) && bOff < aOff + int64_t(aSize);
  }

  const GlobalInfo &analyzeGlobal(GlobalVariable *g, int64_t offset, Type *loadTy) {
    auto key = std::tuple{g, offset, loadTy};
    auto [it, fresh] = globals.try_emplace(key);
    if (!fresh)
      return it->second;
    GlobalInfo &info = it->second;
    if (!allowGlobals || !g || !g->hasInitializer() || offset < 0 ||
        g->isThreadLocal() || g->isExternallyInitialized() || g->hasSection() ||
        g->getName().starts_with("__vereda_") ||
        !(g->hasLocalLinkage() || g->hasExternalLinkage()))
      return info;
    TypeSize loadSize = dl.getTypeStoreSize(loadTy);
    if (loadSize.isScalable() || PointerMayBeCaptured(g, true))
      return info;

    SmallVector<std::pair<Value *, int64_t>, 8> work{{g, 0}};
    SmallPtrSet<Value *, 16> seenPtrs;
    SmallVector<Function *, 8> writerFuncs;
    while (!work.empty()) {
      auto [ptr, curOff] = work.pop_back_val();
      if (!seenPtrs.insert(ptr).second)
        continue;
      for (Use &u : ptr->uses()) {
        User *user = u.getUser();
        if (auto *gep = dyn_cast<GEPOperator>(user)) {
          APInt delta(dl.getIndexSizeInBits(0), 0);
          if (!gep->accumulateConstantOffset(dl, delta))
            return info;
          work.push_back({gep, curOff + delta.getSExtValue()});
          continue;
        }
        if (auto *l = dyn_cast<LoadInst>(user); l && l->isSimple()) {
          if (l->getFunction() == &f && curOff == offset && l->getType() == loadTy)
            info.values.insert(l);
          continue;
        }
        auto *s = dyn_cast<StoreInst>(user);
        if (!s || !s->isSimple() || u.getOperandNo() != StoreInst::getPointerOperandIndex())
          return info;
        TypeSize storeSize = dl.getTypeStoreSize(s->getValueOperand()->getType());
        if (storeSize.isScalable())
          return info;
        if (!rangesOverlap(offset, loadSize.getFixedValue(), curOff, storeSize.getFixedValue()))
          continue;
        if (curOff == offset && s->getValueOperand()->getType() == loadTy) {
          if (s->getFunction() == &f)
            info.values.insert(s);
          writerFuncs.push_back(s->getFunction());
        } else {
          return info;
        }
      }
    }
    SmallPtrSet<Function *, 4> seenFuncs;
    while (!writerFuncs.empty()) {
      Function *callee = writerFuncs.pop_back_val();
      if (!seenFuncs.insert(callee).second)
        continue;
      for (Use &u : callee->uses()) {
        auto *c = dyn_cast<CallBase>(u.getUser());
        if (!c || !c->isCallee(&u))
          return info;
        if (c->getFunction() == &f)
          info.clobbers.insert(c);
        writerFuncs.push_back(c->getFunction());
      }
    }
    ensureIndirectCalls();
    info.eligible = true;
    return info;
  }

  Value *walkCFG(LoadInst &load, const SmallPtrSetImpl<Instruction *> &values,
                 const SmallPtrSetImpl<Instruction *> &clobbers, bool checkIndirect,
                 bool requireFound) const {
    SmallVector<BasicBlock::iterator> pending{load.getIterator()};
    SmallPtrSet<BasicBlock *, 16> visited;
    Instruction *source = nullptr;
    while (!pending.empty()) {
      auto end = pending.pop_back_val();
      BasicBlock *block = end.getNodeParent();
      bool stopped = false;
      for (Instruction &i : reverse(make_range(block->begin(), end))) {
        if (clobbers.contains(&i) || (checkIndirect && indirectCalls.contains(&i)))
          return nullptr;
        if (values.contains(&i)) {
          if (source && source != &i)
            return nullptr;
          source = &i;
          stopped = true;
          break;
        }
      }
      if (stopped)
        continue;
      if (pred_empty(block)) {
        if (requireFound)
          return nullptr;
        continue;
      }
      for (BasicBlock *pred : predecessors(block))
        if (visited.insert(pred).second)
          pending.push_back(pred->end());
    }
    if (!source || !dt.dominates(source, &load))
      return nullptr;
    if (auto *s = dyn_cast<StoreInst>(source))
      return s->getValueOperand();
    return source;
  }

public:
  PrivateLoadForwarder(Function &f, DominatorTree &dt, bool allowGlobals)
      : f(f), dt(dt), dl(f.getDataLayout()), allowGlobals(allowGlobals) {}

  Value *forward(LoadInst &load) {
    if (!load.isSimple() || !dt.isReachableFromEntry(load.getParent()))
      return nullptr;
    int64_t offset = 0;
    Value *base = GetPointerBaseWithConstantOffset(load.getPointerOperand(), offset, dl);
    if (auto *slot = dyn_cast<AllocaInst>(base)) {
      if (!slot->isStaticAlloca() || slot->isArrayAllocation() || offset < 0 ||
          PointerMayBeCaptured(slot, true))
        return nullptr;
      TypeSize loadSize = dl.getTypeStoreSize(load.getType());
      if (loadSize.isScalable())
        return nullptr;
      SmallVector<std::pair<Value *, std::optional<int64_t>>, 8> pointers{{slot, int64_t(0)}};
      SmallPtrSet<Value *, 16> seen;
      SmallPtrSet<Instruction *, 8> values, clobbers;
      while (!pointers.empty()) {
        auto [p, curOff] = pointers.pop_back_val();
        if (!seen.insert(p).second)
          continue;
        for (Use &use : p->uses()) {
          User *user = use.getUser();
          if (auto *gep = dyn_cast<GetElementPtrInst>(user)) {
            APInt delta(dl.getIndexSizeInBits(0), 0);
            std::optional<int64_t> nextOff;
            if (curOff && gep->accumulateConstantOffset(dl, delta))
              nextOff = *curOff + delta.getSExtValue();
            pointers.push_back({gep, nextOff});
            continue;
          }
          if (isa<PHINode, SelectInst>(user)) {
            pointers.push_back({user, std::nullopt});
            continue;
          }
          if (auto *read = dyn_cast<LoadInst>(user); read && read->isSimple())
            continue;
          if (auto *store = dyn_cast<StoreInst>(user);
              store && store->isSimple() &&
              use.getOperandNo() == StoreInst::getPointerOperandIndex()) {
            TypeSize storeSize = dl.getTypeStoreSize(store->getValueOperand()->getType());
            if (!storeSize.isScalable() && curOff) {
              if (!rangesOverlap(offset, loadSize.getFixedValue(), *curOff,
                                 storeSize.getFixedValue()))
                continue;
              if (*curOff == offset && store->getValueOperand()->getType() == load.getType()) {
                values.insert(store);
                continue;
              }
            }
            clobbers.insert(store);
            continue;
          }
          if (auto *ii = dyn_cast<IntrinsicInst>(user); ii && ii->isLifetimeStartOrEnd()) {
            clobbers.insert(ii);
            continue;
          }
          auto *call = dyn_cast<CallBase>(user);
          if (!call || !call->isArgOperand(&use) || !call->doesNotCapture(use.getOperandNo()) ||
              !call->onlyReadsMemory(use.getOperandNo()))
            return nullptr;
        }
      }
      return walkCFG(load, values, clobbers, /*checkIndirect=*/false, /*requireFound=*/false);
    }
    if (auto *g = dyn_cast<GlobalVariable>(base)) {
      const GlobalInfo &info = analyzeGlobal(g, offset, load.getType());
      if (!info.eligible)
        return nullptr;
      return walkCFG(load, info.values, info.clobbers, /*checkIndirect=*/true,
                     /*requireFound=*/true);
    }
    return nullptr;
  }
};

static void forwardOverflowInputs(Function &f, DominatorTree &dt) {
  PrivateLoadForwarder forwarder(f, dt, /*allowGlobals=*/true);
  SmallVector<Use *, 8> inputs;
  for (Instruction &i : instructions(f))
    if (auto *wo = dyn_cast<WithOverflowInst>(&i))
      for (Use &arg : wo->args())
        if (isa<LoadInst>(arg.get()))
          inputs.push_back(&arg);
  for (Use *arg : inputs)
    if (Value *v = forwarder.forward(*cast<LoadInst>(arg->get()));
        v && !isa<UndefValue>(v))
      arg->set(v);
}

// An overflow check is settled when the ranges its operands have at the call,
// as the branch conditions on the way bound them (a counter under its loop's
// guard, say), cannot overflow: its overflow bit is then false, and the trap
// it guards goes. A loop no bound unrolls is otherwise walked again and again
// for a check that holds in every iteration for a reason within the iteration
// (#1383). Run last, on registers (a promoted global counter is one only
// then) and after stripping UB assumptions, so that the ranges rest on
// values only; a range that may include undef is not used.
//
// LLVM's passes then settle what these ranges alone miss (#1410): CVP turns
// a proved operation into arithmetic with a no-wrap flag, from which
// InstCombine bounds a counter from below and folds the checks that depend
// on it, including the range comparison it makes of a doubling. Do not run
// SimplifyCFG: its UB-based pruning removes branches to bare unreachable
// (a checked event here), and predecessors with null accesses or zero
// divisors. InstCombine suffices to settle checks without that pruning.
// The query loop still runs first: LVI
// breaks a cycle where it first meets it, and CVP, asking at a loop header
// before the checks inside, caches the header's counter as unbounded and
// leaves a check this loop settles (bubblesort's j - 1).
static void settleOverflowChecks(Module &m, const TargetLibraryInfoImpl &library) {
  // function-attrs ran before this step. Even an empty function can be a
  // checked reach_error, or contain a checked unreachable. Its call is an
  // observable event to the walker, regardless of LLVM's memory effects.
  AttributeMask callAttrs;
  callAttrs.addAttribute(Attribute::WillReturn);
  // Even a nested callee can name a global in assembly without an IR use.
  bool forward = m.getModuleInlineAsm().empty() && !needsThreadModel(m);
  // Removing willreturn suffices to prevent unused-call deletion. Keep
  // memory effects: the walker uses them to bound bodyless calls' writes.
  for (Function &f : m) {
    if (!f.isIntrinsic())
      f.removeFnAttrs(callAttrs);
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallBase>(&i); c && !isa<IntrinsicInst>(c)) {
        forward &= !c->isInlineAsm() && !c->hasFnAttr(Attribute::ReturnsTwice);
        c->removeFnAttrs(callAttrs);
      }
  }
  ir::PassAnalyses analyses(&library);
  FunctionPassManager passes;
  passes.addPass(CorrelatedValuePropagationPass());
  passes.addPass(InstCombinePass(InstCombineOptions().setVerifyFixpoint(false)));
  // InstCombine may expose a new range predicate (e.g. a bounded abs).
  // Let CVP consume it while the separate guard edges remain.
  passes.addPass(CorrelatedValuePropagationPass());
  passes.addPass(InstCombinePass(InstCombineOptions().setVerifyFixpoint(false)));
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    // Keep this a settling step, not a new optimizer for functions without
    // integer overflow checks (including InstCombine's comparison form).
    if (none_of(instructions(f), [](const Instruction &i) {
          if (isa<WithOverflowInst>(i))
            return true;
          auto *ii = dyn_cast<IntrinsicInst>(&i);
          if (!ii || ii->getIntrinsicID() != Intrinsic::ubsantrap)
            return false;
          auto *code = dyn_cast<ConstantInt>(ii->getArgOperand(0));
          return code && (code->equalsInt(0) || code->equalsInt(12) ||
                          code->equalsInt(13) || code->equalsInt(21));
        }))
      continue;
    // LazyValueInfo takes an llvm.assume as known; the walker does not. Its
    // range for a division, a shift or a count leaves out the results LLVM
    // calls poison (a zero divisor, INT_MIN / -1, an oversized shift, abs of
    // INT_MIN, a count of zero), which the walker goes on with when their
    // own check is off. A function with one that can be poison is left alone.
    AssumptionCache ac(f);
    if (!ac.assumptions().empty() || any_of(instructions(f), [](const Instruction &i) {
          auto *amount = i.getNumOperands() > 1 ? dyn_cast<ConstantInt>(i.getOperand(1)) : nullptr;
          switch (i.getOpcode()) {
          case Instruction::SDiv:
          case Instruction::SRem:
            if (amount && amount->isMinusOne())
              return true;
            [[fallthrough]];
          case Instruction::UDiv:
          case Instruction::URem:
            return !amount || amount->isZero();
          case Instruction::Shl:
          case Instruction::LShr:
          case Instruction::AShr:
            return !amount || amount->getValue().uge(amount->getBitWidth());
          case Instruction::Call:
            if (auto *ii = dyn_cast<IntrinsicInst>(&i))
              switch (ii->getIntrinsicID()) {
              case Intrinsic::abs:
              case Intrinsic::ctlz:
              case Intrinsic::cttz:
                return !amount || !amount->isZero();
              default:
                break;
              }
            return false;
          default:
            return false;
          }
        }))
      continue;
    DominatorTree rangeDT(f);
    if (forward)
      forwardOverflowInputs(f, rangeDT);
    LazyValueInfo lvi(&f, &ac);
    // LVI can lose a loop-invariant operand's entry constraint while solving
    // the cycle of an inner loop. Query its dominating contexts as well. The
    // operand must already be defined there; otherwise a phi from a later
    // iteration would not denote the value constrained at that context.
    auto rangeAt = [&](const Use &use, ConstantRange range) {
      auto *at = cast<Instruction>(use.getUser());
      Value *value = use.get();
      if (isa<Constant>(value))
        return range;
      auto *definition = dyn_cast<Instruction>(value);
      auto *block = rangeDT.getNode(at->getParent());
      for (auto *node = block ? block->getIDom() : nullptr; node;
           node = node->getIDom()) {
        Instruction *context = node->getBlock()->getTerminator();
        if (definition && !rangeDT.dominates(definition, context))
          break;
        range = range.intersectWith(lvi.getConstantRange(value, context, false));
      }
      return range;
    };
    SmallVector<WeakVH, 8> settled;
    SmallSetVector<WithOverflowInst *, 8> proved;
    for (Instruction &i : make_early_inc_range(instructions(f))) {
      auto *bit = dyn_cast<ExtractValueInst>(&i);
      auto *wo = bit ? dyn_cast<WithOverflowInst>(bit->getAggregateOperand()) : nullptr;
      if (!wo || bit->getIndices()[0] != 1 || !bit->getType()->isIntegerTy())
        continue;
      ConstantRange left = lvi.getConstantRangeAtUse(wo->getArgOperandUse(0), false);
      ConstantRange right = lvi.getConstantRangeAtUse(wo->getArgOperandUse(1), false);
      auto noWrap = [&] {
        return ConstantRange::makeGuaranteedNoWrapRegion(wo->getBinaryOp(), right,
                                                        wo->getNoWrapKind()).contains(left);
      };
      if (!left.isEmptySet() && !right.isEmptySet() && !noWrap()) {
        left = rangeAt(wo->getArgOperandUse(0), left);
        right = rangeAt(wo->getArgOperandUse(1), right);
      }
      // An empty range is code LazyValueInfo holds unreachable; leave it.
      if (left.isEmptySet() || right.isEmptySet() || !noWrap())
        continue;
      for (User *u : bit->users())
        if (auto *br = dyn_cast<CondBrInst>(u))
          settled.push_back(br);
      proved.insert(wo);
      bit->replaceAllUsesWith(ConstantInt::getFalse(m.getContext()));
      bit->eraseFromParent();
    }
    // Expose the proved arithmetic as CVP does. Its no-wrap flag lets the
    // following passes derive a counter's lower bound through its phi, which
    // clearing only the overflow extract cannot express.
    for (WithOverflowInst *wo : proved) {
      IRBuilder<> builder(wo);
      Value *result = builder.CreateBinOp(wo->getBinaryOp(), wo->getLHS(), wo->getRHS());
      if (auto *op = dyn_cast<BinaryOperator>(result)) {
        op->setHasNoSignedWrap(wo->isSigned());
        op->setHasNoUnsignedWrap(!wo->isSigned());
      }
      Value *aggregate = builder.CreateInsertValue(Constant::getNullValue(wo->getType()), result, 0);
      wo->replaceAllUsesWith(aggregate);
      wo->eraseFromParent();
    }
    for (WeakVH &handle : settled) {
      auto *br = cast_or_null<CondBrInst>(handle);
      if (!br) // in a trap block deleted below
        continue;
      BasicBlock *trap = br->getSuccessor(0);
      ConstantFoldTerminator(br->getParent());
      if (pred_empty(trap))
        DeleteDeadBlock(trap);
    }
    // CVP can fold a pointer predicate exposed by model linking (e.g.
    // wordplay's stream null check). Removing even a redundant guard changes
    // the array formulas and can make solving much more expensive. Keep
    // pointer predicates opaque during integer settling, as keepNullChoices
    // does for library arguments in the earlier combining pass.
    SmallSetVector<Function *, 2> keeps;
    for (Instruction &i : make_early_inc_range(instructions(f)))
      if (auto *cmp = dyn_cast<ICmpInst>(&i);
          cmp && cmp->getOperand(0)->getType()->isPointerTy()) {
        auto *type = cast<PointerType>(cmp->getOperand(0)->getType());
        auto keep = m.getOrInsertFunction(
            ("__vereda_keep_settle_pointer." + Twine(type->getAddressSpace())).str(), type, type);
        cmp->setOperand(0, IRBuilder<>(cmp).CreateCall(keep, {cmp->getOperand(0)}));
        keeps.insert(cast<Function>(keep.getCallee()));
      }
    passes.run(f, analyses.functions);
    // InstCombine can erase a proved sanitizer trap while leaving its
    // constant guard in a loop header or latch. Fold only literal branches,
    // without inferring anything from a live unreachable instruction.
    SmallVector<CondBrInst *> deadGuards;
    for (BasicBlock &bb : f)
      if (auto *br = dyn_cast<CondBrInst>(bb.getTerminator());
          br && br->hasMetadata(LLVMContext::MD_nosanitize) &&
          isa<ConstantInt>(br->getCondition())) {
        BasicBlock *dead = br->getSuccessor(cast<ConstantInt>(br->getCondition())->isOne());
        if (dead->size() == 1 && isa<UnreachableInst>(dead->getTerminator()) &&
            dead->getSinglePredecessor() && !dead->hasAddressTaken())
          deadGuards.push_back(br);
      }
    for (auto *br : deadGuards) {
      unsigned taken = cast<ConstantInt>(br->getCondition())->isZero();
      BasicBlock *cont = br->getSuccessor(taken), *trap = br->getSuccessor(!taken);
      ConstantFoldTerminator(br->getParent());
      DeleteDeadBlock(trap);
      MergeBlockIntoPredecessor(cont);
    }
    // The passes delete the calls in the blocks they remove: find the rest
    // through their callee's uses, not through pointers to the calls.
    for (Function *keep : keeps) {
      for (User *user : make_early_inc_range(keep->users())) {
        auto *call = cast<CallInst>(user);
        call->replaceAllUsesWith(call->getArgOperand(0));
        call->eraseFromParent();
      }
      keep->eraseFromParent();
    }
  }
}

static void dropSafeChecks(Module &m, StringRef name) {
  Function *check = m.getFunction(name);
  if (!check)
    return;
  for (User *user : make_early_inc_range(check->users()))
    if (auto *call = dyn_cast<CallInst>(user))
      if (auto *ok = dyn_cast<ConstantInt>(call->getArgOperand(0)); ok && ok->isOne())
        call->eraseFromParent();
  if (check->use_empty())
    check->eraseFromParent();
}

// C2y permits null for a zero-length memory operation. System headers still
// declare these arguments nonnull; use our length-aware access checks instead
// of Clang's stronger header contract. Follow the recovering handler's paths
// to the guarded call, through any sibling argument checks.
// The argument a recovering nonnull handler checks: its block's single
// predecessor branches on the argument's comparison with null.
static const Value *nonnullHandlerArgument(const CallInst &handler) {
  const BasicBlock *pred = handler.getParent()->getSinglePredecessor();
  auto *br = pred ? dyn_cast<CondBrInst>(pred->getTerminator()) : nullptr;
  auto *cmp = br ? dyn_cast<ICmpInst>(br->getCondition()) : nullptr;
  if (!cmp || !cmp->isEquality())
    return nullptr;
  return isa<ConstantPointerNull>(cmp->getOperand(1))   ? cmp->getOperand(0)
         : isa<ConstantPointerNull>(cmp->getOperand(0)) ? cmp->getOperand(1)
                                                        : nullptr;
}

static bool lengthCheckedMemory(const Function &f, unsigned arity) {
  return f.isDeclaration() && arity == 3 &&
         is_contained<StringRef>({"memcpy", "memmove", "memset", "memcmp", "bcmp", "memchr"},
                                 f.getName());
}

static bool guardsMemoryOperation(const CallInst &handler) {
  const Value *arg = nonnullHandlerArgument(handler);
  if (!arg)
    return false;
  SmallVector<const BasicBlock *, 4> todo;
  SmallPtrSet<const BasicBlock *, 8> seen;
  for (const BasicBlock *next : successors(handler.getParent()))
    todo.push_back(next);
  bool found = false;
  while (!todo.empty()) {
    const BasicBlock *bb = todo.pop_back_val();
    if (!seen.insert(bb).second)
      continue;
    bool callFound = false;
    for (const Instruction &i : *bb) {
      auto *c = dyn_cast<CallBase>(&i);
      if (!c)
        continue;
      const Function *f = calledFunction(*c);
      if (f && f->getName() == "__ubsan_handle_nonnull_arg")
        continue;
      const DILocation *at = handler.getDebugLoc().get(),
                       *loc = c->getDebugLoc().get();
      // Memory intrinsics have a distinct debug atom for the same call.
      if (!at || !loc || at->getLine() != loc->getLine() ||
          at->getColumn() != loc->getColumn() ||
          at->getScope() != loc->getScope() ||
          at->getInlinedAt() != loc->getInlinedAt() ||
          none_of(c->args(), [&](const Use &use) { return use.get() == arg; }))
        return false;
      bool memory = isa<MemIntrinsic>(c);
      if (f)
        memory |= lengthCheckedMemory(*f, c->arg_size());
      if (!memory)
        return false;
      found = callFound = true;
      break;
    }
    if (callFound)
      continue;
    if (!isa<UncondBrInst, CondBrInst>(bb->getTerminator()))
      return false;
    for (const BasicBlock *next : successors(bb))
      todo.push_back(next);
  }
  return found;
}

// Snapshot front-end contracts before any loader transformation can infer
// nonnull. Definitions retain Clang's source attributes, including C static
// array parameters; declaration-only library contracts are handled below.
static void sourceNonnull(Module &m, bool enabled) {
  if (!enabled)
    return;
  for (Function &f : m) {
    if (f.isIntrinsic() || lengthCheckedMemory(f, f.arg_size()))
      continue;
    for (Argument &arg : f.args()) {
      bool declared = f.getAttributes().hasParamAttr(arg.getArgNo(), "vereda.source.nonnull");
      if (arg.getType()->isPointerTy() && !arg.hasByValAttr() && !arg.hasStructRetAttr() &&
          (declared || (!f.isDeclaration() && arg.hasNonNullAttr())))
        arg.addAttr(Attribute::get(m.getContext(), "vereda.nonnull"));
    }
  }
}

// The stream argument of the C library calls that dereference it, as glibc's
// <stdio.h> and <wchar.h> declare them (nonnull, or for the wide calls, which
// glibc leaves unmarked, C17 7.29.2 and 7.29.3), or -1. A program may declare
// them itself without the attribute, as many .i files do (#1505); a null
// stream is undefined either way, and glibc dereferences it. fflush is not
// here: fflush(NULL) flushes every stream.
static int streamArgument(StringRef name) {
  return StringSwitch<int>(name)
      .Cases({"fclose", "setbuf", "setvbuf", "setbuffer", "setlinebuf", "fprintf",
              "vfprintf", "fscanf", "vfscanf", "__isoc99_fscanf", "__isoc99_vfscanf",
              "__isoc23_fscanf", "__isoc23_vfscanf", "fgetc", "getc", "fgetc_unlocked",
              "getc_unlocked", "_IO_getc", "getw", "fseek", "ftell", "rewind", "fseeko", "ftello",
              "fgetpos", "fsetpos", "fseeko64", "ftello64", "fgetpos64", "fsetpos64",
              "clearerr", "feof", "ferror", "clearerr_unlocked", "feof_unlocked",
              "ferror_unlocked", "fileno", "fileno_unlocked", "pclose", "flockfile",
              "ftrylockfile", "funlockfile", "__fprintf_chk", "__vfprintf_chk", "fgetwc",
              "getwc", "fgetwc_unlocked", "getwc_unlocked", "fwide", "fwprintf", "vfwprintf", "fwscanf", "vfwscanf",
              "__isoc99_fwscanf", "__isoc99_vfwscanf", "__isoc23_fwscanf",
              "__isoc23_vfwscanf"},
             0)
      .Cases({"fputc", "putc", "fputc_unlocked", "putc_unlocked", "_IO_putc", "putw", "fputs",
              "fputs_unlocked", "ungetc", "fputwc", "putwc", "fputws", "ungetwc",
              "fputwc_unlocked", "putwc_unlocked", "fputws_unlocked"},
             1)
      .Cases({"freopen", "freopen64", "fgets", "fgets_unlocked", "getline", "fgetws",
              "fgetws_unlocked"}, 2)
      .Cases({"fread", "fwrite", "fread_unlocked", "fwrite_unlocked", "getdelim",
              "__getdelim", "__fgets_chk", "__fgets_unlocked_chk"},
             3)
      .Cases({"__fread_chk", "__fread_unlocked_chk"}, 4)
      .Default(-1);
}

// The format argument of the formatted input and output calls (C17 7.21.6,
// 7.29.2) and of syslog, wcsftime and strfmon, with glibc's __isoc99_,
// __isoc23_ and _chk names, or -1. glibc declares none of them nonnull, yet
// reads each format at once, so a null one crashes (#1596). sprintf,
// snprintf, asprintf, their v-forms and strftime are not here: their models
// read the format, which checks it at the call already.
static int formatArgument(StringRef name) {
  name = ir::stripIsocPrefix(name);
  return StringSwitch<int>(name)
      .Cases({"printf", "vprintf", "scanf", "vscanf", "wprintf", "vwprintf", "wscanf",
              "vwscanf"},
             0)
      .Cases({"fprintf", "vfprintf", "dprintf", "vdprintf", "fscanf", "vfscanf", "sscanf",
              "vsscanf", "fwprintf", "vfwprintf", "fwscanf", "vfwscanf", "swscanf", "vswscanf",
              "syslog", "vsyslog", "__printf_chk", "__vprintf_chk", "__wprintf_chk",
              "__vwprintf_chk"},
             1)
      .Cases({"swprintf", "vswprintf", "wcsftime", "strfmon", "__fprintf_chk",
              "__vfprintf_chk", "__dprintf_chk", "__vdprintf_chk", "__fwprintf_chk",
              "__vfwprintf_chk", "__syslog_chk", "__vsyslog_chk"},
             2)
      .Cases({"__swprintf_chk", "__vswprintf_chk"}, 4)
      .Default(-1);
}

// Whether argument n of the C library function called name must not be
// null whatever its declaration says: its stream, its format, or the string
// an output call reads that has no model to read it.
static bool contracted(StringRef name, unsigned n) {
  if (n == 0 && is_contained<StringRef>({"fputs_unlocked", "fputws", "fputws_unlocked"}, name))
    return true;
  return int(n) == streamArgument(name) || int(n) == formatArgument(name);
}

// Checks that arg, a contracted argument, is not null.
static void checkNonnull(IRBuilder<> &b, Value *arg) {
  Module &m = *b.GetInsertBlock()->getModule();
  FunctionCallee check =
      m.getOrInsertFunction("__vereda_check_nonnull", b.getVoidTy(), arg->getType());
  auto *fn = cast<Function>(check.getCallee());
  fn->setDoesNotThrow();
  fn->setOnlyAccessesInaccessibleMemory();
  fn->addParamAttr(0, Attribute::getWithCaptureInfo(m.getContext(), CaptureInfo::none()));
  b.CreateCall(check, {arg});
}

// Clang folds a literal null argument's check to a constant branch.
// Its diagnostic descriptor still identifies the one-based argument.
// Drop the handler only when the continuation checks that same slot
// unconditionally. Other arguments can be the very same null constant.
static bool redundantLiteralNonnull(const CallInst &handler) {
  const BasicBlock *block = handler.getParent();
  const BasicBlock *pred = block->getSinglePredecessor();
  auto *br = pred ? dyn_cast<CondBrInst>(pred->getTerminator()) : nullptr;
  auto *cond = br ? dyn_cast<ConstantInt>(br->getCondition()) : nullptr;
  if (!cond || !cond->isZero() || br->getSuccessor(1) != block ||
      br->getSuccessor(0) != block->getSingleSuccessor() || handler.arg_empty())
    return false;
  auto *call = dyn_cast<CallInst>(&*br->getSuccessor(0)->getFirstNonPHIIt());
  auto *callee = call ? calledFunction(*call) : nullptr;
  if (!callee || !callee->isDeclaration() || callee->isIntrinsic() ||
      call->getDebugLoc() != handler.getDebugLoc())
    return false;
  auto *data = dyn_cast<GlobalVariable>(handler.getArgOperand(0));
  auto *desc = data && data->hasInitializer()
                   ? dyn_cast<ConstantStruct>(data->getInitializer()) : nullptr;
  auto *index = desc && desc->getNumOperands() == 3
                    ? dyn_cast<ConstantInt>(desc->getOperand(2)) : nullptr;
  if (!index || index->isZero() || index->getValue().ugt(call->arg_size()))
    return false;
  unsigned n = index->getZExtValue() - 1;
  return isa<ConstantPointerNull>(call->getArgOperand(n)) &&
         (contracted(callee->getName(), n) || call->paramHasAttr(n, Attribute::NonNull));
}

// Clang's nonnull-attribute checks retain source declaration contracts that
// are not represented by LLVM parameter attributes. Raw IR may instead carry
// nonnull on a declaration or call. Preserve those contracts before stripping
// UB assumptions, and leave definitions (including later library models) alone.
// The stream and format of a stdio call (contracted) are checked whatever
// the declaration says. An indirect call's target is known only after mem2reg,
// which may make the call direct, or once lowerCalls has. Until then the
// call is marked vereda.indirect and the target's contract stays a
// vereda.nonnull mark on its parameter, which lowerCalls checks for each of
// the call's targets (#1536) unless the call's own nonnull was checked here.
static void checkNonnullArguments(Module &m, bool enabled) {
  if (enabled)
    for (Function &f : m)
      if (f.isDeclaration() && !f.isIntrinsic())
        for (unsigned n = 0; n < f.arg_size(); ++n)
          if (f.getArg(n)->getType()->isPointerTy() &&
              (f.hasParamAttribute(n, Attribute::NonNull) || contracted(f.getName(), n)))
            f.addParamAttr(n, Attribute::get(m.getContext(), "vereda.nonnull"));
  // The arguments clang's handlers check, by the location of their call: a
  // stream or format so checked, as one declared nonnull, needs no second check.
  DenseSet<std::pair<const DILocation *, const Value *>> handled;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&i))
        if (Function *callee = calledFunction(*c);
            callee && callee->getName() == "__ubsan_handle_nonnull_arg")
          handled.insert({c->getDebugLoc().get(), nonnullHandlerArgument(*c)});
  for (Function &f : m)
    for (Instruction &i : make_early_inc_range(instructions(f))) {
      auto *c = dyn_cast<CallInst>(&i);
      Function *callee = c ? calledFunction(*c) : nullptr;
      if (!c)
        continue;
      if (callee && callee->getName() == "__ubsan_handle_nonnull_arg") {
        if (!enabled || guardsMemoryOperation(*c) || redundantLiteralNonnull(*c))
          c->eraseFromParent();
        else
          // Only the failing branch and its source location are needed. Drop
          // the runtime diagnostic descriptor before object layout analysis.
          c->setArgOperand(0, ConstantPointerNull::get(cast<PointerType>(
                                  c->getArgOperand(0)->getType())));
        continue;
      }
      if (!enabled ||
          (callee && (!callee->isDeclaration() || callee->isIntrinsic())))
        continue;
      for (unsigned n = 0; n < c->arg_size(); ++n) {
        Value *arg = c->getArgOperand(n);
        if (!arg->getType()->isPointerTy() ||
            (!c->paramHasAttr(n, Attribute::NonNull) &&
             (!callee || !contracted(callee->getName(), n) ||
              handled.contains({c->getDebugLoc().get(), arg}))))
          continue;
        IRBuilder<> b(c);
        checkNonnull(b, arg);
        if (!callee) // checked whatever the target
          c->addParamAttr(n, Attribute::get(m.getContext(), "vereda.nonnull"));
      }
      if (!callee)
        c->setMetadata("vereda.indirect", MDNode::get(m.getContext(), {}));
    }
}

// Constant expressions carry the same wrap promises as instructions. Build
// a clean graph from the leaves up before changing any uses: replacing a child
// directly can constant-fold its users with their old, untrusted flags.
static void stripConstantUBAssumptions(Module &m) {
  SmallVector<std::pair<Constant *, bool>, 32> work;
  SmallPtrSet<Constant *, 32> seen;
  // Globals and constants without operands (integers, nulls, data arrays)
  // hold no expression: a table of a million entries would otherwise put
  // each field of each entry on the list, on every call.
  auto add = [&](Value *v) {
    if (auto *c = dyn_cast_or_null<Constant>(v); c && !isa<GlobalValue>(c) && c->getNumOperands())
      work.emplace_back(c, false);
  };
  auto addOperands = [&](User &u) {
    for (Value *v : u.operand_values())
      add(v);
  };
  for (GlobalValue &g : m.global_values())
    addOperands(g);
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      addOperands(i);
      for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange())) {
        for (Value *v : d.location_ops())
          add(v);
        if (d.isDbgAssign())
          add(d.getAddress());
      }
    }
  // Only the constants that change, each after its operands: an initialiser
  // none of whose expressions carries a promise is neither rebuilt nor
  // recorded.
  DenseMap<Constant *, Constant *> clean;
  auto remap = [&](Constant *c) { return clean.lookup_or(c, c); };
  while (!work.empty()) {
    auto [c, ready] = work.pop_back_val();
    if (!ready) {
      if (seen.insert(c).second) {
        work.emplace_back(c, true);
        addOperands(*c);
      }
      continue;
    }
    Constant *value;
    if (auto *e = dyn_cast<ConstantExpr>(c)) {
      SmallVector<Constant *, 8> operands;
      for (Value *op : e->operand_values())
        operands.push_back(remap(cast<Constant>(op)));
      if (auto *gep = dyn_cast<GEPOperator>(e))
        value = ConstantExpr::getGetElementPtr(gep->getSourceElementType(), operands[0],
                                              ArrayRef(operands).drop_front(),
                                              GEPNoWrapFlags::none());
      else if (Instruction::isBinaryOp(e->getOpcode()))
        value = ConstantExpr::get(e->getOpcode(), operands[0], operands[1], /*Flags=*/0);
      else
        value = e->getWithOperands(operands);
    } else {
      if (none_of(c->operand_values(), [&](Value *op) {
            auto *o = dyn_cast<Constant>(op);
            return o && clean.contains(o);
          }))
        continue;
      ValueToValueMapTy operands; // all given, so that MapValue rebuilds c alone
      for (Value *op : c->operand_values())
        if (auto *o = dyn_cast<Constant>(op))
          operands[o] = remap(o);
      value = MapValue(c, operands);
    }
    if (value != c)
      clean[c] = value;
  }
  if (clean.empty())
    return;
  auto remapOperands = [&](User &u) {
    for (Use &op : u.operands())
      if (auto *c = dyn_cast<Constant>(op.get()))
        op.set(remap(c));
  };
  for (GlobalValue &g : m.global_values())
    remapOperands(g);
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      remapOperands(i);
      for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange())) {
        for (unsigned n = 0; n < d.getNumVariableLocationOps(); ++n)
          if (auto *c = dyn_cast_or_null<Constant>(d.getVariableLocationOp(n)))
            d.replaceVariableLocationOp(n, remap(c));
        if (d.isDbgAssign())
          if (auto *c = dyn_cast_or_null<Constant>(d.getAddress()))
            d.setAddress(remap(c));
      }
    }
}

// Poison-generating flags, attributes and metadata let LLVM assume no
// undefined behaviour; the walker must not. Strip them before and between
// combining passes (which would fold checks with them), and after passes
// which may infer them back, as inferattrs infers mustprogress.
// Strip an or's disjoint from input and newly linked model functions. The
// models run InstCombine before their UB assumptions have been stripped,
// so their disjoint flags may depend on those assumptions. In the program,
// later InstCombine runs on stripped IR and proves the operands share no
// one bit; keep those flags so SCEV can read the or as an add again. The
// encoder requires its own known-bits proof before encoding an add.
static void stripUBAssumptions(Module &m, bool input = false) {
  stripConstantUBAssumptions(m);
  AttributeMask ubAttrs;
  for (auto k : {Attribute::NoUndef, Attribute::NonNull, Attribute::Dereferenceable,
                 Attribute::DereferenceableOrNull, Attribute::Range, Attribute::OptimizeNone,
                 Attribute::MustProgress})
    ubAttrs.addAttribute(k);
  for (Function &f : m) {
    f.removeFnAttrs(ubAttrs);
    f.removeRetAttrs(ubAttrs);
    for (unsigned i = 0; i < f.arg_size(); ++i)
      f.removeParamAttrs(i, ubAttrs);
    for (Instruction &inst : instructions(f)) {
      if (isa<OverflowingBinaryOperator>(inst) || isa<TruncInst>(inst)) {
        inst.setHasNoUnsignedWrap(false);
        inst.setHasNoSignedWrap(false);
      }
      if (isa<PossiblyExactOperator>(inst))
        inst.setIsExact(false);
      if (isa<PossiblyNonNegInst>(inst))
        inst.setNonNeg(false);
      if (auto *d = dyn_cast<PossiblyDisjointInst>(&inst); d && input)
        d->setIsDisjoint(false);
      if (auto *c = dyn_cast<ICmpInst>(&inst))
        c->setSameSign(false);
      if (auto *gep = dyn_cast<GetElementPtrInst>(&inst))
        gep->setNoWrapFlags(GEPNoWrapFlags::none());
      if (auto *call = dyn_cast<CallBase>(&inst)) {
        call->removeFnAttrs(ubAttrs);
        call->removeRetAttrs(ubAttrs);
        for (unsigned i = 0; i < call->arg_size(); ++i)
          call->removeParamAttrs(i, ubAttrs);
      }
      for (unsigned md : {LLVMContext::MD_range, LLVMContext::MD_nonnull,
                          LLVMContext::MD_noundef, LLVMContext::MD_dereferenceable,
                          LLVMContext::MD_dereferenceable_or_null, LLVMContext::MD_align})
        inst.setMetadata(md, nullptr);
    }
  }
}

// Whether a value of type from can stand for one of type to, as in CBMC's
// function_is_type_compatible: integers and pointers of any width for each
// other, other types of the same size bit for bit.
static bool convertible(Type *from, Type *to, const DataLayout &dl) {
  auto scalar = [](Type *ty) { return ty->isIntegerTy() || ty->isPointerTy(); };
  if (from == to || (scalar(from) && scalar(to)))
    return true;
  return from->isSized() && to->isSized() && !from->isAggregateType() &&
         !to->isAggregateType() && dl.getTypeSizeInBits(from) == dl.getTypeSizeInBits(to);
}

static Value *convert(IRBuilder<> &b, Value *v, Type *to, const DataLayout &dl) {
  if (v->getType() == to)
    return v;
  // Through an integer: a pointer by its address, anything else by its bits.
  if (v->getType()->isPointerTy())
    v = b.CreatePtrToInt(v, dl.getIntPtrType(v->getType()));
  else if (!v->getType()->isIntegerTy())
    v = b.CreateBitCast(v, b.getIntNTy(dl.getTypeSizeInBits(v->getType())));
  if (to->isPointerTy())
    return b.CreateIntToPtr(v, to);
  if (to->isIntegerTy())
    return b.CreateZExtOrTrunc(v, to);
  return b.CreateBitCast(b.CreateZExtOrTrunc(v, b.getIntNTy(dl.getTypeSizeInBits(to))), to);
}

// A C type as clang's call graph section names it: the Itanium mangling of
// the type after _ZTS, with ".generalized" after it. Kinds: 'b' a builtin
// (text its code), 'n' a tag or typedef name, 'q' qualifiers (text) on sub[0],
// 'P' a pointer to sub[0], 'A' an array of sub[0] (text its size, empty if
// unknown), 'F' a function returning sub[0] with the other subs as
// parameters (text "u" without a prototype, "z" variadic).
namespace {
struct CType {
  char kind;
  std::string text;
  std::vector<CType> sub;
};

struct CTypeParser {
  StringRef s;
  std::vector<CType> substitutions;

  std::optional<CType> parse() {
    if (s.empty())
      return std::nullopt;
    char k = s.front();
    if (StringRef("vwbcahstijlmxynofdegz").contains(k)) {
      s = s.drop_front();
      return CType{'b', std::string(1, k), {}};
    }
    if (k == 'D' && s.size() > 1 && StringRef("nhfdeisuac").contains(s[1])) {
      CType t{'b', s.take_front(2).str(), {}};
      s = s.drop_front(2);
      return t;
    }
    std::optional<CType> t;
    if (isDigit(k)) {
      unsigned n;
      if (s.consumeInteger(10, n) || s.size() < n)
        return std::nullopt;
      t = CType{'n', s.take_front(n).str(), {}};
      s = s.drop_front(n);
    } else if (k == 'S') { // a substitution, S_ then S0_, S1_, ... in base 36
      size_t end = s.find('_');
      if (end == StringRef::npos)
        return std::nullopt;
      unsigned n = 0;
      if (end > 1 && s.substr(1, end - 1).getAsInteger(36, n))
        return std::nullopt;
      n += end > 1;
      s = s.drop_front(end + 1);
      if (n >= substitutions.size())
        return std::nullopt;
      return substitutions[n];
    } else if (k == 'K' || k == 'V' || k == 'r') {
      size_t n = s.find_first_not_of("rVK");
      std::string quals = s.take_front(n).str();
      s = s.drop_front(n);
      auto inner = parse();
      if (!inner)
        return std::nullopt;
      t = CType{'q', quals, {*inner}};
    } else if (k == 'P') {
      s = s.drop_front();
      auto inner = parse();
      if (!inner)
        return std::nullopt;
      t = CType{'P', "", {*inner}};
    } else if (k == 'A') {
      size_t end = s.find('_');
      if (end == StringRef::npos)
        return std::nullopt;
      std::string size = s.substr(1, end - 1).str();
      s = s.drop_front(end + 1);
      auto inner = parse();
      if (!inner)
        return std::nullopt;
      t = CType{'A', size, {*inner}};
    } else if (k == 'F') {
      s = s.drop_front();
      t = CType{'F', "", {}};
      while (!s.consume_front("E")) {
        auto part = parse();
        if (!part)
          return std::nullopt;
        t->sub.push_back(*part);
      }
      if (t->sub.empty())
        return std::nullopt;
      if (t->sub.size() == 1)
        t->text = "u"; // int () names a function without a prototype
      else if (t->sub.size() == 2 && t->sub[1].kind == 'b' && t->sub[1].text == "v")
        t->sub.pop_back(); // int (void)
      else if (t->sub.back().kind == 'b' && t->sub.back().text == "z")
        t->text = "z", t->sub.pop_back();
    } else {
      return std::nullopt;
    }
    substitutions.push_back(*t);
    return t;
  }
};
} // namespace

static std::optional<CType> cType(const Metadata *id) {
  auto *node = dyn_cast_or_null<MDNode>(id);
  auto *name = node && node->getNumOperands() == 1 ? dyn_cast<MDString>(node->getOperand(0))
                                                   : nullptr;
  StringRef text = name ? name->getString() : "";
  if (!text.consume_front("_ZTS") || !text.consume_back(".generalized"))
    return std::nullopt;
  CTypeParser parser{text, {}};
  auto t = parser.parse();
  return t && parser.s.empty() && t->kind == 'F' ? t : std::nullopt;
}

// Whether C may count a and b compatible (C17 6.2.7). A name against an
// integer type may be an enum against its compatible type (6.7.2.2p4), and a
// function without a prototype matches any with the same result; only
// differences C never allows answer false.
static bool mayBeCompatible(const CType &a, const CType &b) {
  if ((a.kind == 'n' && b.kind == 'b') || (a.kind == 'b' && b.kind == 'n'))
    return true;
  if (a.kind != b.kind)
    return false;
  switch (a.kind) {
  case 'b':
  case 'n':
    return a.text == b.text;
  case 'A':
    if (!a.text.empty() && !b.text.empty() && a.text != b.text)
      return false;
    return mayBeCompatible(a.sub[0], b.sub[0]);
  case 'F':
    if (!mayBeCompatible(a.sub[0], b.sub[0]))
      return false;
    if (a.text == "u" || b.text == "u")
      return true;
    return a.text == b.text && a.sub.size() == b.sub.size() &&
           std::equal(a.sub.begin() + 1, a.sub.end(), b.sub.begin() + 1, mayBeCompatible);
  default: // 'P', 'q'
    return a.text == b.text && mayBeCompatible(a.sub[0], b.sub[0]);
  }
}

// Whether call c may run f: the same type, the same number of parameters
// each convertible, or no parameters at all, as a definition without a
// prototype has. The result must convert too unless unused. A variadic call
// is taken as typed by its arguments, as CBMC does: through a pointer
// without a prototype, clang calls with type (...). Through a pointer, a
// call returning void runs only functions returning void and the other way
// round, as calling a function through another type is undefined (C17
// 6.5.2.2p9); CBMC is laxer, but ESBMC calls only what its value sets give,
// and a lax match let a void (*)(T *) call run an int (*)(U *) probe (#775).
static bool compatible(const CallInst &c, const Function &f, const DataLayout &dl) {
  FunctionType *call = c.getFunctionType(), *ft = f.getFunctionType();
  if (call == ft)
    return true;
  if (f.isIntrinsic() || ft->isVarArg())
    return false;
  if (!isa<Function>(c.getCalledOperand()->stripPointerCasts()) &&
      call->getReturnType()->isVoidTy() != ft->getReturnType()->isVoidTy())
    return false;
  if (!call->getReturnType()->isVoidTy() && !c.use_empty() &&
      (ft->getReturnType()->isVoidTy() ||
       !convertible(ft->getReturnType(), call->getReturnType(), dl)))
    return false;
  if (ft->getNumParams() == 0)
    return true;
  if (ft->getNumParams() != c.arg_size() ||
      (!call->isVarArg() && call->getNumParams() != c.arg_size()))
    return false;
  for (unsigned i = 0; i < ft->getNumParams(); ++i)
    if (!convertible(c.getArgOperand(i)->getType(), ft->getParamType(i), dl))
      return false;
  return true;
}

// A call to f with c's arguments, converted to f's parameters, and its
// result converted to c's type, null when void, unused or never returned.
// A call that does not return stays last before its block's end, where the
// walker looks for it.
static std::pair<CallInst *, Value *> callAs(IRBuilder<> &b, CallInst &c, Function &f,
                                             const DataLayout &dl) {
  CallInst *direct;
  if (c.getFunctionType() == f.getFunctionType()) {
    direct = cast<CallInst>(c.clone());
    direct->setCalledOperand(&f);
    direct->setTailCallKind(CallInst::TCK_None); // no longer before its ret
    b.Insert(direct);
  } else {
    SmallVector<Value *, 4> args;
    for (unsigned i = 0; i < f.arg_size(); ++i) // extra arguments are dropped
      args.push_back(convert(b, c.getArgOperand(i), f.getArg(i)->getType(), dl));
    direct = b.CreateCall(&f, args);
  }
  if (c.doesNotReturn() || f.doesNotReturn()) {
    direct->setDoesNotReturn();
    return {direct, nullptr};
  }
  if (c.getType()->isVoidTy() || f.getReturnType()->isVoidTy())
    return {direct, nullptr};
  return {direct, convert(b, direct, c.getType(), dl)};
}

// InstCombine supplies zero for a missing actual when it adapts a direct
// call's signature. Hide that target until the pass finishes so the walker
// can bind the absent formal to a fresh value instead.
static SmallVector<Function *, 2> keepMissingArguments(Module &m) {
  DenseMap<Type *, Function *> keepers;
  SmallVector<Function *, 2> saved;
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      auto *call = dyn_cast<CallBase>(&i);
      Function *callee = call ? calledFunction(*call) : nullptr;
      if (!callee || callee->isDeclaration() || call->arg_size() >= callee->arg_size())
        continue;
      Value *target = call->getCalledOperand();
      Function *&keep = keepers[target->getType()];
      if (!keep) {
        keep = Function::Create(FunctionType::get(target->getType(), {target->getType()}, false),
                                GlobalValue::ExternalLinkage, "__vereda_keep_missing_arguments", m);
        saved.push_back(keep);
      }
      call->setCalledOperand(IRBuilder<>(call).CreateCall(keep, {target}));
    }
  return saved;
}

static void restoreMissingArguments(ArrayRef<Function *> saved) {
  for (Function *keep : saved) {
    for (User *u : make_early_inc_range(keep->users())) {
      auto *call = cast<CallInst>(u);
      call->replaceAllUsesWith(call->getArgOperand(0));
      call->eraseFromParent();
    }
    keep->eraseFromParent();
  }
}

// Accept only pointer slots or arrays of them. Address GEPs below must
// preserve whole-slot boundaries, including the byte GEPs SROA produces.
static bool functionSlots(Type *t) {
  while (auto *a = dyn_cast<ArrayType>(t))
    t = a->getElementType();
  return t->isPointerTy();
}

// Lowering a call edits its caller. Retain the writer instructions of
// other functions, but always read their current operands and attributes.
// A later split can move a load, so dominators share the same lifetime.
struct FunctionObjects {
  DenseMap<Function *, SmallVector<Instruction *, 4>> writes;
  DenseMap<Function *, std::unique_ptr<DominatorTree>> trees;

  ArrayRef<Instruction *> writers(Function &f) {
    auto [it, fresh] = writes.try_emplace(&f);
    if (fresh)
      for (Instruction &i : instructions(f))
        if (isa<CallBase>(i) || i.mayWriteToMemory())
          it->second.push_back(&i);
    return it->second;
  }

  bool dominates(Instruction *a, Instruction *b) {
    auto &tree = trees[b->getFunction()];
    if (!tree)
      tree = std::make_unique<DominatorTree>(*b->getFunction());
    return tree->dominates(a, b);
  }

  void invalidate(Function *f) {
    writes.erase(f);
    trees.erase(f);
  }
};

static bool onlyFunctions(Value *, StringRef, SmallSetVector<Function *, 4> &,
                          SmallPtrSetImpl<Value *> &, FunctionObjects * = nullptr, bool = false);

// Disjoint allocations are harmless. Follow direct-call parameters too;
// an untraceable pointer, including one made from an integer, may alias.
static bool mayWriteObject(Value *p, Value *object, SmallPtrSetImpl<Value *> &safe,
                           SmallPtrSetImpl<Value *> &active) {
  p = p->stripPointerCasts();
  if (p == object)
    return true;
  if (isa<GlobalVariable>(p) || isa<AllocaInst>(p))
    return false;
  if (safe.contains(p))
    return false;
  if (!active.insert(p).second)
    return true;
  auto may = [&](Value *v) { return mayWriteObject(v, object, safe, active); };
  auto inspect = [&] {
    if (auto *gep = dyn_cast<GEPOperator>(p))
      return may(gep->getPointerOperand());
    if (auto *phi = dyn_cast<PHINode>(p))
      return any_of(phi->incoming_values(), may);
    if (auto *select = dyn_cast<SelectInst>(p))
      return may(select->getTrueValue()) || may(select->getFalseValue());
    auto *arg = dyn_cast<Argument>(p);
    if (!arg || arg->getParent()->hasAddressTaken() || arg->getParent()->use_empty())
      return true;
    return any_of(arg->getParent()->users(), [&](User *u) {
      auto *call = dyn_cast<CallBase>(u);
      return !call || call->getCalledOperand() != arg->getParent() ||
             call->arg_size() <= arg->getArgNo() || may(call->getArgOperand(arg->getArgNo()));
    });
  };
  bool alias = inspect();
  active.erase(p);
  if (!alias)
    safe.insert(p);
  return alias;
}

// SROA can select between two addresses of slots in the same allocation.
// A select/phi involving any other object is not a closed table address.
static Value *functionStorage(Value *p) {
  SmallVector<const Value *, 4> objects;
  getUnderlyingObjects(p, objects);
  if (objects.empty() || !all_of(objects, [&](const Value *v) { return v == objects.front(); }))
    return nullptr;
  return const_cast<Value *>(objects.front());
}

// Inspect the complete address-use graph, not just the stores found next to
// the load. No address may be saved, returned, converted to an integer, or
// handed to another function. Aliases outside this graph are checked
// conservatively by the module-wide writer scan below.
static bool functionObject(LoadInst &load, StringRef entry,
                           SmallSetVector<Function *, 4> &targets,
                           SmallPtrSetImpl<Value *> &seen, FunctionObjects &facts) {
  Value *object = functionStorage(load.getPointerOperand());
  auto *global = dyn_cast_or_null<GlobalVariable>(object);
  auto *local = dyn_cast_or_null<AllocaInst>(object);
  Type *type = global ? global->getValueType() : local ? local->getAllocatedType() : nullptr;
  if (!type || !functionSlots(type) || load.isVolatile() || load.isAtomic() ||
      !load.getModule()->getModuleInlineAsm().empty() ||
      (local && (!isa<ConstantInt>(local->getArraySize()) ||
                 !cast<ConstantInt>(local->getArraySize())->isOne())))
    return false;
  auto constant = [&](auto &&self, Constant *c) -> bool {
    if (isa<ConstantPointerNull>(c) || isa<ConstantAggregateZero>(c))
      return true;
    if (auto *a = dyn_cast<ConstantArray>(c))
      return all_of(a->operands(), [&](Value *v) { return self(self, cast<Constant>(v)); });
    return onlyFunctions(c, entry, targets, seen, &facts, true);
  };
  if (global && (!global->hasInitializer() || global->isExternallyInitialized() ||
                 !constant(constant, global->getInitializer())))
    return false;
  Type *slotType = type;
  while (auto *array = dyn_cast<ArrayType>(slotType))
    slotType = array->getElementType();
  if (slotType != load.getType())
    return false;
  bool initialized = global;
  SmallSetVector<uint64_t, 4> initializedSlots;
  SmallVector<Value *, 16> pending{object};
  SmallPtrSet<Value *, 32> visited;
  const DataLayout &dl = load.getModule()->getDataLayout();
  while (!pending.empty()) {
    Value *address = pending.pop_back_val();
    if (!visited.insert(address).second)
      continue;
    for (User *u : address->users()) {
      if (auto *gep = dyn_cast<GEPOperator>(u)) {
        unsigned bits = dl.getIndexTypeSizeInBits(address->getType());
        SmallMapVector<Value *, APInt, 4> offsets;
        APInt offset(bits, 0);
        uint64_t slot = dl.getPointerTypeSize(load.getType());
        if (gep->getPointerOperand() != address ||
            !gep->collectOffset(dl, bits, offsets, offset) || offset.urem(slot) != 0 ||
            !isPowerOf2_64(slot) || any_of(offsets, [&](const auto &term) {
              return term.second.countr_zero() +
                         computeKnownBits(term.first, dl).countMinTrailingZeros() < Log2_64(slot);
            }))
          return false;
        pending.push_back(cast<Value>(u));
      } else if (auto *bitcast = dyn_cast<BitCastOperator>(u)) {
        pending.push_back(bitcast);
      } else if (isa<PHINode>(u) || isa<SelectInst>(u)) {
        if (functionStorage(cast<Value>(u)) != object)
          return false;
        pending.push_back(cast<Value>(u));
      } else if (auto *read = dyn_cast<LoadInst>(u)) {
        if (read->getPointerOperand() != address || read->getType() != slotType ||
            read->isVolatile() || read->isAtomic())
          return false;
      } else if (auto *store = dyn_cast<StoreInst>(u)) {
        Value *value = store->getValueOperand();
        if (store->getPointerOperand() != address || value == address ||
            value->getType() != slotType || store->isVolatile() || store->isAtomic() ||
            !onlyFunctions(value, entry, targets, seen, &facts, true))
          return false;
        if (local && store->getFunction() == load.getFunction() && facts.dominates(store, &load)) {
          APInt offset(dl.getIndexTypeSizeInBits(address->getType()), 0);
          Value *base = address->stripAndAccumulateConstantOffsets(dl, offset, true);
          uint64_t bytes = offset.getLimitedValue();
          uint64_t size = dl.getTypeAllocSize(type).getFixedValue();
          uint64_t slot = dl.getTypeStoreSize(slotType).getFixedValue();
          if (base == object && !offset.isNegative() && bytes < size && bytes % slot == 0)
            initializedSlots.insert(bytes / slot);
        }
      } else if (auto *copy = dyn_cast<MemCpyInst>(u)) {
        // Only a whole, identically typed constant table, with no offset.
        auto *source = dyn_cast<GlobalVariable>(copy->getSource()->stripPointerCasts());
        auto *length = dyn_cast<ConstantInt>(copy->getLength());
        if (copy->getDest()->stripPointerCasts() != object || address != object ||
            !source || !source->isConstant() || !source->hasInitializer() ||
            source->isExternallyInitialized() || source->getValueType() != type ||
            !length || length->getValue() != dl.getTypeAllocSize(type).getFixedValue() ||
            copy->isVolatile() || !constant(constant, source->getInitializer()))
          return false;
        if (copy->getFunction() == load.getFunction() && facts.dominates(copy, &load))
          initialized = true;
      } else if (auto *intrinsic = dyn_cast<IntrinsicInst>(u)) {
        if (!intrinsic->isLifetimeStartOrEnd())
          return false;
      } else if (auto *call = dyn_cast<CallInst>(u)) {
        // This generated marker immediately follows the allocation. It
        // cannot invalidate the dominating full initialization checked below.
        if (!local || call->getCalledFunction() != load.getModule()->getFunction("__vereda_uninitialised") ||
            call->arg_size() != 1 || call->getArgOperand(0) != local ||
            call->getPrevNode() != local)
          return false;
      } else {
        return false;
      }
    }
  }
  // An address derived without using object (for example inttoptr, or a
  // loaded alias) is absent from its use graph. Check every writer as well.
  SmallPtrSet<Value *, 16> safe, active;
  for (Function &f : *load.getModule())
    for (Instruction *writer : facts.writers(f)) {
      Instruction &i = *writer;
      Value *dest = nullptr;
      if (auto *store = dyn_cast<StoreInst>(&i))
        dest = store->getPointerOperand();
      else if (auto *mem = dyn_cast<MemIntrinsic>(&i))
        dest = mem->getRawDest();
      else if (auto *rmw = dyn_cast<AtomicRMWInst>(&i))
        dest = rmw->getPointerOperand();
      else if (auto *cmp = dyn_cast<AtomicCmpXchgInst>(&i))
        dest = cmp->getPointerOperand();
      // Refuse unclassified memory writers (for example va_arg), rather
      // than assuming the instruction set contains only the cases above.
      if (i.mayWriteToMemory() && !dest && !isa<CallBase>(i))
        return false;
      if (dest && !visited.contains(dest) && mayWriteObject(dest, object, safe, active))
        return false;
      auto *call = dyn_cast<CallBase>(&i);
      Function *callee = call ? calledFunction(*call) : nullptr;
      if (call && call->isInlineAsm())
        return false; // assembly can hide a writer from the address-use graph
      if (call && terminationExcludes(*call))
        continue;
      if (!call || (callee && !callee->isDeclaration()) || call->onlyReadsMemory() ||
          call->onlyAccessesInaccessibleMemory())
        continue;
      StringRef name = callee ? callee->getName() : StringRef();
      if (name.starts_with("__VERIFIER_nondet_") ||
          name == "__VERIFIER_assume" || name == "__VERIFIER_assert" || endsProcess(name) ||
          reportsError(name, call->arg_size()))
        continue;
      // Calls through this same table execute the collected definitions,
      // whose stores are also inspected by this loop.
      auto *calledLoad = dyn_cast<LoadInst>(call->getCalledOperand()->stripPointerCasts());
      if (!callee && calledLoad && functionStorage(calledLoad->getPointerOperand()) == object &&
          all_of(targets, [](Function *f) { return !f->isDeclaration(); }))
        continue;
      for (Value *arg : call->args()) {
        if (!arg->getType()->isPointerTy() || visited.contains(arg))
          continue; // the address-use scan already checked visited arguments
        if (mayWriteObject(arg, object, safe, active))
          return false;
      }
      // External code can name a visible global without receiving its
      // address. Argument-only effects cannot do so.
      if (global && !global->hasLocalLinkage() && !call->onlyAccessesArgMemory())
        return false;
    }
  uint64_t size = dl.getTypeAllocSize(type).getFixedValue();
  uint64_t slot = dl.getTypeStoreSize(slotType).getFixedValue();
  return initialized || (size && initializedSlots.size() == size / slot);
}

// Whether p holds only functions, collected into targets: it is one, a phi
// or select of such values, or a parameter of a function other than the
// entry that only direct calls of its own type run, at least one, each
// passing such a value. As everywhere in Vereda, code outside the program
// is taken not to call a function whose address the program never takes. A
// null or otherwise unknown value gives false. The termination-only object
// query also follows loads, and allows null within their stored values.
static bool onlyFunctions(Value *p, StringRef entry, SmallSetVector<Function *, 4> &targets,
                          SmallPtrSetImpl<Value *> &seen, FunctionObjects *objects, bool allowNull) {
  p = p->stripPointerCasts();
  if (!seen.insert(p).second)
    return true;
  if (auto *f = dyn_cast<Function>(p))
    return targets.insert(f), true;
  if (allowNull && isa<ConstantPointerNull>(p))
    return true;
  if (objects)
    if (auto *load = dyn_cast<LoadInst>(p))
      return functionObject(*load, entry, targets, seen, *objects);
  auto all = [&](auto &&values) {
    return all_of(values, [&](Value *v) { return onlyFunctions(v, entry, targets, seen, objects, allowNull); });
  };
  if (auto *phi = dyn_cast<PHINode>(p))
    return all(phi->incoming_values());
  if (auto *select = dyn_cast<SelectInst>(p))
    return all(ArrayRef<Value *>{select->getTrueValue(), select->getFalseValue()});
  auto *a = dyn_cast<Argument>(p);
  if (!a || a->getParent()->getName() == entry || a->getParent()->use_empty() ||
      a->getParent()->hasAddressTaken())
    return false;
  // Its address is not taken, so each use is a call's callee.
  return all_of(a->getParent()->users(), [&](User *u) {
    auto *c = dyn_cast<CallBase>(u);
    return c && c->getCalledOperand() == a->getParent() &&
           c->getFunctionType() == a->getParent()->getFunctionType() &&
           onlyFunctions(c->getArgOperand(a->getArgNo()), entry, targets, seen, objects, allowNull);
  });
}

// SIG_DFL or SIG_IGN, the null pointer or a small integer made a pointer.
static bool isDisposition(const Constant *c) {
  auto *cast = dyn_cast<ConstantExpr>(c);
  return c->isNullValue() || (cast && cast->getOpcode() == Instruction::IntToPtr);
}

// Indirect calls become direct ones, as CBMC's remove_function_pointers
// pass: p(args) becomes a chain of p == @f tests, one per address-taken
// function the call may run (see compatible), each calling f directly, and a
// phi for the result. A p that is none of them is a function this program
// does not define, as ESBMC's open world has it: the call goes to a function
// without a body, so its result is unconstrained. A p that holds only
// functions the call may run (onlyFunctions) is tested against those alone,
// and is the last of them when it is none of the others. The walker folds the
// tests: a pointer known to be one of a few functions walks only those.
// A direct call to a defined function of another type is converted the same
// way.
static void lowerCalls(Module &m, bool checkTargets, StringRef entry, bool termination = false) {
  const DataLayout &dl = m.getDataLayout();
  DenseMap<FunctionType *, Function *> unknown; // one per type
  SmallVector<CallInst *, 8> calls;
  for (Function &f : m)
    for (Instruction &inst : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&inst))
        if (!c->isInlineAsm() && (!c->getCalledFunction() || c->getMetadata("vereda.indirect")))
          calls.push_back(c);
  if (calls.empty())
    return;
  SmallVector<Function *, 16> addressTaken;
  bool collectedAddressTaken = false;
  // The handlers the models' runs of them call are what atexit, on_exit or
  // at_quick_exit was given. When every use of that function is a call that
  // names a function, those functions are the handler call's only targets
  // (#479); one the program never calls registered none.
  auto registered = [&](CallInst &c, SmallSetVector<Function *, 4> &handlers) {
    StringRef run = c.getFunction()->getName();
    SmallVector<StringRef, 2> by;
    unsigned n = 0;
    if (run == "__vereda_atexit_run")
      by = {c.arg_empty() ? "atexit" : "on_exit"};
    else if (run == "__vereda_quick_exit_run")
      by = {"at_quick_exit"};
    else if (run == "__vereda_signal_call" && !m.getFunction("__vereda_sigaction"))
      by = {"__vereda_signal", "__vereda_sysv_signal"}, n = 1;
    else
      return false;
    return all_of(by, [&](StringRef name) {
      Function *add = m.getFunction(name);
      return !add || all_of(add->users(), [&](User *u) {
        auto *site = dyn_cast<CallInst>(u);
        if (!site || site->getCalledOperand() != add || site->arg_size() <= n)
          return false;
        auto *given = dyn_cast<Constant>(site->getArgOperand(n)->stripPointerCasts());
        if (n && given && isDisposition(given)) // never called
          return true;
        auto *f = dyn_cast_or_null<Function>(given);
        return f && (handlers.insert(f), compatible(c, *f, dl));
      });
    });
  };
  // Back to front, so that each split moves only the instructions up to the
  // call lowered before it, and every tail is named after the block the
  // program has, not after the tail before it: front to back, K calls in one
  // block moved K^2 instructions and made K^2 bytes of names.
  FunctionObjects facts;
  for (CallInst *c : reverse(calls)) {
    IRBuilder<> b(c);
    // The contracts checkNonnullArguments marked on target f and did not
    // check at c. The mark goes first, so that the calls cloned from c lack it.
    bool indirect = c->getMetadata("vereda.indirect");
    c->setMetadata("vereda.indirect", nullptr);
    auto checkContracts = [&](Function &f) {
      if (!indirect)
        return;
      for (unsigned n = 0; n < c->arg_size(); ++n)
        if (c->getArgOperand(n)->getType()->isPointerTy() &&
            f.getAttributes().hasParamAttr(n, "vereda.nonnull") &&
            !c->getAttributes().hasParamAttr(n, "vereda.nonnull"))
          checkNonnull(b, c->getArgOperand(n));
    };
    if (auto *f = calledFunction(*c)) {
      facts.invalidate(c->getFunction());
      checkContracts(*f); // the call mem2reg made direct
      if (f->isDeclaration() || c->getCalledFunction() || !compatible(*c, *f, dl))
        continue; // bodyless ones go by name; the walker rejects the others
      Value *r = callAs(b, *c, *f, dl).second;
      if (!c->use_empty())
        c->replaceAllUsesWith(r ? r : PoisonValue::get(c->getType()));
      c->eraseFromParent();
      continue;
    }
    if (!collectedAddressTaken) {
      for (Function &f : m)
        if (f.hasAddressTaken(nullptr, false, true, false, false, /*IgnoreCastedDirectCall=*/true))
          addressTaken.push_back(&f);
      collectedAddressTaken = true;
    }
    // Certify targets for the termination prover without changing dispatch
    // order, equality guards, memory effects, or the walker's fallback.
    SmallSetVector<Function *, 4> closed;
    SmallPtrSet<Value *, 8> closedSeen;
    MDNode *certificate = nullptr;
    if (termination && onlyFunctions(c->getCalledOperand(), entry, closed, closedSeen, &facts) &&
        !closed.empty() && all_of(closed, [&](Function *f) { return compatible(*c, *f, dl); })) {
      SmallVector<Metadata *, 4> values;
      for (Function *f : closed)
        values.push_back(ValueAsMetadata::get(f));
      certificate = MDNode::get(m.getContext(), values);
    }
    facts.invalidate(c->getFunction());
    BasicBlock *head = c->getParent();
    BasicBlock *tail = head->splitBasicBlock(c, head->getName() + ".called");
    head->getTerminator()->eraseFromParent();
    b.SetInsertPoint(head);
    PHINode *result = nullptr;
    if (!c->getType()->isVoidTy())
      result = PHINode::Create(c->getType(), 0, "", tail->begin());
    auto branch = [&](Function &f, BasicBlock *from) {
      b.SetInsertPoint(from);
      checkContracts(f);
      auto [direct, r] = callAs(b, *c, f, dl);
      if (certificate)
        direct->setMetadata("vereda.closed.targets", certificate);
      if (direct->doesNotReturn()) {
        b.CreateUnreachable();
        return;
      }
      b.CreateBr(tail);
      if (result)
        result->addIncoming(r ? r : PoisonValue::get(c->getType()), b.GetInsertBlock());
    };
    LLVMContext &ctx = m.getContext();
    SmallSetVector<Function *, 4> handlers;
    bool onlyHandlers = registered(*c, handlers);
    SmallSetVector<Function *, 4> only;
    SmallPtrSet<Value *, 8> seen;
    bool onlyThese = !onlyHandlers && onlyFunctions(c->getCalledOperand(), entry, only, seen) &&
                     !only.empty() &&
                     all_of(only, [&](Function *f) { return compatible(*c, *f, dl); });
    Function *last = onlyThese ? only.pop_back_val() : nullptr;
    // A cast can explain a different signature in an explicit target set.
    // When guessing from all address-taken functions there is no such
    // evidence. Require the prototype at the call site (C17 6.5.2.2p9),
    // or e.g. a void (_Bool) reset can run a void (struct work *) handler.
    // Clang represents calls without a prototype as (...), with the
    // arguments' types before the dots. Opaque pointers make a
    // void (struct A *) one LLVM type with a void (struct B *), so the C
    // types clang names (callee_type at the call, callgraph on the function)
    // must not be incompatible either: a pointer that is a function of such
    // a type ends the path, as the call's behaviour is undefined (C17
    // 6.5.2.2p9). IR without the names keeps every function of the LLVM type.
    FunctionType *type = c->getFunctionType();
    std::optional<CType> callType;
    if (MDNode *ids = c->getMetadata(LLVMContext::MD_callee_type);
        ids && ids->getNumOperands() == 1)
      callType = cType(ids->getOperand(0));
    auto otherCType = [&](Function &f) {
      auto own = callType ? cType(f.getMetadata(LLVMContext::MD_callgraph)) : std::nullopt;
      return own && !mayBeCompatible(*callType, *own);
    };
    bool unprototyped = type->isVarArg() &&
                        (!type->getNumParams() || (callType && callType->text == "u"));
    bool requirePrototype = !onlyHandlers && !onlyThese && !unprototyped;
    for (Function *f : onlyHandlers ? handlers.getArrayRef()
                       : onlyThese  ? only.getArrayRef()
                                    : ArrayRef<Function *>(addressTaken)) {
      if (requirePrototype ? type != f->getFunctionType() : !compatible(*c, *f, dl))
        continue;
      BasicBlock *call = BasicBlock::Create(ctx, "call." + f->getName(), head->getParent(), tail);
      BasicBlock *next = BasicBlock::Create(ctx, "", head->getParent(), tail);
      b.CreateCondBr(b.CreateICmpEQ(c->getCalledOperand(), f), call, next);
      if (requirePrototype && otherCType(*f)) {
        b.SetInsertPoint(call);
        b.CreateCall(m.getOrInsertFunction("__VERIFIER_assume", b.getVoidTy(), b.getInt32Ty()),
                     {b.getInt32(0)});
        b.CreateBr(tail);
        if (result)
          result->addIncoming(PoisonValue::get(c->getType()), call);
      } else {
        branch(*f, call);
      }
      b.SetInsertPoint(next);
    }
    if (onlyHandlers) {
      b.CreateUnreachable();
    } else if (last) {
      branch(*last, b.GetInsertBlock());
    } else {
      Function *&none = unknown[c->getFunctionType()];
      if (!none)
        none = Function::Create(c->getFunctionType(), GlobalValue::ExternalLinkage,
                                "__vereda_unknown_target", m);
      // Only a pointer that is no compatible function of the program gets
      // here, so its check costs nothing on the calls the chain resolves. A
      // pointer loaded only to be called is not checked, as on main: reading
      // it for the check alone would read fields through unknown objects
      // (#824, 26_exStbKey), and nothing then says it is not null.
      Value *target = c->getCalledOperand();
      if (checkTargets && !(isa<LoadInst>(target) && target->hasOneUse())) {
        FunctionCallee check = m.getOrInsertFunction("__vereda_check_call", b.getVoidTy(),
                                                     c->getCalledOperand()->getType());
        auto *checkFunction = cast<Function>(check.getCallee());
        checkFunction->setDoesNotThrow();
        checkFunction->setOnlyAccessesInaccessibleMemory();
        checkFunction->addParamAttr(
            0, Attribute::getWithCaptureInfo(m.getContext(), CaptureInfo::none()));
        b.CreateCall(check, {target});
      }
      branch(*none, b.GetInsertBlock());
    }
    if (result)
      c->replaceAllUsesWith(result);
    c->eraseFromParent();
  }
}

// Calls to the libm functions LLVM has an intrinsic for become that
// intrinsic when the program gives no body, so the encoder computes them.
// errno is not set; clang keeps sqrt and fma as calls only for it.
// fmod has no intrinsic; it is lowered to the frem instruction instead.
static const std::pair<const char *, Intrinsic::ID> libmIntrinsics[] = {
      {"sqrt", Intrinsic::sqrt},   {"fabs", Intrinsic::fabs},
      {"floor", Intrinsic::floor}, {"ceil", Intrinsic::ceil},
      {"trunc", Intrinsic::trunc}, {"round", Intrinsic::round},
      {"rint", Intrinsic::rint},   {"nearbyint", Intrinsic::nearbyint},
      {"fmin", Intrinsic::minnum}, {"fmax", Intrinsic::maxnum},
      {"fma", Intrinsic::fma},     {"copysign", Intrinsic::copysign},
      {"roundeven", Intrinsic::roundeven}};
static void libmToIntrinsics(Module &m) {
  for (auto [base, id] : libmIntrinsics)
    for (const char *suffix : {"", "f", "l"}) {
      Function *f = m.getFunction(std::string(base) + suffix);
      if (!f || !f->isDeclaration() || f->isVarArg() || !f->getReturnType()->isFloatingPointTy() ||
          any_of(f->getFunctionType()->params(),
                 [&](Type *p) { return p != f->getReturnType(); }))
        continue;
      Function *intrinsic =
          Intrinsic::getOrInsertDeclaration(&m, id, {f->getReturnType()});
      if (intrinsic->arg_size() != f->arg_size())
        continue;
      for (User *u : make_early_inc_range(f->users()))
        if (auto *c = dyn_cast<CallInst>(u);
            c && c->getCalledOperand() == f && c->getFunctionType() == f->getFunctionType()) {
          c->setCalledFunction(intrinsic);
          // C's fmin and fmax may give either of two zeros (C17 F.10.9.2).
          if (id == Intrinsic::minnum || id == Intrinsic::maxnum)
            c->setHasNoSignedZeros(true);
        }
    }
  // fmod has no intrinsic; it is the frem instruction.
  for (const char *name : {"fmod", "fmodf", "fmodl"}) {
    Function *f = m.getFunction(name);
    if (!f || !f->isDeclaration() || f->isVarArg() || f->arg_size() != 2 ||
        !f->getReturnType()->isFloatingPointTy() ||
        any_of(f->getFunctionType()->params(),
               [&](Type *p) { return p != f->getReturnType(); }))
      continue;
    for (User *u : make_early_inc_range(f->users()))
      if (auto *c = dyn_cast<CallInst>(u);
          c && c->getCalledOperand() == f &&
          c->getFunctionType() == f->getFunctionType()) {
        Instruction *r =
            BinaryOperator::Create(Instruction::FRem, c->getArgOperand(0), c->getArgOperand(1),
                                   c->getName(), c->getIterator());
        r->setDebugLoc(c->getDebugLoc());
        c->replaceAllUsesWith(r);
        c->eraseFromParent();
      }
  }
}

// A program that sets the rounding mode (calls fesetround) has each of its
// scalar floating-point operations that rounds round in the current mode,
// as hardware does, also where clang emitted a plain one (under #pragma
// STDC FENV_ACCESS OFF, or a libm call libmToIntrinsics lowered): it
// becomes the constrained intrinsic with dynamic rounding, which the
// encoder rounds by __vereda_rounding (models/fenv.c). Before InstCombine,
// which folds plain operations to nearest. The models, linked later, keep
// rounding to nearest, as most of glibc's libm does.
static void roundInCurrentMode(Module &m) {
  Function *set = m.getFunction("fesetround");
  if (!set || set->use_empty())
    return;
  static const std::pair<Intrinsic::ID, Intrinsic::ID> calls[] = {
      {Intrinsic::sqrt, Intrinsic::experimental_constrained_sqrt},
      {Intrinsic::fma, Intrinsic::experimental_constrained_fma},
      {Intrinsic::fmuladd, Intrinsic::experimental_constrained_fmuladd},
      {Intrinsic::rint, Intrinsic::experimental_constrained_rint},
      {Intrinsic::nearbyint, Intrinsic::experimental_constrained_nearbyint}};
  for (Function &f : m) {
    // Linked models deliberately retain their nearest-rounding semantics.
    if (f.getMetadata("vereda.linked.model"))
      continue;
    for (Instruction &i : make_early_inc_range(instructions(f))) {
      Type *ty = i.getType();
      if (!ty->isFloatingPointTy())
        continue;
      IRBuilder<> b(&i);
      b.setIsFPConstrained(true);
      b.setDefaultConstrainedRounding(RoundingMode::Dynamic);
      b.setDefaultConstrainedExcept(fp::ebIgnore);
      Value *r = nullptr;
      switch (i.getOpcode()) {
      case Instruction::FAdd: r = b.CreateFAdd(i.getOperand(0), i.getOperand(1)); break;
      case Instruction::FSub: r = b.CreateFSub(i.getOperand(0), i.getOperand(1)); break;
      case Instruction::FMul: r = b.CreateFMul(i.getOperand(0), i.getOperand(1)); break;
      case Instruction::FDiv: r = b.CreateFDiv(i.getOperand(0), i.getOperand(1)); break;
      case Instruction::FPTrunc: r = b.CreateFPTrunc(i.getOperand(0), ty); break;
      case Instruction::SIToFP: r = b.CreateSIToFP(i.getOperand(0), ty); break;
      case Instruction::UIToFP: r = b.CreateUIToFP(i.getOperand(0), ty); break;
      case Instruction::Call: {
        Intrinsic::ID id = cast<CallInst>(i).getIntrinsicID();
        const auto *it = find_if(calls, [&](const auto &p) { return p.first == id; });
        if (it != std::end(calls)) {
          SmallVector<Value *, 3> args(cast<CallInst>(i).args());
          r = b.CreateConstrainedFPCall(Intrinsic::getOrInsertDeclaration(&m, it->second, {ty}),
                                        args);
        }
        break;
      }
      default: break;
      }
      if (!r)
        continue;
      r->takeName(&i);
      cast<Instruction>(r)->setDebugLoc(i.getDebugLoc());
      i.replaceAllUsesWith(r);
      i.eraseFromParent();
    }
  }
}

// The functions the models (models-<bits>.bc in dir) define, read lazily:
// their names, not their bodies.
static StringSet<> modelled(StringRef dir, const DataLayout &dl, bool variables = false) {
  StringSet<> names;
  SmallString<128> path(dir);
  sys::path::append(path, "models-" + std::to_string(dl.getPointerSizeInBits()) + ".bc");
  if (dir.empty() || !sys::fs::exists(path))
    return names;
  LLVMContext ctx;
  SMDiagnostic diag;
  if (std::unique_ptr<Module> models = getLazyIRFileModule(path, diag, ctx)) {
    for (const Function &f : *models)
      if (!f.isDeclaration() && !is_contained<StringRef>({"memcpy", "memmove", "memset"}, f.getName()))
        names.insert(f.getName());
    if (variables)
      for (const GlobalVariable &g : models->globals())
        if (!g.isDeclaration())
          names.insert(g.getName());
  }
  return names;
}

// Libm intrinsics the encoder has no case for, which InstCombine makes from
// calls it proves leave errno alone, become calls to the libm function of
// the same type again, so that linkModels links its model: llvm.log.f32 is
// logf, .f64 log and .f80 logl. Only where a model or the program defines
// that function: a call with no body returns any value, which would turn a
// task's UNKNOWN on the intrinsic into a wrong FALSE (esbmc/log10_model).
// Other types, and frexp's struct, stay.
static void intrinsicsToLibm(Module &m, const StringSet<> &models) {
  static const std::pair<Intrinsic::ID, const char *> names[] = {
      {Intrinsic::exp, "exp"},     {Intrinsic::exp2, "exp2"}, {Intrinsic::exp10, "exp10"},
      {Intrinsic::log, "log"},     {Intrinsic::log2, "log2"}, {Intrinsic::log10, "log10"},
      {Intrinsic::sin, "sin"},     {Intrinsic::cos, "cos"},   {Intrinsic::tan, "tan"},
      {Intrinsic::asin, "asin"},   {Intrinsic::acos, "acos"}, {Intrinsic::atan, "atan"},
      {Intrinsic::atan2, "atan2"}, {Intrinsic::sinh, "sinh"}, {Intrinsic::cosh, "cosh"},
      {Intrinsic::tanh, "tanh"},   {Intrinsic::pow, "pow"},   {Intrinsic::ldexp, "ldexp"}};
  for (Function &f : m) {
    const auto *it = find_if(names, [&](const auto &n) { return n.first == f.getIntrinsicID(); });
    if (it == std::end(names))
      continue;
    Type *ty = f.getReturnType();
    const char *suffix = ty->isFloatTy()    ? "f"
                         : ty->isDoubleTy() ? ""
                         : ty->isX86_FP80Ty() ? "l"
                                              : nullptr;
    if (!suffix || (it->first == Intrinsic::ldexp && !f.getArg(1)->getType()->isIntegerTy(32)))
      continue;
    std::string name = std::string(it->second) + suffix;
    Function *g = m.getFunction(name);
    if ((g && g->getFunctionType() != f.getFunctionType()) ||
        (!models.contains(name) && (!g || g->isDeclaration())))
      continue;
    if (!g)
      g = Function::Create(f.getFunctionType(), GlobalValue::ExternalLinkage, name, m);
    for (User *u : make_early_inc_range(f.users()))
      if (auto *c = dyn_cast<CallInst>(u); c && c->getCalledOperand() == &f)
        c->setCalledFunction(g);
  }
}

// The section name, with optional quotes and flags removed.
static StringRef asmSectionName(ArrayRef<StringRef> w) {
  return w.size() > 1 ? w[1].ltrim('"').take_until([](char ch) {
    return ch == ',' || ch == '"' || ch == '#' || ch == '/';
  }) : "";
}

// Whether a section directive leaves the code at the asm site (#1444).
static bool leavesCode(ArrayRef<StringRef> w, const Function &f) {
  StringRef name = asmSectionName(w);
  return !name.empty() && name != ".text" && !name.starts_with(".text.") && name != f.getSection();
}

// The instructions an inline asm runs where it stands, joined by " ; ":
// without labels, lock prefixes (one thread), or what it puts in other
// sections, as the kernel does for its bug table, exception table and lock
// lists. Blanks go but the one after the mnemonic, ${0:q} is $0, and the
// mnemonics the idioms below use lose their size suffix (incl is inc); bits
// is the first instruction's operand size as its suffix or a register
// modifier (${0:k}) gives it, else 0. modifiers, when given, gets each
// operand modifier (operand, letter) the normalization drops.
static std::string inlineInstructions(
    StringRef s, unsigned &bits, const Function &f,
    SmallVectorImpl<std::pair<std::string, std::string>> *modifiers = nullptr,
    bool *locked = nullptr) {
  static const Regex modifier("\\$\\{([0-9]+):([a-zA-Z]+)\\}");
  std::string out;
  bool away = false;
  bits = 0;
  SmallVector<StringRef, 8> stmts;
  SplitString(s, stmts, "\n\r;");
  for (StringRef stmt : stmts) {
    SmallVector<StringRef, 4> words;
    SplitString(stmt, words, " \t");
    ArrayRef<StringRef> w(words);
    while (!w.empty() && (w[0].ends_with(":") || w[0] == "lock")) {
      if (locked && !away && w[0] == "lock") *locked = true;
      w = w.drop_front();
    }
    if (w.empty())
      continue;
    if (w[0] == ".section" || w[0] == ".pushsection") {
      away = leavesCode(w, f);
    } else if (w[0] == ".previous" || w[0] == ".popsection" || w[0] == ".text") {
      away = false;
    } else if (!away) {
      StringRef mn = w[0];
      size_t size = StringRef("bwlq").find(mn.back());
      if (size != StringRef::npos &&
          is_contained({"inc", "dec", "add", "sub", "xadd", "xchg", "cmpxchg", "bts", "btr",
                        "btc", "bt", "sbb", "mov", "bswap"},
                       mn.drop_back())) {
        mn = mn.drop_back();
        if (out.empty())
          bits = 8 << size;
      }
      std::string ops = join(w.drop_front(), "");
      SmallVector<StringRef, 3> mod;
      if (out.empty() && !bits && modifier.match(ops, &mod) && mod[2].size() == 1 &&
          StringRef("bwkq").contains(mod[2][0])) // a register of that size, as a suffix says
        bits = 8 << StringRef("bwkq").find(mod[2][0]);
      while (modifier.match(ops, &mod)) {
        if (modifiers)
          modifiers->emplace_back(mod[1].str(), mod[2].str());
        ops = modifier.sub("$\\1", ops);
      }
      out += (out.empty() ? "" : " ; ") + mn.str() + (ops.empty() ? "" : " " + ops);
    }
  }
  return out;
}

// Whether the program starts threads, whose SC walk refuses most asm.
static bool startsThreads(const Module &m) {
  const Function *create = m.getFunction("pthread_create");
  return create && !create->use_empty();
}

// LOCK applies to the next instruction in the text section, including when
// labels or metadata sections separate the prefix from that instruction.
// Check the memory operand itself; a memory clobber cannot legalize LOCK.
static bool invalidLock(CallInst *c, InlineAsm *ia) {
  SmallVector<Type *, 8> memory;
  unsigned arg = 0;
  for (const auto &constraint : ia->ParseConstraints()) {
    if (constraint.Type == InlineAsm::isClobber)
      continue;
    bool indirect = constraint.isIndirect;
    memory.push_back(indirect ? c->getParamElementType(arg) : nullptr);
    if (indirect || constraint.Type == InlineAsm::isInput)
      ++arg;
  }
  bool away = false, pending = false;
  SmallVector<StringRef, 8> statements;
  SplitString(ia->getAsmString(), statements, "\n\r;");
  for (StringRef statement : statements) {
    SmallVector<StringRef, 8> words;
    SplitString(statement, words, " \t");
    ArrayRef<StringRef> w(words);
    while (!w.empty() && w.front().ends_with(":"))
      w = w.drop_front();
    if (w.empty())
      continue;
    if (w.front() == ".section" || w.front() == ".pushsection") {
      away = leavesCode(w, *c->getFunction());
      continue;
    }
    if (w.front() == ".previous" || w.front() == ".popsection" || w.front() == ".text") {
      away = false;
      continue;
    }
    if (away)
      continue;
    while (!w.empty() && (w.front() == "lock" || w.front().ends_with(":"))) {
      if (w.front() == "lock") {
        if (pending)
          return true;
        pending = true;
      }
      w = w.drop_front();
    }
    if (w.empty() || !pending)
      continue;
    pending = false;
    unsigned bits;
    std::string normalized = inlineInstructions(join(w, " "), bits, *c->getFunction());
    StringRef code(normalized);
    auto [mn, operands] = code.split(' ');
    SmallVector<StringRef, 3> refs;
    operands.split(refs, ',');
    auto mem = [&](StringRef ref) -> Type * {
      ref.consume_front("%gs:");
      unsigned index;
      if (!ref.consume_front("$") || ref.getAsInteger(10, index) || index >= memory.size())
        return nullptr;
      Type *ty = memory[index];
      unsigned width = 0;
      if (ty && ty->isIntegerTy())
        width = ty->getIntegerBitWidth();
      else if (auto *ptr = dyn_cast_or_null<PointerType>(ty);
               ptr && is_contained({"xchg", "cmpxchg"}, mn)) {
        const DataLayout &dl = c->getModule()->getDataLayout();
        if (!dl.isNonIntegralPointerType(ptr))
          width = dl.getPointerSizeInBits(ptr->getAddressSpace());
        if (width != 32 && width != 64)
          return nullptr;
      }
      if (!is_contained({8u, 16u, 32u, 64u}, width))
        return nullptr;
      if (mn.starts_with("bt"))
        return (!bits || bits == 32 || bits == 64) && width >= 32 ? ty : nullptr;
      return !bits || bits == width ? ty : nullptr;
    };
    bool legal = false;
    if (is_contained({"inc", "dec"}, mn))
      legal = refs.size() == 1 && mem(refs[0]);
    else if (is_contained({"add", "sub", "xadd", "cmpxchg", "bts", "btr", "btc"}, mn))
      legal = refs.size() == 2 && !mem(refs[0]) && mem(refs[1]);
    else if (mn == "xchg")
      legal = refs.size() == 2 && bool(mem(refs[0])) != bool(mem(refs[1]));
    if (!legal)
      return true;
  }
  return pending;
}

// Kernel atomics and bit operations (asm/atomic.h, bitops.h, cmpxchg.h) as
// written there, with each operand's constraint as "=v" (a register output),
// "v" (a register or constant input), "=*m" and "*m" (memory), or a digit
// (an input tied to that output). BT only reads; the others change the memory
// at its first argument, which in one thread is an atomicrmw (a mov only
// writes it, as this_cpu_write does); then some set
// a flag: whether the result is zero (sete, into memory at argument 1), or
// the old bit (setc, the same; sbb, as the result 0 or -1). value is the
// argument added, subtracted, swapped in or giving the bit, or -1 for 1.
struct KernelAtomic {
  const char *code, *ops;
  int value;
  char flag; // 0, 'z' (sete), 'c' (setc), 's' (sbb), or 'o': the old value is the result
};
static const KernelAtomic kernelAtomics[] = {
    {"inc $0", "=*m,*m", -1, 0},
    {"dec $0", "=*m,*m", -1, 0},
    {"add $1,$0", "=*m,v,*m", 1, 0},
    {"sub $1,$0", "=*m,v,*m", 1, 0},
    {"inc $0 ; sete $1", "=*m,=*m,*m", -1, 'z'},
    {"dec $0 ; sete $1", "=*m,=*m,*m", -1, 'z'},
    {"add $2,$0 ; sete $1", "=*m,=*m,v,*m", 2, 'z'},
    {"sub $2,$0 ; sete $1", "=*m,=*m,v,*m", 2, 'z'},
    {"bt $2,$1 ; sbb $0,$0", "=v,*m,v", 1, 's'},
    {"bts $1,$0", "=*m,v,*m", 1, 0},
    {"btr $1,$0", "=*m,v,*m", 1, 0},
    {"btc $1,$0", "=*m,v,*m", 1, 0},
    {"bts $2,$1 ; sbb $0,$0", "=v,=*m,v,*m", 1, 's'},
    {"btr $2,$1 ; sbb $0,$0", "=v,=*m,v,*m", 1, 's'},
    {"btc $2,$1 ; sbb $0,$0", "=v,=*m,v,*m", 1, 's'},
    {"bts $2,$0 ; setc $1", "=*m,=*m,v,*m", 2, 'c'},
    {"btr $2,$0 ; setc $1", "=*m,=*m,v,*m", 2, 'c'},
    {"btc $2,$0 ; setc $1", "=*m,=*m,v,*m", 2, 'c'},
    {"xchg $0,$1", "=v,=*m,0,*m", 1, 'o'},
    {"xadd $0,$1", "=v,=*m,0,*m", 1, 'o'},
    {"mov $1,$0", "=*m,v,*m", 1, 0},
};

// Whether the program expects no return to next: it is unreachable, or a
// branch to an empty endless loop, as CIL writes BUG()'s unreachable().
static bool noReturn(Instruction *next) {
  if (isa<UnreachableInst>(next))
    return true;
  auto *br = dyn_cast<UncondBrInst>(next);
  if (!br)
    return false;
  auto *loop = dyn_cast<UncondBrInst>(&br->getSuccessor()->front());
  return loop && loop->getSuccessor() == loop->getParent();
}

// The IR for an asm in kernelAtomics (code and shape as there, ops its
// constraints, bits as inlineInstructions gives), before c; null, with
// nothing emitted, when the types do not fit. A per-cpu one (this_cpu_inc,
// this_cpu_add, this_cpu_write), its operand %gs: relative, changes this
// CPU's copy of the variable, which with one CPU is the variable itself;
// a per-cpu read still gives any value.
static Value *lowerKernelAtomic(CallInst *c, std::string code, StringRef shape, StringRef ops,
                                unsigned bits, bool byteRegister) {
  bool perCpu = code == "mov $1,%gs:$0";
  for (size_t i; (i = code.find("%gs:")) != std::string::npos;)
    code.erase(i, 4);
  const KernelAtomic *k = find_if(
      kernelAtomics, [&](const KernelAtomic &k) { return code == k.code && shape == k.ops; });
  if (k == std::end(kernelAtomics))
    return nullptr;
  StringRef mn = StringRef(code).take_until([](char ch) { return ch == ' '; });
  bool bit = mn.starts_with("bt");
  Type *ty = c->getType(), *t = c->getParamElementType(0);
  Type *flagTy = k->flag == 'z' || k->flag == 'c' ? c->getParamElementType(1) : nullptr;
  Value *v = k->value < 0 ? nullptr : c->getArgOperand(k->value);
  const Triple &triple = c->getModule()->getTargetTriple();
  unsigned registerBits = triple.isX86() ? (triple.isArch64Bit() ? 64 : 32) : 0;
  // A 32-bit r constraint may select SI/DI, whose byte names need 64-bit
  // mode. The q class restricts that mode to its four byte-capable GPRs.
  bool registerByte = byteRegister && v &&
                     (v->getType()->isIntegerTy(16) || v->getType()->isIntegerTy(32) ||
                      v->getType()->isIntegerTy(64)) &&
                     v->getType()->getIntegerBitWidth() <= registerBits &&
                     (ops == "=*m,q,*m" || (registerBits == 64 && ops == "=*m,r,*m"));
  // CIL promotes the bool constants to i32. With "qi" a fitting constant
  // is an immediate byte; a wide register without a byte modifier is not.
  auto *immediate = dyn_cast_or_null<ConstantInt>(v);
  StringRef original = cast<InlineAsm>(c->getCalledOperand())->getAsmString().ltrim();
  bool byteOpcode = original.starts_with("movb ") || original.starts_with("movb\t");
  bool immediateByte = byteOpcode && ops == "=*m,qi,*m" && immediate &&
                       immediate->getBitWidth() == 32 &&
                       (immediate->getValue().isIntN(8) ||
                        immediate->getValue().isSignedIntN(8));
  bool truncate = perCpu && mn == "mov" && bits == 8 && t && t->isIntegerTy(8) &&
                  (immediateByte || registerByte);
  if (!t || (flagTy && !flagTy->isIntegerTy(8)) || (k->flag == 's' && !ty->isIntegerTy()) ||
      (k->flag == 'o' && ty != t) ||
      // A constant offset is a register unless it fits "I" (0 to 31), and an
      // immediate one counts modulo the operand size, so only 32 or 64 bits.
      (bit ? !v->getType()->isIntegerTy() || !(ops.contains(",Ir,") || (mn == "bt" &&
               (ops == "=r,*m,r" || ops == "=r,*m,i" || ops == "=r,*m,Ir"))) || (bits && bits < 32)
           : !(t->isIntegerTy() || (mn == "xchg" && t->isPointerTy())) ||
                 (v && v->getType() != t && !truncate) ||
                 (bits && bits != c->getDataLayout().getTypeSizeInBits(t))))
    return nullptr;
  // An immediate BT offset is masked by the CPU; match the existing Ir
  // idioms only where that immediate denotes the same bit in the first word.
  if (mn == "bt" && ops.starts_with("=r,*m,i") &&
      (!immediate || !immediate->getValue().ult(32)))
    return nullptr;
  bool threaded = startsThreads(*c->getModule());
  unsigned bitWidth = bits ? bits : immediate && immediate->getValue().ult(32)
                                       ? 32 : v ? v->getType()->getScalarSizeInBits() : 0;
  if (threaded && bit && (!triple.isX86() || perCpu ||
                          (bitWidth != 32 && bitWidth != 64)))
    return nullptr;
  IRBuilder<> b(c);
  if (truncate)
    v = b.CreateTrunc(v, t);
  auto order = AtomicOrdering::SequentiallyConsistent;
  Value *flag = nullptr;
  if (bit) { // the bit at offset v, signed, from the operand's start
    Value *nr = b.CreateSExtOrTrunc(v, c->getDataLayout().getIntPtrType(c->getContext()));
    unsigned width = threaded ? bitWidth : 8;
    Type *wordTy = b.getIntNTy(width);
    unsigned shift = width == 64 ? 6 : width == 32 ? 5 : 3;
    Value *word = b.CreateGEP(wordTy, c->getArgOperand(0), b.CreateAShr(nr, shift));
    Value *mask = b.CreateShl(ConstantInt::get(wordTy, 1),
                            b.CreateZExtOrTrunc(b.CreateAnd(nr, width - 1), wordTy));
    auto op = mn == "bts"   ? AtomicRMWInst::Or
              : mn == "btc" ? AtomicRMWInst::Xor
                            : AtomicRMWInst::And;
    Value *operand = mn == "btr" ? b.CreateNot(mask) : mask;
    Value *old;
    // LOCK serializes the entire operand word. Without LOCK the load and
    // store are separate observations and can participate in a data race.
    bool locked = false;
    unsigned ignored;
    inlineInstructions(original, ignored, *c->getFunction(), nullptr, &locked);
    // A plain BT is one SC observation, but remains non-atomic for races.
    if (mn == "bt")
      old = b.CreateLoad(wordTy, word, true);
    else if (!threaded || locked)
      old = b.CreateAtomicRMW(op, word, operand, Align(1), order);
    else {
      old = b.CreateLoad(wordTy, word, true);
      Value *next = mn == "bts" ? b.CreateOr(old, operand)
                    : mn == "btc" ? b.CreateXor(old, operand)
                                  : b.CreateAnd(old, operand);
      b.CreateStore(next, word, true);
    }
    flag = b.CreateIsNotNull(b.CreateAnd(old, mask));
  } else {
    bool add = mn == "inc" || mn == "add" || mn == "xadd";
    if (!v)
      v = ConstantInt::get(t, 1);
    auto op = mn == "xchg" || mn == "mov" ? AtomicRMWInst::Xchg
              : add                         ? AtomicRMWInst::Add
                                            : AtomicRMWInst::Sub;
    Value *old = b.CreateAtomicRMW(op, c->getArgOperand(0), v, MaybeAlign(), order);
    if (k->flag == 'o')
      return old;
    if (k->flag == 'z')
      flag = b.CreateIsNull(add ? b.CreateAdd(old, v) : b.CreateSub(old, v));
  }
  if (k->flag == 's')
    return b.CreateSExt(flag, ty);
  if (flagTy)
    b.CreateStore(b.CreateZExt(flag, flagTy), c->getArgOperand(1));
  return PoisonValue::get(ty);
}

// Whether an asm calls through a function pointer in a global the program
// declares without defining, as the kernel's paravirt calls do through
// pv_irq_ops: its code is "call *$n", operand n a constant ("i") address in
// such a global. kinds and operands are those of lowerInlineAsm. outside holds
// the globals already proved to be such: the proof asks nothing about c, and
// lowering an asm adds no name or use of the global that the proof refuses.
// It can remove one, so a refusal is not kept.
static bool callsOutside(CallInst *c, StringRef code, ArrayRef<std::string> kinds,
                         ArrayRef<StringRef> operands,
                         SmallPtrSetImpl<const GlobalVariable *> &outside) {
  unsigned n;
  if (!code.consume_front("call *$") || code.getAsInteger(10, n) || n >= operands.size() ||
      operands[n] != "i")
    return false;
  Value *p = c->getArgOperand(n - count(kinds.take_front(n), "=v"));
  auto *g = p->getType()->isPointerTy() ? dyn_cast<GlobalVariable>(getUnderlyingObject(p))
                                        : nullptr;
  if (!g || !g->isDeclaration())
    return false;
  if (outside.contains(g))
    return true;
  // Assembly definitions and textual stores have no LLVM use of g.
  auto namesGlobal = [&](ArrayRef<StringRef> names) {
    return any_of(names, [&](StringRef name) { return asmSymbol(*c->getModule(), name) == g; });
  };
  for (const auto &fragment : c->getModule()->getModuleInlineAsm()) {
    SmallVector<StringRef, 8> names;
    asmDefinedSymbols(fragment.Asm, names);
    if (namesGlobal(names))
      return false;
  }
  for (Function &f : *c->getModule())
    for (Instruction &inst : instructions(f))
      if (auto *call = dyn_cast<CallInst>(&inst); call && call->isInlineAsm()) {
        unsigned bits;
        std::string code = inlineInstructions(
            cast<InlineAsm>(call->getCalledOperand())->getAsmString(), bits, f);
        SmallVector<StringRef, 8> names;
        asmNames(code, names);
        if (namesGlobal(names))
          return false;
      }
  // A declaration can still hold program code after a store or an escape.
  SmallVector<const Value *, 8> pending{g};
  SmallPtrSet<const Value *, 16> seen;
  while (!pending.empty()) {
    const Value *v = pending.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    for (const User *u : v->users()) {
      if (isa<GEPOperator>(u) || isa<BitCastOperator>(u) || isa<PtrToIntOperator>(u))
        pending.push_back(u);
      else if (auto *load = dyn_cast<LoadInst>(u); load && load->getPointerOperand() == v)
        continue;
      else if (auto *call = dyn_cast<CallInst>(u); call && call->getMetadata("vereda.asm.outside"))
        continue;
      else if (auto *call = dyn_cast<CallInst>(u); call && call->isInlineAsm()) {
        unsigned bits;
        std::string other = inlineInstructions(
            cast<InlineAsm>(call->getCalledOperand())->getAsmString(), bits, *call->getFunction());
        StringRef target(other);
        unsigned operand;
        if (!target.consume_front("call *$") || target.getAsInteger(10, operand))
          return false;
        SmallVector<StringRef, 8> constraints;
        SplitString(cast<InlineAsm>(call->getCalledOperand())->getConstraintString(), constraints, ",");
        if (operand >= constraints.size() || constraints[operand] != "i")
          return false;
        unsigned outputs = count_if(ArrayRef(constraints).take_front(operand), [](StringRef k) {
          return k.starts_with("=") && !k.starts_with("=*");
        });
        if (operand < outputs || operand - outputs >= call->arg_size() ||
            call->getArgOperand(operand - outputs) != v)
          return false;
      } else
        return false;
    }
  }
  outside.insert(g);
  return true;
}

// Only a full-width, balanced pair copies a register or saves the flags.
// Reject operand modifiers that could name a narrower subregister.
static bool stackPair(CallInst *c, StringRef code, StringRef ops, bool flags) {
  const Triple &triple = c->getModule()->getTargetTriple();
  if (!triple.isX86() || cast<InlineAsm>(c->getCalledOperand())->getAsmString().contains("${"))
    return false;
  unsigned width = triple.isArch64Bit() ? 64 : 32;
  auto [push, pop] = code.split(" ; ");
  if (pop != "pop $0" && pop != (width == 64 ? "popq $0" : "popl $0"))
    return false;
  Type *ty = c->getType();
  if (flags) {
    if (push != "pushf" && push != (width == 64 ? "pushfq" : "pushfl"))
      return false;
    if (ops == "=r")
      return ty->isIntegerTy(width);
    if (!is_contained({"=*m", "=*rm", "=*mr"}, ops) || !ty->isVoidTy())
      return false;
    Type *slot = c->getParamElementType(0);
    return slot && slot->isIntegerTy(width);
  }
  return (push == "push $1" || push == (width == 64 ? "pushq $1" : "pushl $1")) &&
         ops == "=r,r" && ty == c->getArgOperand(0)->getType() &&
         (ty->isIntegerTy(width) ||
          (ty->isPointerTy() && c->getDataLayout().getPointerTypeSizeInBits(ty) == width));
}

// Recognize the kernel's device-register asm before the threaded admission
// scan as well as during lowering. Keep the original operand spellings.
enum class KernelIO { None, In, Out, Read, Write, Current, Barrier, PortString };
static KernelIO kernelIO(CallInst *c) {
  auto *ia = dyn_cast<InlineAsm>(c->getCalledOperand());
  if (!ia || ia->getDialect() != InlineAsm::AD_ATT || ia->canThrow() || ia->isAlignStack())
    return KernelIO::None;
  auto arch = c->getModule()->getTargetTriple().getArch();
  if (arch != Triple::x86 && arch != Triple::x86_64) return KernelIO::None;
  StringRef code = ia->getAsmString(), constraints = ia->getConstraintString();
  if (!constraints.consume_back(",~{dirflag},~{fpsr},~{flags}")) return KernelIO::None;
  // Under SC these hardware fences add no ordering beyond the SC ledger.
  if (is_contained({"mfence", "lfence", "sfence"}, code) && ia->hasSideEffects() &&
      constraints == "~{memory}" && c->getType()->isVoidTy() && c->arg_empty())
    return KernelIO::Barrier;
  for (unsigned i = 0; i != 4; ++i) {
    unsigned width = 8u << i;
    std::string suffix(1, "bwlq"[i]);
    std::string output = i == 0 ? "${0:b}" : "$0";
    if (i < 3 && ia->hasSideEffects()) {
      // The tied pointer and count are the complete architectural outputs
      // of forward string I/O. Require the native address size for both.
      bool input = code.ends_with("ins" + suffix);
      StringRef text = code;
      text.consume_front("cld ; ");
      if ((text.consume_front("rep; ") || text.consume_front("rep ; ") ||
           text.consume_front("rep ")) &&
          (text == "ins" + suffix || text == "outs" + suffix) &&
          constraints == (input ? "={di},={cx},{dx},0,1" : "={si},={cx},{dx},0,1") &&
          !c->hasOperandBundles() && c->arg_size() == 3 &&
          c->getArgOperand(0)->getType()->isIntegerTy() &&
          c->getArgOperand(1)->getType() == PointerType::getUnqual(c->getContext()) &&
          c->getArgOperand(2)->getType()->isIntegerTy(arch == Triple::x86 ? 32 : 64) &&
          c->getType() == StructType::get(c->getArgOperand(1)->getType(),
                                         c->getArgOperand(2)->getType()))
        return KernelIO::PortString;
      if ((code == "in" + suffix + " ${1:w}, " + output ||
           code == "in ${1:w},$0") && constraints == "={ax},N{dx}" &&
          c->getType()->isIntegerTy(width) && c->arg_size() == 1 &&
          c->getArgOperand(0)->getType()->isIntegerTy()) return KernelIO::In;
      if (code == "out" + suffix + " " + output + ", ${1:w}" &&
          constraints == "{ax},N{dx}" && c->getType()->isVoidTy() && c->arg_size() == 2 &&
          c->getArgOperand(0)->getType()->isIntegerTy(width) &&
          c->getArgOperand(1)->getType()->isIntegerTy()) return KernelIO::Out;
    }
    if (ia->hasSideEffects() &&
        (code == "mov" + suffix + " ($1),$0") &&
        constraints == (i == 0 ? "=q,r,~{memory}" : "=r,r,~{memory}") &&
        c->arg_size() == 1 && c->getType()->isIntegerTy(width) &&
        c->getArgOperand(0)->getType()->isPointerTy()) return KernelIO::Read;
    if (ia->hasSideEffects() && code == "mov" + suffix + " $1,$0" &&
        constraints == (i == 0 ? "=q,*m,~{memory}" : "=r,*m,~{memory}") &&
        c->arg_size() == 1 && c->getType()->isIntegerTy(width) &&
        c->getParamElementType(0) == c->getType()) return KernelIO::Read;
    if (ia->hasSideEffects() && code == "mov" + suffix + " $0,$1" &&
        constraints == (i == 0 ? "q,*m,~{memory}" : "r,*m,~{memory}") &&
        c->arg_size() == 2 && c->getType()->isVoidTy() &&
        c->getArgOperand(0)->getType()->isIntegerTy(width) &&
        c->getParamElementType(1) == c->getArgOperand(0)->getType()) return KernelIO::Write;
  }
  if ((code == "movq %gs:${1:P},$0" ||
       (code == "movl %gs:${1:P},$0" && c->getDataLayout().getPointerSizeInBits() == 32)) &&
      constraints == "=r,p" &&
      c->getType()->isPointerTy() && c->arg_size() == 1) {
    auto *g = dyn_cast<GlobalVariable>(c->getArgOperand(0));
    if (g && g->getName() == "current_task" && g->isDeclaration())
      return KernelIO::Current;
  }
  return KernelIO::None;
}


// Whether code only moves the CPU's interrupt flag through registers and the
// stack below the stack pointer: pushf with pop saves it, push with popf
// restores it, cli and sti clear and set it. Each pthread has its own flags,
// so such an asm touches no shared state; a "memory" clobber on it is only a
// compiler barrier. Pushes and pops must balance; operands are registers,
// asm operands or immediates, never memory.
static bool flagsOnly(StringRef code) {
  SmallVector<StringRef, 4> insts;
  code.split(insts, " ; ");
  // Each stack slot records whether pushf filled it. A register pop must
  // take the flags, and popf must take them or a register, so a plain
  // push/pop pair, which moves an arbitrary value, does not qualify.
  SmallVector<bool, 4> slots;
  for (StringRef inst : insts) {
    auto [mn, op] = inst.split(' ');
    bool reg = !op.contains('(') && (op.starts_with("$") || op.starts_with("%"));
    bool pushf = is_contained({"pushf", "pushfl", "pushfq"}, mn) && op.empty();
    bool popf = is_contained({"popf", "popfl", "popfq"}, mn) && op.empty();
    if (pushf || (is_contained({"push", "pushl", "pushq"}, mn) && reg))
      slots.push_back(pushf);
    else if (popf || (is_contained({"pop", "popl", "popq"}, mn) && reg)) {
      if (slots.empty() || (!popf && !slots.back()))
        return false;
      slots.pop_back();
    } else if (!is_contained({"cli", "sti"}, mn) || !op.empty())
      return false;
  }
  return !code.empty() && slots.empty();
}

// Whether c is the kernel's paravirt call through one of pv_irq_ops' first
// four slots (save_fl, restore_fl, irq_disable, irq_enable), the paravirt
// form of the flag code above. callsOutside must still prove that the slot
// holds no program code.
static bool irqFlagsCall(const CallInst *c, StringRef code) {
  unsigned n;
  if (!code.consume_front("call *$") || code.getAsInteger(10, n))
    return false;
  Type *ty = c->getType();
  unsigned outputs = ty->isVoidTy() ? 0 : ty->isStructTy() ? ty->getStructNumElements() : 1;
  if (n < outputs || n - outputs >= c->arg_size() ||
      !c->getArgOperand(n - outputs)->getType()->isPointerTy())
    return false;
  const DataLayout &dl = c->getDataLayout();
  APInt offset(dl.getIndexTypeSizeInBits(c->getArgOperand(n - outputs)->getType()), 0);
  auto *g = dyn_cast<GlobalVariable>(
      c->getArgOperand(n - outputs)->stripAndAccumulateConstantOffsets(dl, offset, true));
  return g && g->getName() == "pv_irq_ops" && g->isDeclaration() &&
         offset.ult(4 * dl.getPointerSize());
}

// VMware's legacy balloon GET_TARGET and GUEST_ID exchange only register
// scalars with the host. START resets ownership, and LOCK/UNLOCK lend pages;
// they retain the memory clobber until their guest-memory effects are modeled.
// Match the original GNU-as spelling, not the normalized instruction: prefixes
// such as LOCK are invalid here even when the assembler emits their bytes.
static bool vmwareBalloonRegisters(CallInst *c, InlineAsm *ia) {
  auto *result = dyn_cast<StructType>(c->getType());
  if (c->getModule()->getTargetTriple().getArch() != Triple::x86_64 ||
      ia->getDialect() != InlineAsm::AD_ATT || ia->getAsmString() != "inl (%dx)" || !ia->hasSideEffects() ||
      ia->getConstraintString() !=
          "={ax},={cx},={dx},={bx},0,1,2,3,~{memory},~{dirflag},~{fpsr},~{flags}" ||
      !result || result->getNumElements() != 4 || c->arg_size() != 4 ||
      !all_of(result->elements(), [](Type *t) { return t->isIntegerTy(64); }) ||
      !all_of(c->args(), [](Value *v) { return v->getType()->isIntegerTy(64); }))
    return false;
  auto constant = [&](unsigned n, uint64_t value) {
    auto *v = dyn_cast<ConstantInt>(c->getArgOperand(n));
    return v && v->equalsInt(value);
  };
  return constant(0, 0x456c6d6f) && constant(2, 0x5670) &&
         (constant(1, 1) || constant(1, 4));
}

// An inline asm whose operands name a function of the program, or a symbol
// another asm of the module may define, may call or jump there, and one
// that returns, or calls or jumps through a register, memory or an operand,
// may go anywhere: code that runs where the asm stands and that the walker,
// which gives an asm only unknown register outputs, does not run (#1400). A
// marker before such an asm has the walker refuse it when reached. After
// lowerInlineAsm, whose idioms are gone by now; definers is from before it. A
// name after % is a register and $0 or ${0:c} an operand; none is a symbol.
// What the scan cannot read counts as a transfer (#1444).
// What each inline asm of the module may define; the module-level asm goes
// by null.
using AsmDefiners = SmallVector<std::pair<const InlineAsm *, SmallVector<StringRef, 4>>, 4>;
static AsmDefiners asmDefiners(Module &m) {
  AsmDefiners definers;
  SmallVector<StringRef, 4> defined;
  for (const auto &fragment : m.getModuleInlineAsm())
    asmDefinedSymbols(fragment.Asm, defined);
  if (!defined.empty())
    definers.emplace_back(nullptr, defined);
  for (Function &f : m)
    for (Instruction &inst : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&inst); c && c->isInlineAsm()) {
        auto *ia = cast<InlineAsm>(c->getCalledOperand());
        defined.clear();
        asmDefinedSymbols(ia->getAsmString(), defined);
        if (!defined.empty())
          definers.emplace_back(ia, defined);
      }
  return definers;
}

// Read literal data in the target's little-endian order, then decode only
// x86 NOPs and register POPCNT. Keep operand punctuation so a relocation
// or arithmetic expression cannot become a sequence of literal bytes.
static bool asmDataFallsThrough(StringRef statement, const Triple &triple) {
  if (!triple.isX86())
    return false;
  statement = statement.trim();
  // Labels may be glued to the directive.
  if (statement.contains(':'))
    statement = statement.substr(statement.rfind(':') + 1).ltrim();
  size_t blank = statement.find_first_of(" \t");
  StringRef directive = statement.take_front(blank);
  StringRef operands = blank == StringRef::npos ? StringRef() : statement.substr(blank);
  unsigned width = StringSwitch<unsigned>(directive.lower())
                       .Case(".byte", 1).Case(".word", 2).Case(".long", 4).Default(0);
  if (!width)
    return false;
  SmallVector<uint8_t, 16> bytes;
  do {
    auto [operand, rest] = operands.split(',');
    operand = operand.trim();
    uint64_t value;
    if (operand.empty() || !isDigit(operand.front()) || operand.getAsInteger(0, value) ||
        value >= (uint64_t(1) << (width * 8)))
      return false;
    for (unsigned i = 0; i < width; ++i)
      bytes.push_back(value >> (8 * i));
    if (rest.empty()) {
      if (operands.ends_with(","))
        return false;
      break;
    }
    operands = rest;
  } while (true);
  size_t i = 0;
  while (i < bytes.size()) {
    // F3 [REX] 0F B8 /r. Require a register source and a complete
    // instruction. Register outputs retain the ordinary fresh-value model.
    if (bytes[i] == 0xf3) {
      ++i;
      if (triple.isArch64Bit() && i < bytes.size() && (bytes[i] & 0xf0) == 0x40)
        ++i;
      if (bytes.size() - i < 3 || bytes[i] != 0x0f || bytes[i + 1] != 0xb8 ||
          bytes[i + 2] < 0xc0)
        return false;
      i += 3;
      continue;
    }
    size_t start = i;
    while (i < bytes.size() && bytes[i] == 0x66)
      ++i;
    if (i == bytes.size())
      return false;
    if (bytes[i] == 0x90) {
      ++i;
    } else {
      if (bytes.size() - i < 3 || bytes[i] != 0x0f || bytes[i + 1] != 0x1f)
        return false;
      unsigned modrm = bytes[i + 2], mod = modrm >> 6, rm = modrm & 7;
      if ((modrm & 0x38) != 0) // Only /0 is NOP.
        return false;
      i += 3;
      unsigned displacement = mod == 1 ? 1 : mod == 2 ? 4 : 0;
      if (mod != 3 && rm == 4) {
        if (i == bytes.size())
          return false;
        unsigned base = bytes[i++] & 7;
        if (mod == 0 && base == 5)
          displacement = 4;
      } else if (mod == 0 && rm == 5) {
        displacement = 4;
      }
      if (bytes.size() - i < displacement)
        return false;
      i += displacement;
    }
    // Longer instructions fault, even if their opcode would otherwise be NOP.
    if (i - start > 15)
      return false;
  }
  return true;
}

// Consume plain leading labels, including whitespace before the colon.
// Colons in operands and comments do not introduce labels.
static StringRef asmWithoutLabels(StringRef statement,
                                  SmallVectorImpl<StringRef> *labels = nullptr) {
  statement = statement.ltrim();
  while (statement.contains(':')) {
    StringRef label = statement.split(':').first.trim();
    if (label.empty() || !all_of(label, [](char ch) {
          return isAlnum(ch) || ch == '_' || ch == '.' || ch == '$';
        }))
      break;
    if (labels)
      labels->push_back(label);
    statement = statement.split(':').second.ltrim();
  }
  return statement;
}

// A .skip in code is safe padding only with an explicit x86 NOP fill.
// Its count may use integer constants, operators and this asm's numeric
// local label references. The assembler validates the expression grammar;
// no symbol, operand, string or instruction can enter through this rule.
static bool asmNopPadding(StringRef statement, ArrayRef<StringRef> labels,
                          bool x86) {
  if (!x86)
    return false;
  // Strip only leading numeric labels. A colon in a comment or operand
  // must never hide the actual count or fill.
  statement = statement.ltrim();
  while (!statement.empty() && isDigit(statement.front())) {
    StringRef label = statement.take_while(isDigit);
    statement = statement.drop_front(label.size()).ltrim();
    if (!statement.consume_front(":"))
      return false;
    statement = statement.ltrim();
  }
  if (!statement.take_front(5).equals_insensitive(".skip"))
    return false;
  StringRef args = statement.drop_front(5).trim();
  auto [count, fill] = args.split(',');
  unsigned byte;
  if (fill.trim().getAsInteger(0, byte) || byte != 0x90 || count.trim().empty())
    return false;
  while (!count.empty()) {
    if (isDigit(count.front())) {
      StringRef number = count.take_while([](char ch) { return isAlnum(ch); });
      uint64_t value;
      if (number.size() > 1 && (number.back() == 'b' || number.back() == 'f') &&
          all_of(number.drop_back(), isDigit)) {
        if (!is_contained(labels, number.drop_back()))
          return false;
      } else if (number.getAsInteger(0, value)) {
        return false;
      }
      count = count.drop_front(number.size());
    } else {
      if (!StringRef(" \t()+-*/%<>&|^~!").contains(count.front()))
        return false;
      count = count.drop_front();
    }
  }
  return true;
}

// Section directives can nest. Alternative replacement and auxiliary code
// can execute even though it is emitted away from the inline instruction.
// Keep .previous separate from the push/pop stack, as GAS does.
struct AsmTransferSection {
  StringRef current, previous;
  SmallVector<StringRef, 4> stack;

  bool update(StringRef directive, ArrayRef<StringRef> words) {
    if (directive == ".section" || directive == ".pushsection" || directive == ".text") {
      if (directive == ".pushsection")
        stack.push_back(current);
      previous = current;
      current = directive == ".text" ? ".text" : asmSectionName(words);
    } else if (directive == ".popsection") {
      if (stack.empty())
        return false;
      previous = current;
      current = stack.pop_back_val();
    } else if (directive == ".previous") {
      std::swap(current, previous);
    } else {
      return false;
    }
    return true;
  }

  bool alternative() const {
    return current == ".altinstr_replacement" || current == ".altinstr_aux";
  }

  bool away(const Function &f) const {
    return !current.empty() && current != ".text" &&
           !current.starts_with(".text.") && current != f.getSection();
  }
};

static void refuseAsmTransfers(Module &m, const AsmDefiners &definers) {
  SmallVector<CallInst *, 8> asms;
  for (Function &f : m)
    for (Instruction &inst : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&inst)) {
        if (c->isInlineAsm())
          asms.push_back(c);
        else if (Function *target = calledFunction(*c); target && target->isDeclaration() &&
                 any_of(definers, [&](const auto &d) {
                   return any_of(d.second, [&](StringRef name) { return asmSymbol(m, name) == target; });
                 })) {
          auto marker = m.getOrInsertFunction("__vereda_unsupported_asm_transfer",
              FunctionType::get(Type::getVoidTy(m.getContext()), false));
          IRBuilder<>(c).CreateCall(marker)->setDebugLoc(c->getDebugLoc());
        }
      }
  for (CallInst *c : asms) {
    auto *ia = cast<InlineAsm>(c->getCalledOperand());
    bool outside = c->getMetadata("vereda.asm.outside") != nullptr;
    std::string text = asmText(*c);
    // Intel syntax and a choice of dialects ({att|intel}, $( $| $) here) are
    // not read: such an asm may do anything.
    // Nor is one with a comment, which may stand between any two words, or
    // with a macro, a repeat, a condition or another file.
    static const Regex unread("\\$[(|]|/\\*|\\.(intel_syntax|macro|altmacro|rept|irpc?|if[a-z]*|include)",
                              Regex::IgnoreCase);
    bool indirect = ia->getDialect() != InlineAsm::AD_ATT || unread.match(text);
    SmallVector<StringRef, 8> statements, names, own, transferNames, operandNames;
    SplitString(text, statements, "\n\r;");
    // Only labels in the code at the asm site are local exemptions. A
    // branch into a skipped section makes that section executable too.
    AsmTransferSection labelSection;
    SmallVector<StringRef, 4> awayLabels, numericLabels;
    for (StringRef statement : statements) {
      SmallVector<StringRef, 4> labels;
      StringRef rest = asmWithoutLabels(statement, &labels);
      for (StringRef label : labels) {
        if (all_of(label, isDigit))
          numericLabels.push_back(label);
        if (labelSection.away(*c->getFunction()))
          awayLabels.push_back(label);
        else if (all_of(label, isDigit))
          own.push_back(label);
      }
      SmallVector<StringRef, 4> words;
      SplitString(rest, words, " \t");
      if (!words.empty())
        labelSection.update(words[0], words);
    }
    auto local = [&](StringRef target) {
      return target.size() > 1 && (target.back() == 'b' || target.back() == 'f') &&
             is_contained(own, target.drop_back()) &&
             !is_contained(awayLabels, target.drop_back());
    };
    AsmTransferSection section;
    for (StringRef statement : statements) {
      SmallVector<StringRef, 8> words;
      SplitString(asmWithoutLabels(statement), words, " \t,()+-@=");
      ArrayRef<StringRef> w(words);
      // A label may be glued to what follows it (1:call f).
      StringRef glued;
      while (!w.empty() && glued.empty() && w[0].contains(':')) {
        glued = w[0].substr(w[0].rfind(':') + 1);
        if (glued.empty())
          w = w.drop_front();
      }
      if (w.empty())
        continue;
      std::string first = (glued.empty() ? w[0] : glued).lower();
      // Data where the asm stands is code no one reads here (.byte 0xff,
      // 0xd0 is call *%rax), and so is what any directive but these makes,
      // decoded fall-through instructions and NOP padding aside.
      bool sectionDirective = section.update(first, w);
      bool code = !section.away(*c->getFunction()) || section.alternative();
      if (!sectionDirective && first[0] == '.' && code &&
          !is_contained<StringRef>({".align", ".balign", ".p2align", ".att_syntax", ".globl",
                                    ".global", ".type", ".size"}, StringRef(first)) &&
          !asmDataFallsThrough(statement, m.getTargetTriple()) &&
          !(first == ".skip" && asmNopPadding(statement, numericLabels,
                                              m.getTargetTriple().isX86())))
        indirect = true;
      // A transfer is looked for at each word, whatever prefixes come before
      // it (lock, notrack, bnd, a segment), in any case of letters. A return
      // goes where no name says, and so does a call or jump to anything but
      // plain names and offsets or a numeric label of this asm. A conditional
      // jump, a loop or a transaction's start goes only to such a label.
      static const Regex returns("^(l?ret[fqlw]?|iret[dqlw]?|sysret[lq]?|sysexit[lq]?)$"),
          jumps("^l?(call|jmp)[qlw]?$"), branches("^(j[a-z]{1,4}|loop[a-z]{0,3}|xbegin)$");
      for (size_t i = 0; i < w.size(); ++i) {
        std::string word = (i || glued.empty() ? w[i] : glued).lower();
        ArrayRef<StringRef> targets = w.drop_front(i + 1);
        if (jumps.match(word) || branches.match(word))
          for (StringRef target : targets)
            asmNames(target, transferNames);
        if (section.alternative() && (jumps.match(word) || branches.match(word)))
          indirect = true;
        if (returns.match(word))
          indirect = true;
        else if (jumps.match(word))
          indirect |= targets.empty() || !all_of(targets, [&](StringRef target) {
            return all_of(target, [](char ch) { return isAlnum(ch) || ch == '_' || ch == '.'; });
          }) || (isDigit(targets[0][0]) && !local(targets[0])) ||
                      any_of(targets, [&](StringRef target) {
                        return is_contained(awayLabels, target);
                      });
        else if (branches.match(word))
          indirect |= targets.size() != 1 || !local(targets[0]);
      }
      for (auto [index, word] : enumerate(w)) {
        // $0 and ${0:c} are operands; a literal $ is written $$.
        size_t dollar = word.find('$');
        bool operand = dollar != StringRef::npos && dollar + 1 < word.size() &&
                       (isDigit(word[dollar + 1]) || word[dollar + 1] == '{');
        if (!operand && !word.starts_with("%")) {
          SplitString(word, names, ":$*");
          if (index)
            SplitString(word, operandNames, ":$*");
        }
      }
    }
    if (!(indirect && !outside) && none_of(names, [&](StringRef name) {
          const GlobalValue *g = asmSymbol(m, name);
          return (g && !g->isDeclaration() &&
                  ((g->getValueType()->isFunctionTy() && is_contained(operandNames, name)) ||
                   is_contained(transferNames, name))) ||
                 any_of(definers, [&](const auto &definer) {
                   return definer.first != ia && is_contained(definer.second, name);
                 });
        }))
      continue;
    auto unsupported = m.getOrInsertFunction(
        "__vereda_unsupported_asm_transfer", FunctionType::get(Type::getVoidTy(m.getContext()), false));
    auto *marker = IRBuilder<>(c).CreateCall(unsupported);
    marker->setDebugLoc(c->getDebugLoc());
  }
}

// Inline asm (issue #19). The idioms of the kernel headers in SV-COMP's LDV
// tasks that are exact in IR become IR: one that runs nothing inline or only
// a fence or pause (a compiler barrier, nothing in one thread) goes when it
// has no register output, or when its one output is tied to an input, which
// the output then is (OPTIMIZER_HIDE_VAR, RELOC_HIDE); ud2 becomes
// llvm.trap, which ends the path as __builtin_trap does, where the program
// expects no return (BUG()), but not where a trap handler may resume after
// it, as newer kernels' WARN() has it; bswap becomes
// llvm.bswap; the kernel's atomics are above, and its cmpxchg becomes a
// cmpxchg. Of its MMIO accessors (asm/io.h), a write is a
// store, and a read, a mov from memory into a register, writes no memory, so
// it loses its "memory" clobber and the walker gives it a nondet value, as a
// device register may hold anything (its operand is still loaded, for the
// checks on the pointer). A paravirt call (callsOutside) calls a function
// the program does not define, as lowerCalls has it, given the asm's
// inputs: it may write memory, and the asm, without its "memory" clobber,
// gives its register outputs nondet values. An asm with alternatives, code
// the kernel may patch in at boot, or in Intel syntax is none of these. The walker handles
// the rest. Returns the instructions it makes, which checkDereferences, run
// before, has not seen.
static SmallPtrSet<Instruction *, 8> lowerInlineAsm(Module &m) {
  SmallPtrSet<Instruction *, 8> made;
  DenseMap<FunctionType *, Function *> unknown; // one per type
  SmallVector<CallInst *, 8> asms;
  SmallPtrSet<const GlobalVariable *, 4> outside; // see callsOutside
  SmallVector<StringRef, 4> macros;
  for (const auto &fragment : m.getModuleInlineAsm())
    asmDefinedMacros(fragment.Asm, macros);
  for (Function &f : m)
    for (Instruction &inst : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&inst); c && c->isInlineAsm()) {
        auto *ia = cast<InlineAsm>(c->getCalledOperand());
        asmDefinedMacros(ia->getAsmString(), macros);
        if (ia->getDialect() == InlineAsm::AD_ATT && !ia->getAsmString().contains(".altinstr"))
          asms.push_back(c);
      }
  for (CallInst *c : asms) {
    auto *ia = cast<InlineAsm>(c->getCalledOperand());
    if (invalidLock(c, ia)) {
      auto unsupported = m.getOrInsertFunction(
          "__vereda_unsupported_lock", FunctionType::get(Type::getVoidTy(m.getContext()), false));
      auto *marker = IRBuilder<>(c).CreateCall(unsupported);
      marker->setDebugLoc(c->getDebugLoc());
      continue;
    }
    // A macro may replace even a mnemonic we normally erase or model.
    // Keep its invocation for the transfer scan instead of lowering it.
    SmallVector<StringRef, 8> statements;
    SplitString(ia->getAsmString(), statements, "\n\r;");
    if (any_of(statements, [&](StringRef statement) {
          SmallVector<StringRef, 4> words;
          SplitString(statement, words, " \t");
          ArrayRef<StringRef> w(words);
          while (!w.empty() && w[0].ends_with(":"))
            w = w.drop_front();
          StringRef mnemonic = w.empty() ? "" : w[0];
          if (mnemonic.contains(':'))
            mnemonic = mnemonic.rsplit(':').second;
          return !mnemonic.empty() && is_contained(macros, mnemonic);
        }))
      continue;
    unsigned bits;
    SmallVector<std::pair<std::string, std::string>, 2> modifiers;
    std::string code = inlineInstructions(ia->getAsmString(), bits, *c->getFunction(), &modifiers);
    bool byteRegister = modifiers.size() == 1 && modifiers[0].first == "1" &&
                        modifiers[0].second == "b";
    SmallVector<StringRef, 4> operands;
    SmallVector<std::string, 4> kinds;
    for (StringRef k : split(ia->getConstraintString(), ','))
      if (!k.starts_with("~")) {
        operands.push_back(k);
        kinds.push_back(k.starts_with("=*") ? "=*m"
                        : k.starts_with("*") ? "*m"
                        : k.starts_with("=") ? "=v"
                        : isDigit(k[0])      ? k.str()
                                             : "v");
      }
    std::string ops = join(operands, ","), shape = join(kinds, ",");
    Type *ty = c->getType();
    auto sized = [&](Type *t) { return !bits || bits == m.getDataLayout().getTypeSizeInBits(t); };
    IRBuilder<> b(c);
    Instruction *before = c->getPrevNode(); // each lowering puts its instructions before c
    Value *r = nullptr;
    KernelIO io = kernelIO(c);
    if (io == KernelIO::PortString) {
      StringRef op = ia->getAsmString().rsplit(' ').second;
      unsigned size = op.ends_with("b") ? 1 : op.ends_with("w") ? 2 : 4;
      auto *addr = c->getArgOperand(1), *count = c->getArgOperand(2);
      auto *ft = FunctionType::get(b.getVoidTy(), {b.getInt16Ty(), b.getPtrTy(), count->getType()}, false);
      std::string name = ("__vereda_rep_" + op).str();
      if (auto *g = m.getNamedValue(name); g && (!isa<Function>(g) || !g->isDeclaration() ||
                                                g->getValueType() != ft))
        continue;
      auto port = b.CreateZExtOrTrunc(c->getArgOperand(0), b.getInt16Ty());
      b.CreateCall(m.getOrInsertFunction(name, ft), {port, addr, count});
      auto *bytes = b.CreateMul(count, ConstantInt::get(count->getType(), size));
      Value *next = b.CreateGEP(b.getInt8Ty(), addr, bytes);
      r = b.CreateInsertValue(PoisonValue::get(ty), next, 0);
      r = b.CreateInsertValue(r, ConstantInt::get(count->getType(), 0), 1);
    } else if (io == KernelIO::In) {
      c->setMetadata("vereda.asm.outside", MDNode::get(m.getContext(), {}));
    } else if (io == KernelIO::Out) {
      r = PoisonValue::get(ty);
    } else if (io == KernelIO::Read) {
      r = b.CreateLoad(ty, c->getArgOperand(0), true);
    } else if (io == KernelIO::Write) {
      b.CreateStore(c->getArgOperand(0), c->getArgOperand(1), true);
      r = PoisonValue::get(ty);
    } else if (Type *task = StructType::getTypeByName(m.getContext(), "struct.task_struct");
               io == KernelIO::Current && task && task->isSized()) {
      // The object escapes and is copied by the existing TLS machinery.
      // Its initial bytes are nondeterministic, not an invented kernel state.
      // Without a sized task_struct the program never accesses the task by
      // its type, so the asm stays a register-only one below: a fresh pointer
      // at each call, as before the object existed.
      auto *object = m.getGlobalVariable("__vereda_current_task_object", true);
      if (!object) {
        object = new GlobalVariable(m, task, false, GlobalValue::InternalLinkage,
                                    UndefValue::get(task), "__vereda_current_task_object");
        object->setThreadLocalMode(GlobalVariable::GeneralDynamicTLSModel);
      }
      r = object;
    } else if (is_contained({"", "mfence", "lfence", "sfence", "pause", "nop", "rep ; nop"}, code)) {
      if (ty->isVoidTy())
        r = PoisonValue::get(ty);
      else if (ops == "=r,0" && CastInst::isBitOrNoopPointerCastable(
                                    c->getArgOperand(0)->getType(), ty, m.getDataLayout()))
        r = b.CreateBitOrPointerCast(c->getArgOperand(0), ty);
    } else if (stackPair(c, code, ops, false) && !startsThreads(m)) {
      r = c->getArgOperand(0);
    } else if (code == "ud2" && ty->isVoidTy() && noReturn(c->getNextNode())) {
      b.CreateIntrinsic(Intrinsic::trap, {});
      r = PoisonValue::get(ty);
    } else if (code == "bswap $0" && ops == "=r,0" && ty == c->getArgOperand(0)->getType() &&
               (ty->isIntegerTy(32) || ty->isIntegerTy(64)) && sized(ty)) {
      r = b.CreateUnaryIntrinsic(Intrinsic::bswap, c->getArgOperand(0));
    } else if (code == "mov $0,$1" && shape == "v,*m" &&
               c->getArgOperand(0)->getType() == c->getParamElementType(1) &&
               sized(c->getArgOperand(0)->getType())) {
      b.CreateStore(c->getArgOperand(0), c->getArgOperand(1), /*isVolatile=*/true);
      r = PoisonValue::get(ty);
    } else if (code == "cmpxchg $2,$1" && shape == "=v,=*m,v,0,*m" &&
               StringRef(ops).starts_with("={ax},") &&
               c->getArgOperand(1)->getType() == ty && c->getArgOperand(2)->getType() == ty) {
      Type *memoryTy = c->getParamElementType(0);
      bool integer = ty->isIntegerTy() && memoryTy == ty && sized(ty);
      bool pointer = false;
      Type *addressTy = c->getArgOperand(0)->getType();
      if (ty->isPointerTy() && ty->getPointerAddressSpace() == 0 &&
          addressTy->isPointerTy() && addressTy->getPointerAddressSpace() == 0) {
        unsigned width = m.getDataLayout().getPointerTypeSizeInBits(ty);
        // CIL describes the pointer slot as an integer word. Keep the values
        // pointer-typed so cmpxchg preserves their provenance and old value.
        // Keep operand spellings unmodified: modifiers can change a register
        // width or the way the memory operand is printed.
        pointer = bits == width && ops == "={ax},=*m,r,0,*m" && memoryTy &&
                  (memoryTy == ty || memoryTy->isIntegerTy(width)) &&
                  !ia->getAsmString().contains("${");
      }
      if (integer || pointer) {
        auto order = AtomicOrdering::SequentiallyConsistent;
        r = b.CreateExtractValue(b.CreateAtomicCmpXchg(c->getArgOperand(0), c->getArgOperand(2),
                                                       c->getArgOperand(1), MaybeAlign(), order,
                                                       order),
                                 0);
      }
    } else if (code == "mov $1,$0" && shape == "=v,*m" && c->getParamElementType(0)) {
      b.CreateLoad(c->getParamElementType(0), c->getArgOperand(0), /*isVolatile=*/true);
      c->setCalledOperand(InlineAsm::get(ia->getFunctionType(), ia->getAsmString(), ops,
                                         ia->hasSideEffects(), ia->isAlignStack(),
                                         ia->getDialect(), ia->canThrow()));
    } else if (vmwareBalloonRegisters(c, ia)) {
      c->setCalledOperand(InlineAsm::get(
          ia->getFunctionType(), ia->getAsmString(),
          "={ax},={cx},={dx},={bx},0,1,2,3,~{dirflag},~{fpsr},~{flags}",
          ia->hasSideEffects(), ia->isAlignStack(), ia->getDialect(), ia->canThrow()));
    } else if (stackPair(c, code, ops, true) ||
               (startsThreads(m) &&
                ((flagsOnly(code) && (shape == "=*m" || !StringRef(shape).contains("*m"))) ||
                (irqFlagsCall(c, code) && !StringRef(shape).contains("*m") &&
                 callsOutside(c, code, kinds, operands, outside))))) {
      // Per-thread flag state only: drop the barrier, keep register outputs.
      // The one memory output pushf ; pop may have becomes a plain store.
      // A paravirt call reaches no program code (callsOutside).
      // A value popped from the flags has EFLAGS bit 1, which is always set.
      auto flags = [&](Type *t) -> Value * {
        auto *saved = InlineAsm::get(FunctionType::get(t, false), ia->getAsmString(), "=r", true);
        auto *v = b.CreateCall(saved);
        v->setMetadata("vereda.asm.outside", MDNode::get(m.getContext(), {}));
        return b.CreateOr(v, ConstantInt::get(t, 2));
      };
      if (shape == "=*m") {
        b.CreateStore(flags(c->getParamElementType(0)), c->getArgOperand(0));
        r = PoisonValue::get(ty);
      } else if (StringRef(ops).starts_with("=r") && ty->isIntegerTy() && ty->getIntegerBitWidth() >= 16 &&
                 StringRef(code).starts_with("pushf")) {
        r = flags(ty);
      } else if (ty->isVoidTy())
        r = PoisonValue::get(ty);
      else {
        c->setMetadata("vereda.asm.outside", MDNode::get(m.getContext(), {}));
        c->setCalledOperand(InlineAsm::get(ia->getFunctionType(), ia->getAsmString(), ops,
                                           ia->hasSideEffects(), ia->isAlignStack(),
                                           ia->getDialect(), ia->canThrow()));
      }
    } else if (m.getTargetTriple().isX86() && !StringRef(shape).contains("*m") &&
               is_contained({"bts", "btr", "btc"}, StringRef(code).split(' ').first) &&
               StringRef(code).split(',').second.contains('(')) {
      // A register-indirect bit update without a declared memory operand
      // can already have had its following load folded by the optimizer.
      c->setMetadata("vereda.asm.undeclared.write", MDNode::get(m.getContext(), {}));
    } else if (!StringRef(shape).contains("*m") &&
               callsOutside(c, code, kinds, operands, outside)) {
      auto *ft = FunctionType::get(b.getVoidTy(), ia->getFunctionType()->params(), false);
      Function *&f = unknown[ft];
      if (!f)
        f = Function::Create(ft, GlobalValue::ExternalLinkage, "__vereda_unknown_target", m);
      auto *modelled = b.CreateCall(f, SmallVector<Value *, 8>(c->args()));
      auto *outside = MDNode::get(m.getContext(), {});
      modelled->setMetadata("vereda.asm.outside", outside);
      c->setMetadata("vereda.asm.outside", outside);
      if (ty->isVoidTy())
        r = PoisonValue::get(ty);
      else
        c->setCalledOperand(InlineAsm::get(ia->getFunctionType(), ia->getAsmString(), ops,
                                           ia->hasSideEffects(), ia->isAlignStack(),
                                           ia->getDialect(), ia->canThrow()));
    } else {
      r = lowerKernelAtomic(c, code, shape, ops, bits, byteRegister);
    }
    for (Instruction *i = before ? before->getNextNode() : &c->getParent()->front(); i != c;
         i = i->getNextNode())
      made.insert(i);
    if (!r)
      continue;
    if (!ty->isVoidTy())
      c->replaceAllUsesWith(r);
    c->eraseFromParent();
  }
  return made;
}

// An uninitialised local is one nondet value (plan, section 4.5), as in
// ESBMC. mem2reg would turn each read of it into undef, a new value at
// every use, so each scalar local, each scalar field of a struct local and
// each scalar element of a vector first gets a call to a bodyless
// __VERIFIER_nondet_ function, which the walker reads as one fresh value. A
// call, not freeze poison: InstCombine may replace that by any constant. Each
// call is tagged with the variable it stands for, so that
// dropUninitialisedRecords can remove the assignment of it that mem2reg would
// put in the trace. A local that is no struct or array and never read before
// it is written gets none (writtenBeforeRead).
//
// A local that holds an array, a variable-length array, or a type with no such
// value (i1, bfloat) stays in memory, whose untouched bytes the walker reads
// as one unknown value already. But SROA and InstCombine fold a load from an
// alloca nothing has written to undef, so two reads of one element would
// differ (issue #9). A call to __vereda_uninitialised, which only writes
// through its argument and does not capture it, right after the alloca keeps
// them from folding; the walker treats it as a no-op.
static const char *UninitialisedMD = "vereda.uninitialised";

// Whether scalar local a is only stored to and loaded, each load after a
// store on every path to it: then no read sees it uninitialised and
// nondetLocals leaves it alone. Its nondet value would be dead, and would
// cost a store in the entry block, from which mem2reg walks the whole
// dominator tree, once per local; on btor2c's tasks, tens of thousands of
// locals in one main of thousands of blocks, that was most of IR
// preparation.
static bool writtenBeforeRead(AllocaInst *a, const DominatorTree &dt, Type *ty = nullptr) {
  if (!ty)
    ty = a->getAllocatedType();
  SmallVector<StoreInst *, 2> stores;
  SmallVector<LoadInst *, 4> loads;
  for (User *u : a->users()) {
    if (auto *st = dyn_cast<StoreInst>(u); st && st->getPointerOperand() == a &&
                                           st->isSimple() && st->getValueOperand()->getType() == ty)
      stores.push_back(st);
    else if (auto *ld = dyn_cast<LoadInst>(u); ld && ld->isSimple() && ld->getType() == ty)
      loads.push_back(ld);
    else if (auto *ii = dyn_cast<IntrinsicInst>(u); !ii || !ii->isLifetimeStartOrEnd())
      return false;
  }
  // Whether some store dominates each load, without asking the tree about
  // every pair, which is quadratic for a local written and read all over a
  // function (the state of a switch-based machine). A store in the load's
  // block decides by position; otherwise only another block's store can,
  // and of the store blocks only the outermost matter, which are disjoint
  // ranges of the tree's depth-first numbers.
  DenseMap<const BasicBlock *, StoreInst *> first; // of each block
  for (StoreInst *st : stores)
    if (StoreInst *&f = first[st->getParent()]; !f || st->comesBefore(f))
      f = st;
  dt.updateDFSNumbers();
  SmallVector<std::pair<unsigned, unsigned>, 2> ranges, outermost;
  for (auto &[bb, st] : first)
    if (const DomTreeNode *n = dt.getNode(bb)) // an unreachable store dominates nothing
      ranges.emplace_back(n->getDFSNumIn(), n->getDFSNumOut());
  sort(ranges);
  for (auto &r : ranges)
    if (outermost.empty() || r.first > outermost.back().second)
      outermost.push_back(r);
  return all_of(loads, [&](LoadInst *ld) {
    const DomTreeNode *n = dt.getNode(ld->getParent());
    if (!n) // every store dominates an unreachable load
      return !stores.empty();
    if (StoreInst *st = first.lookup(ld->getParent()); st && st->comesBefore(ld))
      return true;
    auto it = upper_bound(outermost, std::pair(n->getDFSNumIn(), ~0u));
    return it != outermost.begin() && n->getDFSNumIn() != std::prev(it)->first &&
           n->getDFSNumOut() <= std::prev(it)->second;
  });
}

// Whether, on every path, each store to a finds it live (past a
// lifetime.start, with no lifetime.end since) and each load finds it written
// since its latest lifetime.start: promotion then gives each load exactly the
// value it reads. A block-scope local in a loop, ended and started again on
// every iteration, qualifies when each iteration writes it before reading it.
// live says the slot has no marker and is live from the start. With
// arbitrary, a load may also find the slot never written since the function
// was entered, where it reads the one value nondetLocals gives it; never a
// value written in a lifetime that has ended.
static bool liveWhenAccessed(AllocaInst &a, bool live,
                             SmallPtrSetImpl<BasicBlock *> *cuts = nullptr,
                             bool arbitrary = false) {
  // What the slot may be where a block is entered: dead, never written,
  // written in this lifetime, or written in an earlier one.
  enum : uint8_t { Dead = 1, Never = 2, Written = 4, Stale = 8 };
  DenseMap<BasicBlock *, SmallVector<Instruction *, 4>> uses;
  for (User *u : a.users())
    uses[cast<Instruction>(u)->getParent()].push_back(cast<Instruction>(u));
  for (auto &[bb, insts] : uses)
    sort(insts, [](Instruction *x, Instruction *y) { return x->comesBefore(y); });
  // The states only grow, so each block is visited at most four times.
  BasicBlock *entry = &a.getFunction()->getEntryBlock();
  DenseMap<BasicBlock *, uint8_t> in{{entry, live ? Never : Dead | Never}};
  SmallVector<BasicBlock *, 16> work{entry};
  while (!work.empty()) {
    BasicBlock *bb = work.pop_back_val();
    uint8_t s = in.lookup(bb);
    bool ok = true;
    if (auto found = uses.find(bb); found != uses.end())
      for (Instruction *i : found->second) {
        if (auto *ii = dyn_cast<IntrinsicInst>(i)) {
          if (ii->getIntrinsicID() == Intrinsic::lifetime_start)
            s = (s & Never) | (s & (Written | Stale) ? Stale : 0);
          else
            s |= Dead;
        } else if (isa<StoreInst>(i)) {
          ok &= !(s & Dead);
          s = (s & Dead) | Written;
        } else {
          ok &= !(s & (Dead | Stale)) && (arbitrary || s == Written);
        }
      }
    if (!ok) {
      if (!cuts)
        return false;
      cuts->insert(bb);
      continue;
    }
    for (BasicBlock *succ : successors(bb))
      if (uint8_t &old = in[succ]; (old | s) != old) {
        old |= s;
        work.push_back(succ);
      }
  }
  return true;
}

static bool canCheckOverflow(const Instruction &i) {
  auto *op = dyn_cast<BinaryOperator>(&i);
  return op && op->getType()->isIntegerTy() &&
         (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub ||
          op->getOpcode() == Instruction::Mul) &&
         (op->hasNoSignedWrap() || op->hasNoUnsignedWrap()) &&
         !i.hasPoisonGeneratingAttributes() && !i.hasPoisonGeneratingMetadata();
}

// On the private checked graph, promote a bounded number of cells while
// preserving the runtime size. The contents and written bits become
// ordinary loop-carried state. Every access must be in range for the
// actual allocation and reads must follow writes on the selected path.
static void restrictLassoArray(Instruction &a, bool scoped) {
  Function &f = *a.getFunction();
  const DataLayout &dl = f.getDataLayout();
  auto *stack = dyn_cast<AllocaInst>(&a);
  auto *heap = dyn_cast<CallInst>(&a);
  if (stack && (!stack->getAllocatedType()->isIntegerTy() || isa<Constant>(stack->getArraySize()) ||
                !stack->getArraySize()->getType()->isIntegerTy(dl.getIndexSizeInBits(0)) ||
                stack->getAddressSpace() || stack->isUsedWithInAlloca() || stack->isSwiftError()))
    return;
  if (heap && (!recurrentAllocationABI(*heap, false) ||
               dl.getIndexSizeInBits(0) != dl.getPointerSizeInBits() ||
               any_of(heap->args(), [](Value *v) { return isa<UndefValue>(v); })))
    return;
  if (a.hasPoisonGeneratingAnnotations())
    return;
  Type *allocated = stack ? stack->getAllocatedType() : Type::getInt8Ty(f.getContext());
  Align alignment = stack ? stack->getAlign() : Align(16);
  DominatorTree dt(f);
  if (!dt.isReachableFromEntry(a.getParent()))
    return;
  if (!scoped)
    for (BasicBlock *succ : successors(a.getParent()))
      if (isPotentiallyReachable(succ, a.getParent()))
        return;

  // The base can be used directly or spilled once to a private slot.
  SmallVector<Instruction *> bases;
  auto *save = a.hasOneUse() ? dyn_cast<StoreInst>(*a.user_begin()) : nullptr;
  if (save) {
    auto *slot = dyn_cast<AllocaInst>(save->getPointerOperand());
    if (!slot || !slot->isStaticAlloca() || slot->isArrayAllocation() ||
        slot->getAllocatedType() != a.getType() || !save->isSimple() ||
        save->getAlign() > slot->getAlign() || save->hasPoisonGeneratingAnnotations())
      return;
    bool marked = false;
    for (User *u : slot->users()) {
      if (u == save)
        continue;
      if (auto *ii = dyn_cast<IntrinsicInst>(u); ii && ii->isLifetimeStartOrEnd()) {
        marked = true;
        continue;
      }
      auto *base = dyn_cast<LoadInst>(u);
      if (!base || !base->isSimple() || base->getType() != a.getType() ||
          base->getAlign() > slot->getAlign() || base->hasPoisonGeneratingAnnotations() ||
          !dt.dominates(save, base))
        return;
      bases.push_back(base);
    }
    if (!liveWhenAccessed(*slot, !marked))
      return;
  } else {
    bases.push_back(&a);
  }

  SmallVector<ICmpInst *> tests;
  SmallVector<GetElementPtrInst *> indices;
  SmallVector<std::pair<Instruction *, Value *>> direct;
  Type *cell = nullptr;
  auto validAccess = [&](Instruction *op, Align guaranteed) {
    if (op->hasPoisonGeneratingAnnotations())
      return false;
    if (auto *ld = dyn_cast<LoadInst>(op))
      return ld->isSimple() && ld->getType() == cell && ld->getAlign() <= guaranteed;
    auto *st = dyn_cast<StoreInst>(op);
    return st && st->isSimple() && st->getValueOperand()->getType() == cell &&
           !isa<UndefValue>(st->getValueOperand()) && st->getAlign() <= guaranteed;
  };
  for (auto *base : bases) {
    for (User *v : base->users()) {
      if (auto *cmp = dyn_cast<ICmpInst>(v); cmp && cmp->isEquality() &&
          isa<ConstantPointerNull>(cmp->getOperand(1)) && !cmp->hasPoisonGeneratingAnnotations()) {
        tests.push_back(cmp);
        continue;
      }
      auto *gep = dyn_cast<GetElementPtrInst>(v);
      auto *st = dyn_cast<StoreInst>(v);
      if (!gep && !isa<LoadInst>(v) && (!st || st->getPointerOperand() != base))
        return;
      Type *ty = gep ? gep->getSourceElementType()
                     : st ? st->getValueOperand()->getType() : v->getType();
      if (!cell)
        cell = ty;
      if (cell != ty || !cell->isIntegerTy() ||
          !is_contained({8u, 16u, 32u, 64u}, cell->getIntegerBitWidth()))
        return;
      if (!gep) {
        auto *op = cast<Instruction>(v);
        if (!validAccess(op, alignment))
          return;
        direct.emplace_back(op, base);
        continue;
      }
      if (gep->getNumIndices() != 1 || gep->use_empty() ||
          !gep->getOperand(1)->getType()->isIntegerTy(dl.getIndexSizeInBits(0)) ||
          isa<UndefValue>(gep->getOperand(1)) || gep->hasPoisonGeneratingMetadata())
        return;
      // Constant subscripts may retain stronger alignment than the
      // element stride, in particular the base alignment at index zero.
      uint64_t stride = dl.getTypeAllocSize(cell).getFixedValue();
      if (auto *i = dyn_cast<ConstantInt>(gep->getOperand(1));
          i && i->getValue().ult(recurrentArrayLimit))
        stride *= i->getZExtValue();
      Align guaranteed = commonAlignment(alignment, stride);
      for (User *use : gep->users())
        if (!validAccess(cast<Instruction>(use), guaranteed))
          return;
      indices.push_back(gep);
    }
  }
  if (!cell || (allocated != cell && !allocated->isIntegerTy(8)))
    return;

  // Only normalize direct dereferences after validating the entire
  // object. A declined promotion must leave the original graph intact.
  for (auto [op, base] : direct) {
    auto *zero = ConstantInt::get(dl.getIndexType(base->getType()), 0);
    auto *gep = GetElementPtrInst::Create(cell, base, {zero}, "", op->getIterator());
    op->replaceUsesOfWith(base, gep);
    indices.push_back(gep);
  }

  auto cut = [&](Value *bad, Instruction *at) {
    Instruction *stop = SplitBlockAndInsertIfThen(bad, at->getIterator(), true);
    IRBuilder<> b(stop);
    b.CreateCall(f.getParent()->getOrInsertFunction("abort", b.getVoidTy()));
  };
  IRBuilder<> init(&a);
  // On the success path the fresh heap object has no observable
  // identity. Reject calloc overflow before narrowing the byte count.
  bool zeroed = heap && heap->getCalledFunction()->getName() == "calloc";
  Value *size = stack ? stack->getArraySize() : heap->getArgOperand(0);
  if (zeroed) {
    unsigned bits = dl.getPointerSizeInBits();
    auto *wide = init.getIntNTy(2 * bits);
    auto *bytes = init.CreateMul(init.CreateZExt(size, wide),
                                 init.CreateZExt(heap->getArgOperand(1), wide));
    size = init.CreateTrunc(bytes, size->getType());
    auto *max = ConstantInt::get(wide, APInt::getSignedMaxValue(bits).getZExtValue());
    cut(init.CreateICmpUGT(bytes, max), &a);
    init.SetInsertPoint(&a);
  }
  // A byte allocation may end in a partial cell. Count only complete
  // cells, without multiplying an untrusted element count.
  uint64_t units = allocated == cell ? 1 : dl.getTypeAllocSize(cell).getFixedValue();
  Value *length = init.CreateUDiv(size, ConstantInt::get(size->getType(), units));
  auto *zero = ConstantInt::get(size->getType(), 0);
  auto *limit = ConstantInt::get(size->getType(), recurrentArrayLimit);
  cut(init.CreateOr(init.CreateICmpEQ(length, zero), init.CreateICmpUGT(length, limit)), &a);

  IRBuilder<> entry(&*f.getEntryBlock().getFirstInsertionPt());
  // Each activation starts a fresh lifetime, even inside a loop.
  init.SetInsertPoint(&a);
  AllocaInst *values[recurrentArrayLimit], *written[recurrentArrayLimit];
  for (unsigned i = 0; i < recurrentArrayLimit; ++i) {
    values[i] = entry.CreateAlloca(cell);
    written[i] = entry.CreateAlloca(entry.getInt1Ty());
    init.CreateStore(ConstantInt::get(cell, 0), values[i]);
    init.CreateStore(init.getInt1(zeroed), written[i]);
  }
  for (auto *gep : indices) {
    auto *index = gep->getOperand(1);
    IRBuilder<> b(gep);
    cut(b.CreateICmpUGE(index, length), gep);
    for (User *use : make_early_inc_range(gep->users())) {
      auto *op = cast<Instruction>(use);
      b.SetInsertPoint(op);
      auto hit = [&](unsigned i) {
        return b.CreateICmpEQ(index, ConstantInt::get(index->getType(), i));
      };
      if (auto *ld = dyn_cast<LoadInst>(op)) {
        auto read = [&](ArrayRef<AllocaInst *> cells) {
          auto *ty = cells[0]->getAllocatedType();
          Value *result = b.CreateLoad(ty, cells[0]);
          for (unsigned i = 1; i < cells.size(); ++i)
            result = b.CreateSelect(hit(i), b.CreateLoad(ty, cells[i]), result);
          return result;
        };
        ld->replaceAllUsesWith(read(values));
        cut(b.CreateNot(read(written)), ld);
      } else {
        auto *v = cast<StoreInst>(op)->getValueOperand();
        for (unsigned i = 0; i < recurrentArrayLimit; ++i) {
          Value *selected = hit(i);
          b.CreateStore(b.CreateSelect(selected, v, b.CreateLoad(cell, values[i])), values[i]);
          auto *old = b.CreateLoad(b.getInt1Ty(), written[i]);
          b.CreateStore(b.CreateOr(selected, old), written[i]);
        }
      }
      op->eraseFromParent();
    }
    gep->eraseFromParent();
  }
  for (auto *cmp : tests) {
    cmp->replaceAllUsesWith(entry.getInt1(cmp->getPredicate() == ICmpInst::ICMP_NE));
    cmp->eraseFromParent();
  }
  if (save) {
    for (auto *base : bases)
      base->eraseFromParent();
    save->eraseFromParent();
  }
  a.eraseFromParent();
}

// Project a private record array onto the disjoint integers its accesses
// touch. An access at byte row * size + field, however its address is
// computed, is one of element row of that field's column: row may be any sum
// of whole records, field is constant. The original layout determines legal
// alignments. Each column keeps the same length and index, with its own
// initialization and value state.
static void restrictLassoRecords(AllocaInst &a, StructType &record, bool scoped) {
  const auto &dl = a.getDataLayout();
  unsigned bits = dl.getIndexSizeInBits(0);
  if (a.getAddressSpace() || a.isUsedWithInAlloca() || a.isSwiftError() ||
      a.hasPoisonGeneratingAnnotations() || !record.isSized() ||
      record.isScalableTy() || !a.getArraySize()->getType()->isIntegerTy(bits))
    return;
  uint64_t stride = dl.getTypeAllocSize(&record).getFixedValue();
  if (!stride || stride > APInt::getSignedMaxValue(bits).getLimitedValue() / recurrentArrayLimit)
    return;
  struct Address {
    Value *pointer;
    SmallMapVector<Value *, APInt, 4> scaled; // sum of value * scale, plus offset
    APInt offset;
  };
  struct Access {
    Instruction *op;
    Address address;
    APInt row;
    uint64_t field;
  };
  SmallVector<Address> work{{&a, {}, APInt(bits, 0)}};
  SmallVector<GetElementPtrInst *> geps;
  SmallVector<Access> accesses;
  std::map<uint64_t, std::pair<Type *, AllocaInst *>> columns;
  while (!work.empty()) {
    Address address = work.pop_back_val();
    for (User *u : address.pointer->users()) {
      if (auto *gep = dyn_cast<GetElementPtrInst>(u)) {
        Address next = address;
        next.pointer = gep;
        if (gep->getType()->isVectorTy() || gep->hasPoisonGeneratingMetadata() ||
            any_of(gep->indices(), [](Value *v) { return isa<UndefValue>(v); }) ||
            !cast<GEPOperator>(gep)->collectOffset(dl, bits, next.scaled, next.offset) ||
            any_of(next.scaled, [&](auto &term) { return term.second.srem(stride) != 0; }))
          return;
        geps.push_back(gep);
        work.push_back(std::move(next));
        continue;
      }
      if (getLoadStorePointerOperand(u) != address.pointer)
        return;
      Type *ty = getLoadStoreType(u);
      if (!ty->isIntegerTy() || !is_contained({8u, 16u, 32u, 64u}, ty->getIntegerBitWidth()))
        return;
      APInt size(bits, stride), row = address.offset.sdiv(size), field = address.offset.srem(size);
      if (field.isNegative()) { // round down: (s + 1)[-1].x
        --row;
        field += size;
      }
      Align guaranteed = commonAlignment(a.getAlign(), address.offset.getZExtValue());
      if (!address.scaled.empty())
        guaranteed = commonAlignment(guaranteed, stride);
      auto &column = columns[field.getZExtValue()].first;
      if ((column && column != ty) || getLoadStoreAlignment(u) > guaranteed)
        return;
      column = ty;
      accesses.push_back({cast<Instruction>(u), address, row, field.getZExtValue()});
    }
  }
  uint64_t end = 0;
  for (auto &[field, column] : columns) {
    if (field < end)
      return;
    end = field + dl.getTypeStoreSize(column.first).getFixedValue();
  }
  if (columns.empty() || end > stride)
    return;
  for (auto &[field, column] : columns)
    column.second = IRBuilder<>(&a).CreateAlloca(column.first, a.getArraySize());
  for (auto &[op, address, constant, field] : accesses) {
    IRBuilder<> b(op);
    Value *row = b.getInt(constant);
    for (auto &[v, scale] : address.scaled) {
      Value *term = b.CreateSExtOrTrunc(v, row->getType());
      row = b.CreateAdd(row, b.CreateMul(term, b.getInt(scale.sdiv(APInt(bits, stride)))));
    }
    auto &[ty, column] = columns[field];
    op->replaceUsesOfWith(address.pointer, b.CreateGEP(ty, column, row));
    if (auto *ld = dyn_cast<LoadInst>(op))
      ld->setAlignment(Align(1));
    else
      cast<StoreInst>(op)->setAlignment(Align(1));
  }
  for (auto *gep : reverse(geps))
    gep->eraseFromParent();
  a.eraseFromParent();
  for (auto &[field, column] : columns)
    restrictLassoArray(*column.second, scoped);
}

// A saved stack pointer can only be removed if restoring it has no
// observable effect. Require private tokens and a single stack of active
// scopes at every CFG join. Only dynamic allocations can appear inside a
// scope: they must still pass promotion and both recurrent-state audits.
static bool stripLassoStack(Function &f, SmallPtrSetImpl<AllocaInst *> &scoped) {
  SmallVector<IntrinsicInst *> saves, restores;
  for (Instruction &i : instructions(f)) {
    auto *c = dyn_cast<IntrinsicInst>(&i);
    if (!c || (c->getIntrinsicID() != Intrinsic::stacksave &&
               c->getIntrinsicID() != Intrinsic::stackrestore))
      continue;
    if (c->hasOperandBundles() || c->doesNotReturn() || c->hasPoisonGeneratingAnnotations())
      return false;
    (c->getIntrinsicID() == Intrinsic::stacksave ? saves : restores).push_back(c);
  }
  if (saves.empty())
    return restores.empty();

  // Clang spills the token once. Accept direct restores too, but never
  // a token read before its definition, forged, or observed as data.
  DominatorTree dt(f);
  DenseMap<Value *, IntrinsicInst *> tokens;
  SmallVector<Instruction *> spills;
  for (auto *save : saves) {
    tokens[save] = save;
    for (User *u : save->users()) {
      if (auto *ii = dyn_cast<IntrinsicInst>(u);
          ii && ii->getIntrinsicID() == Intrinsic::stackrestore)
        continue;
      auto *st = dyn_cast<StoreInst>(u);
      auto *slot = st ? dyn_cast<AllocaInst>(st->getPointerOperand()) : nullptr;
      if (!slot || !slot->isStaticAlloca() || slot->isArrayAllocation() ||
          slot->getAllocatedType() != save->getType() || !st->isSimple() ||
          st->getAlign() > slot->getAlign() || st->hasPoisonGeneratingAnnotations())
        return false;
      spills.push_back(st);
      for (User *use : slot->users()) {
        if (use == st)
          continue;
        auto *ld = dyn_cast<LoadInst>(use);
        if (!ld || !ld->isSimple() || ld->getType() != save->getType() ||
            ld->getAlign() > slot->getAlign() || ld->hasPoisonGeneratingAnnotations() ||
            !dt.dominates(st, ld) || !all_of(ld->users(), [](User *user) {
              auto *ii = dyn_cast<IntrinsicInst>(user);
              return ii && ii->getIntrinsicID() == Intrinsic::stackrestore;
            }))
          return false;
        tokens[ld] = save;
        spills.push_back(ld);
      }
    }
  }

  DenseMap<BasicBlock *, IntrinsicInst *> incoming{{&f.getEntryBlock(), nullptr}};
  DenseMap<IntrinsicInst *, IntrinsicInst *> parent;
  DenseMap<IntrinsicInst *, SmallVector<AllocaInst *>> locals;
  SmallVector<BasicBlock *> work{&f.getEntryBlock()};
  while (!work.empty()) {
    auto *bb = work.pop_back_val();
    auto *top = incoming.lookup(bb);
    for (Instruction &i : *bb) {
      if (auto *a = dyn_cast<AllocaInst>(&i); a && top) {
        if (isa<Constant>(a->getArraySize()))
          return false;
        locals[top].push_back(a);
      }
      auto *ii = dyn_cast<IntrinsicInst>(&i);
      if (!ii)
        continue;
      if (ii->getIntrinsicID() == Intrinsic::stacksave) {
        parent[ii] = top;
        top = ii;
      } else if (ii->getIntrinsicID() == Intrinsic::stackrestore) {
        if (!top || tokens.lookup(ii->getArgOperand(0)) != top)
          return false;
        top = parent.lookup(top);
      }
    }
    for (auto *succ : successors(bb)) {
      auto [it, fresh] = incoming.try_emplace(succ, top);
      if (fresh)
        work.push_back(succ);
      else if (it->second != top)
        return false;
    }
  }

  // Follow both lifetime states around backedges. Every repeated
  // allocation has to follow a restore, and even a pointer computed
  // before the restore must not be dereferenced once it has expired.
  for (auto *restore : restores)
    if (!tokens.lookup(restore->getArgOperand(0)) || !incoming.contains(restore->getParent()))
      return false;
  for (auto &[save, arrays] : locals)
    for (auto *a : arrays) {
      if (any_of(a->users(), [](User *u) { return !isa<GetElementPtrInst>(u); }))
        return false;
      SmallPtrSet<Instruction *, 16> accesses;
      SmallVector<Value *> pointers{a};
      while (!pointers.empty())
        for (User *u : pointers.pop_back_val()->users()) {
          auto *use = cast<Instruction>(u);
          accesses.insert(use);
          if (isa<GetElementPtrInst>(use))
            pointers.push_back(use);
          else if (!isa<LoadInst, StoreInst>(use))
            return false;
        }
      SmallPtrSet<BasicBlock *, 16> seen[2];
      SmallVector<std::pair<BasicBlock *, bool>> states{{&f.getEntryBlock(), false}};
      while (!states.empty()) {
        auto [bb, live] = states.pop_back_val();
        if (!seen[live].insert(bb).second)
          continue;
        for (Instruction &i : *bb) {
          if (&i == a) {
            if (live)
              return false;
            live = true;
          } else if (auto *ii = dyn_cast<IntrinsicInst>(&i);
                     ii && ii->getIntrinsicID() == Intrinsic::stackrestore &&
                     tokens.lookup(ii->getArgOperand(0)) == save)
            live = false;
          else if (!live && accesses.contains(&i))
            return false;
        }
        for (auto *succ : successors(bb))
          states.emplace_back(succ, live);
      }
      scoped.insert(a);
    }
  for (auto *restore : restores)
    restore->eraseFromParent();
  for (auto *spill : spills)
    spill->eraseFromParent();
  for (auto *save : saves)
    save->eraseFromParent();
  return true;
}

// InstCombine can freeze an index when duplicating its uses. Prove
// that it is already defined before treating the freeze as an identity.
// Follow every incoming PHI edge. By induction over execution, constants
// and fresh integer inputs start defined, and every step, including a
// backedge, preserves that property. The walker still audits operations
// that could cause immediate UB, such as division by zero.
static bool definedLassoInteger(Value *value) {
  SmallPtrSet<Value *, 32> seen;
  SmallVector<Value *> work{value};
  while (!work.empty()) {
    auto *v = work.pop_back_val();
    if (!seen.insert(v).second || isa<ConstantInt>(v))
      continue;
    auto *i = dyn_cast<Instruction>(v);
    if (!i || !i->getType()->isIntegerTy() || isa<LoadInst>(i))
      return false;
    if (auto *c = dyn_cast<CallInst>(i)) {
      auto *fn = c->getCalledFunction();
      if (!fn || !fn->isDeclaration() || !fn->getName().starts_with("__VERIFIER_nondet_") ||
          !c->arg_empty() || c->getType() != fn->getReturnType())
        return false;
      continue;
    }
    if (canCreateUndefOrPoison(cast<Operator>(i)))
      return false;
    append_range(work, i->operands());
  }
  return true;
}

// Keep a symbolic positive divisor through the promotion limit by
// selecting among total constant remainders. No zero or signed overflow
// case can reach a candidate header via this restricted operation.
static void restrictLassoRemainder(BinaryOperator &op) {
  auto *ty = cast<IntegerType>(op.getType());
  IRBuilder<> b(&op);
  Value *n = op.getOperand(1);
  auto *limit = ConstantInt::get(ty, recurrentArrayLimit);
  auto *bad = b.CreateOr(b.CreateICmpEQ(n, ConstantInt::get(ty, 0)), b.CreateICmpUGT(n, limit));
  Instruction *stop = SplitBlockAndInsertIfThen(bad, op.getIterator(), true);
  IRBuilder<> end(stop);
  end.CreateCall(op.getModule()->getOrInsertFunction("abort", b.getVoidTy()));
  b.SetInsertPoint(&op);
  Value *value = ConstantInt::get(ty, 0);
  for (unsigned i = 2; i <= recurrentArrayLimit; ++i) {
    auto *d = ConstantInt::get(ty, i);
    auto *r = b.CreateBinOp(op.getOpcode(), op.getOperand(0), d);
    value = b.CreateSelect(b.CreateICmpEQ(n, d), r, value);
  }
  op.replaceAllUsesWith(value);
  op.eraseFromParent();
}

static bool hasHeapArray(Function &f) {
  return any_of(instructions(f), [](Instruction &i) {
    auto *call = dyn_cast<CallInst>(&i);
    return call && recurrentAllocation(*call);
  });
}

// On the private copy only, end paths before unsupported releases and
// reads without a definition. The remaining prefix and cycle must pass
// both ordinary audits, including initialization.
static void restrictLassoPaths(Module &m, StringRef entry, LassoSearch search) {
  if (auto *value = m.getNamedValue("abort")) {
    auto *f = dyn_cast<Function>(value);
    if (!f || !f->isDeclaration() || !f->arg_empty() || !f->getReturnType()->isVoidTy())
      return;
  }
  for (Function &f : m) {
    if (f.isDeclaration() || f.hasPersonalityFn() ||
        any_of(f, [](BasicBlock &bb) { return bb.hasAddressTaken(); }))
      continue;
    // Exclude releases before promotion. A cycle must remain inside
    // one live allocation, and its address must not escape. Restrict
    // heap promotion to the entry activation, never a repeated callee.
    bool heap = search == LassoSearch::Heap && f.getName() == entry && hasHeapArray(f);
    if (heap) {
      for (BasicBlock &bb : f)
        for (Instruction &i : bb)
          if (auto *c = dyn_cast<CallInst>(&i); c && c->getCalledFunction() &&
              c->getCalledFunction()->isDeclaration() &&
              c->getCalledFunction()->getName() == "free") {
            IRBuilder<> b(c);
            b.CreateCall(m.getOrInsertFunction("abort", b.getVoidTy()));
            changeToUnreachable(c);
            break;
          }
      EliminateUnreachableBlocks(f);
    }
    SmallVector<CallInst *> allocations;
    if (heap)
      for (Instruction &i : instructions(f))
        if (auto *c = dyn_cast<CallInst>(&i); c && recurrentAllocation(*c))
          allocations.push_back(c);
    SmallVector<AllocaInst *> arrays;
    for (Instruction &i : instructions(f))
      if (auto *a = dyn_cast<AllocaInst>(&i); a && !isa<Constant>(a->getArraySize()))
        arrays.push_back(a);
    SmallPtrSet<AllocaInst *, 8> scoped;
    if ((!arrays.empty() || !allocations.empty()) && stripLassoStack(f, scoped)) {
      for (auto *c : allocations)
        restrictLassoArray(*c, false);
      for (auto *a : arrays)
        if (auto *record = dyn_cast<StructType>(a->getAllocatedType()))
          restrictLassoRecords(*a, *record, scoped.contains(a));
        else
          restrictLassoArray(*a, scoped.contains(a));
      SmallVector<BinaryOperator *> remainders;
      for (Instruction &i : instructions(f))
        if ((i.getOpcode() == Instruction::SRem || i.getOpcode() == Instruction::URem) &&
            i.getType()->isIntegerTy() && i.getType()->getIntegerBitWidth() >= 8 &&
            !isa<Constant>(i.getOperand(1)) && !i.hasPoisonGeneratingAnnotations())
          remainders.push_back(cast<BinaryOperator>(&i));
      for (auto *op : remainders)
        restrictLassoRemainder(*op);
    }
    SmallPtrSet<BasicBlock *, 8> cuts;
    DominatorTree dt(f);
    for (Instruction &i : f.getEntryBlock()) {
      auto *a = dyn_cast<AllocaInst>(&i);
      if (!a || a->isArrayAllocation() ||
          (!a->getAllocatedType()->isIntegerTy() && !a->getAllocatedType()->isPointerTy()) ||
          writtenBeforeRead(a, dt))
        continue;
      bool marked = false;
      if (all_of(a->users(), [&](User *u) {
            if (auto *ii = dyn_cast<IntrinsicInst>(u); ii && ii->isLifetimeStartOrEnd()) {
              marked = true;
              return true;
            }
            if (auto *st = dyn_cast<StoreInst>(u))
              return st->getPointerOperand() == a;
            return isa<LoadInst>(u);
          }))
        liveWhenAccessed(*a, !marked, &cuts);
    }
    for (BasicBlock &bb : f) {
      // Clang also emits empty unreachable defaults on cleanup switches.
      if (!cuts.contains(&bb) && !(bb.size() == 1 && isa<UnreachableInst>(bb.getTerminator())))
        continue;
      Instruction *first = &*bb.getFirstNonPHIIt();
      IRBuilder<> b(first);
      b.CreateCall(m.getOrInsertFunction("abort", b.getVoidTy()));
      changeToUnreachable(first);
    }
    if (!cuts.empty())
      EliminateUnreachableBlocks(f);
  }
}

// A nondeterministic dispatch may have a closed execution that never
// invokes a service. Trigger a separate call-restricted walk only after
// the full graph failed its audit. The walk still has to reach a header
// from entry and reproduce its complete state.
static bool hasInputDispatch(Function &f) {
  DominatorTree dt(f);
  LoopInfo loops(dt);
  bool input = false, service = false;
  for (Instruction &i : instructions(f))
    if (auto *c = dyn_cast<CallInst>(&i)) {
      auto *fn = c->getCalledFunction();
      if (fn && fn->isDeclaration() && fn->getName().starts_with("__VERIFIER_nondet_"))
        input |= loops.getLoopFor(c->getParent()) != nullptr;
      else if (!fn || (!fn->isIntrinsic() && !fn->getName().starts_with("__VERIFIER_")))
        service |= c->getParent() != &f.getEntryBlock();
      if (input && service)
        return true;
    }
  return false;
}

// Search a subset of executions on the private lasso copy. Exclude whole
// basic blocks so that argument evaluation (including loads through unknown
// pointers) cannot contribute values to a surviving execution.
static void restrictLassoCalls(Function &entry) {
  Module &m = *entry.getParent();
  if (entry.isDeclaration() || entry.hasPersonalityFn() ||
      any_of(entry, [](BasicBlock &bb) { return bb.hasAddressTaken(); }))
    return;
  // Every execution needs the entry block. Its initialisation calls and
  // all remaining code must still pass the ordinary recurrent-state audit.
  for (BasicBlock &bb : drop_begin(entry)) {
    if (none_of(bb, [](Instruction &inst) {
          auto *call = dyn_cast<CallInst>(&inst);
          if (!call)
            return false;
          Function *f = calledFunction(*call);
          return !f || (!f->isIntrinsic() && !f->getName().starts_with("__VERIFIER_") &&
                        !recurrentEnd(*f, call->arg_size()));
        }))
      continue;
    Instruction *first = &*bb.getFirstNonPHIIt();
    IRBuilder<> b(first);
    b.CreateCall(m.getOrInsertFunction("abort", b.getVoidTy()));
    changeToUnreachable(first);
  }
  EliminateUnreachableBlocks(entry);
  // A cut service may have been the only observer of an aggregate.
  // A lifetime marker alone cannot observe the object or its contents.
  SmallVector<AllocaInst *> unused;
  for (Instruction &i : entry.getEntryBlock()) {
    auto *slot = dyn_cast<AllocaInst>(&i);
    if (!slot || !slot->isStaticAlloca() || slot->isUsedWithInAlloca() ||
        slot->isSwiftError() || slot->hasPoisonGeneratingAnnotations() ||
        !all_of(slot->users(), [](User *u) {
          auto *ii = dyn_cast<IntrinsicInst>(u);
          return ii && ii->isLifetimeStartOrEnd();
        }))
      continue;
    unused.push_back(slot);
  }
  for (auto *slot : unused) {
    for (auto *u : make_early_inc_range(slot->users()))
      cast<Instruction>(u)->eraseFromParent();
    slot->eraseFromParent();
  }
}

// Materialise the promises before any pass can consume them. An overflow
// ends this path; it must never be usable to close a recurrent-state cycle.
static void endOverflowPaths(Module &m) {
  SmallVector<BinaryOperator *> operations;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (canCheckOverflow(i))
        operations.push_back(cast<BinaryOperator>(&i));
  if (!operations.empty())
    m.getOrInsertNamedMetadata("vereda.overflow.paths.ended");
  for (BinaryOperator *op : operations) {
    IRBuilder<> b(op);
    Value *result = nullptr, *overflow = b.getFalse();
    for (bool signedCheck : {true, false}) {
      if (!(signedCheck ? op->hasNoSignedWrap() : op->hasNoUnsignedWrap()))
        continue;
      Intrinsic::ID id;
      switch (op->getOpcode()) {
      case Instruction::Add:
        id = signedCheck ? Intrinsic::sadd_with_overflow : Intrinsic::uadd_with_overflow;
        break;
      case Instruction::Sub:
        id = signedCheck ? Intrinsic::ssub_with_overflow : Intrinsic::usub_with_overflow;
        break;
      default:
        id = signedCheck ? Intrinsic::smul_with_overflow : Intrinsic::umul_with_overflow;
        break;
      }
      Value *pair = b.CreateIntrinsic(id, {op->getType()},
                                     {op->getOperand(0), op->getOperand(1)});
      result = b.CreateExtractValue(pair, 0);
      overflow = b.CreateOr(overflow, b.CreateExtractValue(pair, 1));
    }
    Instruction *stop = SplitBlockAndInsertIfThen(overflow, op->getIterator(), true);
    IRBuilder<> end(stop);
    auto abort = m.getOrInsertFunction("abort", end.getVoidTy());
    end.CreateCall(abort);
    op->replaceAllUsesWith(result);
    op->eraseFromParent();
  }
}

// A checked, nonzero constant step on every back edge is strictly ordered
// (signed or unsigned), so this header state cannot recur. This only rules
// out a lasso candidate; it supplies no termination answer.
static bool checkedProgress(Loop &loop, DominatorTree &dt) {
  BasicBlock *latch = loop.getLoopLatch();
  if (!latch)
    return false;
  for (PHINode &phi : loop.getHeader()->phis()) {
    auto *value = dyn_cast<ExtractValueInst>(phi.getIncomingValueForBlock(latch));
    if (!value || value->getNumIndices() != 1 || *value->idx_begin() != 0)
      continue;
    auto *call = dyn_cast<IntrinsicInst>(value->getAggregateOperand());
    if (!call || !loop.contains(call->getParent()) ||
        !is_contained({Intrinsic::sadd_with_overflow, Intrinsic::uadd_with_overflow,
                       Intrinsic::ssub_with_overflow, Intrinsic::usub_with_overflow},
                      call->getIntrinsicID()) || call->getArgOperand(0) != &phi)
      continue;
    auto *step = dyn_cast<ConstantInt>(call->getArgOperand(1));
    if (!step || step->isZero())
      continue;
    for (User *user : call->users()) {
      auto *flag = dyn_cast<ExtractValueInst>(user);
      if (!flag || flag->getNumIndices() != 1 || *flag->idx_begin() != 1)
        continue;
      for (User *use : flag->users())
        if (auto *br = dyn_cast<CondBrInst>(use);
            br && br->getCondition() == flag &&
            loop.contains(br->getParent()) && dt.dominates(br, latch->getTerminator()) &&
            isa<UnreachableInst>(br->getSuccessor(0)->getTerminator()))
          return true;
    }
  }
  return false;
}

// Prepares the functions the audit admitted with their locals in memory. No
// access is outside a lifetime and no read finds a value from an earlier one,
// so a pass has no use for the markers but to take the value nondetLocals
// gives a local for undefined. A function called from one place then becomes
// part of its caller, which adds no code; the passes can promote more of its
// caller's locals, and drop those that nothing depends on.
static void joinJudgedFunctions(Module &m, const DenseMap<Function *, bool> &audited) {
  for (auto [f, admitted] : audited)
    for (Instruction &i : make_early_inc_range(instructions(f)))
      if (isa<LifetimeIntrinsic>(i))
        i.eraseFromParent();
  for (Function &f : make_early_inc_range(m))
    if (auto *call = audited.contains(&f) && f.hasOneUse() ? dyn_cast<CallInst>(*f.user_begin())
                                                           : nullptr;
        call && calledFunction(*call) == &f) {
      call->setAttributes({}); // promises the audit accepts, not for the body's calls
      InlineFunctionInfo info;
      if (InlineFunction(*call, info, /*MergeAttributes=*/false, /*CalleeAAR=*/nullptr,
                         /*InsertLifetime=*/false).isSuccess())
        f.eraseFromParent(); // its own calls are now the caller's
    }
}

static bool checkedCycleCandidate(Module &m) {
  for (Function &f : m) {
    if (!f.hasFnAttribute("vereda.recurrent.registers"))
      continue;
    DominatorTree dt(f);
    LoopInfo loops(dt);
    for (Loop *loop : loops.getLoopsInPreorder())
      if ((!loop->getParentLoop() || loop->getSubLoops().empty()) &&
          !checkedProgress(*loop, dt))
        return true;
  }
  return false;
}

// Only whole-array initialisers in the entry block. The alloca audit
// checks their position relative to lifetime.start and the loads.
bool recurrentArrayCall(CallInst &c, bool prepared) {
  if (!c.arg_size() || c.hasOperandBundles())
    return false;
  auto *a = dyn_cast<AllocaInst>(c.getArgOperand(0));
  if (!a || (!a->getAllocatedType()->isArrayTy() &&
             !(prepared && a->getAllocatedType()->isStructTy())))
    return false;
  if (c.isLifetimeStartOrEnd())
    return true;
  if (c.getParent() != &a->getFunction()->getEntryBlock())
    return false;
  if (prepared && c.getCalledFunction() &&
      c.getCalledFunction()->getName() == "__vereda_uninitialised")
    return c.arg_size() == 1 && c.getType()->isVoidTy();
  auto *m = dyn_cast<MemIntrinsic>(&c);
  if (!m || m->isVolatile() || m->getDestAlign().valueOrOne() > a->getAlign())
    return false;
  // Clang attaches alignment promises to the pointer operands. Discharge
  // exactly those promises against the objects, keeping all other poison
  // annotations out of the input proof.
  if (!prepared) {
    if (c.hasPoisonGeneratingFlags() || c.hasPoisonGeneratingMetadata() ||
        c.doesNotReturn() || c.getCalledFunction()->doesNotReturn() ||
        c.getAttributes().getRetAttrs().hasAttributes())
      return false;
    for (unsigned i = 0; i < c.arg_size(); ++i) {
      AttributeMask allowed;
      if (c.getArgOperand(i)->getType()->isPointerTy())
        allowed.addAttribute(Attribute::Alignment);
      if (c.getAttributes().getParamAttrs(i).removeAttributes(c.getContext(), allowed)
              .hasAttributes() ||
          c.getCalledFunction()->getAttributes().getParamAlignment(i))
        return false;
    }
  }
  auto *len = dyn_cast<ConstantInt>(m->getLength());
  if (!len || !len->equalsInt(a->getDataLayout().getTypeAllocSize(a->getAllocatedType())))
    return false;
  if (isa<MemSetInst>(m))
    return true;
  auto *copy = dyn_cast<MemCpyInst>(m);
  auto *g = copy ? dyn_cast<GlobalVariable>(copy->getRawSource()) : nullptr;
  return g && g->isConstant() && g->getValueType() == a->getAllocatedType() &&
         g->getAlign().valueOrOne() >= copy->getSourceAlign().valueOrOne() &&
         !g->isThreadLocal() && !g->isExternallyInitialized() && g->hasInitializer() &&
         recurrentIntegerObject(g->getValueType()) && recurrentInitialiser(g->getInitializer());
}

// A SAT cycle needs concrete reachability, unlike the overapproximation
// sufficient for safety. Audit before any operation or promise can be
// weakened or erased. Only initialized, private integer slots may disappear
// during promotion; the walker separately audits the resulting registers.
// A callee with a body is audited as the entry is, and so are its callees;
// audited[g] is false while g is being audited, so recursion is refused. Its
// integer parameters and result may only carry noundef and the extension
// attributes, which no admitted value can break. abort, exit and the libc
// assertion failure end the run where they are called. A function with a C
// library name and that function's type is refused, since InstCombine
// answers a call to it by that name (toascii as x & 127) whatever its body
// does; with another type (a program's own void read(void)) LLVM does not
// take it for the library's, nor emit calls to it. A call that promises
// more than its callee (willreturn, memory effects) is refused too, as a
// pass may delete it.
static bool recurrentRegisterInput(Function &f, DenseMap<Function *, bool> &audited,
                                   const Instruction *&site, const CallInst *&nestedAllocation,
                                   bool checkedArithmetic = false, bool places = false) {
  auto [it, fresh] = audited.try_emplace(&f, false);
  if (!fresh)
    return it->second || recurrentRefuse("recursion");
  site = nullptr;
  bool entry = audited.size() == 1;
  AttributeMask plain;
  plain.addAttribute(Attribute::NoUndef).addAttribute(Attribute::SExt).addAttribute(
      Attribute::ZExt);
  LibFunc lf;
  // A variadic helper that never reads its trailing arguments has
  // ordinary scalar semantics. The audit rejects va_start and va_arg.
  if (!f.isDeclaration() &&
      TargetLibraryInfoImpl(f.getParent()->getTargetTriple()).getLibFunc(f, lf))
    return recurrentRefuse("defined function with a C library name", &f.getEntryBlock().front());
  // The prepared audit refuses a call the walk would answer by name.
  // Refuse it here too, so the search that avoids the call still runs.
  if (!f.isDeclaration() && stringOperation(f.getName()) != StringOperation::None)
    return recurrentRefuse("defined function with a string operation's name",
                           &f.getEntryBlock().front());
  if (f.isDeclaration() || (entry && (f.isVarArg() || !f.arg_empty())) || f.doesNotReturn() ||
      f.hasFnAttribute(Attribute::WillReturn) ||
      f.getMemoryEffects() != MemoryEffects::unknown() ||
      f.getAttributes().getRetAttrs().removeAttributes(f.getContext(), plain).hasAttributes())
    return recurrentRefuse("function signature or attributes");
  for (Argument &a : f.args())
    if ((!a.getType()->isIntegerTy() && !a.getType()->isPointerTy()) ||
        f.getAttributes()
            .getParamAttrs(a.getArgNo())
            .removeAttributes(f.getContext(), plain)
            .hasAttributes())
      return recurrentRefuse("parameter type or attribute", &f.getEntryBlock().front());
  DominatorTree dt(f);
  for (Instruction &inst : instructions(f)) {
    site = &inst;
    if (inst.hasPoisonGeneratingAnnotations() &&
        !recurrentBooleanLoad(inst) &&
        !(isa<GetElementPtrInst>(inst) && !inst.hasPoisonGeneratingMetadata()) &&
        !(isa<MemIntrinsic>(inst) && recurrentArrayCall(cast<CallInst>(inst), false)) &&
        !(checkedArithmetic && canCheckOverflow(inst)))
      return recurrentRefuse(isa<LoadInst>(inst)   ? "load with range or other poison metadata"
                             : isa<CallInst>(inst) ? "call with a poison-generating attribute"
                                                   : "arithmetic that may overflow to poison",
                             &inst);
    auto ends = [](Instruction *i) {
      auto *c = dyn_cast_or_null<CallInst>(i);
      Function *callee = c ? calledFunction(*c) : nullptr;
      return callee && !c->hasOperandBundles() && recurrentEnd(*callee, c->arg_size());
    };
    // unreachable is only what follows a call that ends the run.
    if (ends(&inst) || (isa<UnreachableInst>(inst) && ends(inst.getPrevNode())))
      continue;
    for (Value *v : inst.operands())
      if (isa<Constant>(v) && !isa<ConstantInt, Function>(v) &&
          !isa<GlobalVariable, GEPOperator, ConstantPointerNull>(v))
        return recurrentRefuse(isa<UndefValue>(v) ? "undef or poison operand"
                                                  : "constant that is no integer or address",
                               &inst);
    if (!inst.getType()->isVoidTy() && !inst.getType()->isIntegerTy() &&
        !inst.getType()->isPointerTy() && !ir::recurrentOverflow(&inst))
      return recurrentRefuse("value that is no integer or pointer", &inst);
    switch (inst.getOpcode()) {
    case Instruction::Alloca: {
      auto &a = cast<AllocaInst>(inst);
      // Keep the refusal site for a restricted search on a runtime size.
      auto *count = dyn_cast<ConstantInt>(a.getArraySize());
      if (!count)
        return recurrentRefuse("runtime-sized stack array", &inst);
      if (a.getAllocatedType()->isArrayTy() || a.isArrayAllocation())
        break;
      if (places && a.getParent() == &f.getEntryBlock() && !recurrentSlot(a))
        break; // Checked in memory by recurrentMemory.
      if (a.getParent() != &f.getEntryBlock() || !count->isOne() ||
          (!a.getAllocatedType()->isIntegerTy() && !a.getAllocatedType()->isPointerTy()))
        return recurrentRefuse("local of a struct, float or other type", &inst);
      // An integer local read before it is written holds one arbitrary
      // value, which nondetLocals stores before any pass can read undef.
      // A _Bool's range promise does not hold for that value.
      bool marked = false, arbitrary = a.getAllocatedType()->isIntegerTy() &&
                                       !a.getAllocatedType()->isIntegerTy(1);
      for (User *u : a.users()) {
        if (auto *ld = dyn_cast<LoadInst>(u)) {
          arbitrary &= !ld->hasPoisonGeneratingMetadata();
          if (!ld->isSimple() || ld->getAlign() > a.getAlign() ||
              ld->getType() != a.getAllocatedType())
            return recurrentRefuse("local accessed in another type", &inst);
        } else if (auto *st = dyn_cast<StoreInst>(u)) {
          if (!st->isSimple() || st->getAlign() > a.getAlign() ||
              st->getPointerOperand() != &a ||
              st->getValueOperand()->getType() != a.getAllocatedType())
            return recurrentRefuse("local whose address is stored or accessed in another type", &inst);
        } else if (auto *ii = dyn_cast<IntrinsicInst>(u); ii && ii->isLifetimeStartOrEnd()) {
          marked = true;
        } else {
          return recurrentRefuse("local whose address is taken", &inst);
        }
      }
      // Disjoint branches can each initialise a slot without any single
      // store dominating the load. With markers, even a dominating store
      // may predate the current lifetime, so always check every path.
      if ((marked || !writtenBeforeRead(&a, dt)) &&
          !liveWhenAccessed(a, !marked, nullptr, arbitrary))
        return recurrentRefuse("local read before it is written", &inst);
      break;
    }
    case Instruction::Load:
    case Instruction::Store:
    case Instruction::GetElementPtr:
    case Instruction::ICmp:
      break; // Checked together by recurrentMemory.
    case Instruction::ExtractValue:
      if (!ir::recurrentOverflowField(inst))
        return recurrentRefuse("aggregate value", &inst);
      break;
    case Instruction::Call: {
      auto &c = cast<CallInst>(inst);
      if (!entry && !nestedAllocation && ir::recurrentAllocation(c))
        nestedAllocation = &c;
      if (ir::recurrentOverflow(&c) || ir::recurrentAllocation(c) ||
          recurrentArrayCall(c, false))
        break;
      Function *callee = calledFunction(c);
      if (!callee || c.hasOperandBundles())
        return recurrentRefuse("indirect call", &inst);
      if (!callee->isDeclaration()) {
        if (c.getFunctionType() != callee->getFunctionType() || c.doesNotReturn() ||
            (callee->isVarArg() && any_of(drop_begin(c.args(), callee->arg_size()),
                                         [](Value *v) { return !v->getType()->isIntegerTy(); })) ||
            c.hasFnAttr(Attribute::WillReturn) ||
            c.getMemoryEffects() != MemoryEffects::unknown() ||
            c.getAttributes().getRetAttrs().removeAttributes(c.getContext(), plain).hasAttributes())
          return recurrentRefuse("call type or attributes", &inst);
        for (unsigned i = 0; i < c.arg_size(); ++i)
          if (c.getAttributes()
                  .getParamAttrs(i)
                  .removeAttributes(c.getContext(), plain)
                  .hasAttributes())
            return recurrentRefuse("call type or attributes", &inst);
        if (!recurrentRegisterInput(*callee, audited, site, nestedAllocation, checkedArithmetic,
                                    places))
          return false;
        break;
      }
      if (c.isLifetimeStartOrEnd()) {
        if (!isa<AllocaInst>(c.getArgOperand(0)))
          return recurrentRefuse("lifetime marker", &inst);
        break;
      }
      // A matching ABI extension of a narrow nondeterministic return
      // leaves every value of its IR width available. Reject other promises.
      AttributeSet returns = callee->getAttributes().getRetAttrs();
      AttributeMask extensions;
      extensions.addAttribute(Attribute::ZExt).addAttribute(Attribute::SExt);
      if (returns != c.getAttributes().getRetAttrs() ||
          returns.removeAttributes(c.getContext(), extensions).hasAttributes())
        return recurrentRefuse("external call", &inst);
      for (unsigned i = 0; i < callee->arg_size(); ++i)
        if (callee->getAttributes().getParamAttrs(i).hasAttributes())
          return recurrentRefuse("external call", &inst);
      if (!ir::recurrentBuiltin(c, *callee))
        return recurrentRefuse("external call", &inst);
      break;
    }
    default:
      if (!ir::recurrentOpcode(inst))
        return recurrentRefuse("operation", &inst);
    }
  }
  return audited[&f] = true;
}

// loop-simplify turns a loop with several back edges, one of which keeps a
// header phi as it is (a `continue`), into nested loops. Keep all
// backedges at the same recurrent header by joining the back
// edges in one latch first, as loop-simplify does when it does not nest.
static void joinLatches(Function &f) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  for (Loop *l : li.getLoopsInPreorder()) {
    SmallVector<BasicBlock *, 4> latches;
    l->getLoopLatches(latches);
    if (latches.size() < 2)
      continue;
    MDNode *id = l->getLoopID();
    DebugLoc loc = latches.front()->getTerminator()->getDebugLoc();
    BasicBlock *latch = SplitBlockPredecessors(l->getHeader(), latches, ".latch");
    latch->getTerminator()->setDebugLoc(loc);
    latch->getTerminator()->setMetadata(LLVMContext::MD_loop, id);
    for (BasicBlock *b : latches)
      b->getTerminator()->setMetadata(LLVMContext::MD_loop, nullptr);
  }
}

// The types the encoder gives a value of their own: not bfloat or
// ppc_fp128, which a local only stores and loads as bits.
static bool scalar(const Type *ty) {
  return (ty->isIntegerTy() && !ty->isIntegerTy(1)) || ty->isPointerTy() || ty->isHalfTy() ||
         ty->isFloatTy() || ty->isDoubleTy() || ty->isX86_FP80Ty() || ty->isFP128Ty();
}

// The type of local a: that of its accesses where it is an array of bytes, as
// rustc declares every local, and each access covers it whole in one scalar
// type. Others keep the bytes: nondetLocals marks those no scalar covers.
static Type *localType(const AllocaInst &a) {
  auto *bytes = dyn_cast<ArrayType>(a.getAllocatedType());
  if (!bytes || !bytes->getElementType()->isIntegerTy(8))
    return a.getAllocatedType();
  const DataLayout &dl = a.getDataLayout();
  Type *ty = nullptr;
  for (const User *u : a.users()) {
    if (auto *ii = dyn_cast<IntrinsicInst>(u); ii && ii->isLifetimeStartOrEnd())
      continue;
    if (!isa<LoadInst, StoreInst>(u) || getLoadStorePointerOperand(u) != &a ||
        (ty && ty != getLoadStoreType(u)))
      return bytes;
    ty = getLoadStoreType(u);
  }
  return ty && scalar(ty) && dl.typeSizeEqualsStoreSize(ty) &&
                 dl.getTypeStoreSize(ty) == dl.getTypeStoreSize(bytes)
             ? ty
             : bytes;
}

static SmallVector<WeakVH, 16> nondetLocals(Module &m, bool uninitCheck) {
  SmallVector<WeakVH, 16> generated;
  DenseMap<Type *, FunctionCallee> nondet;
  Function *opaque = cast<Function>(
      m.getOrInsertFunction("__vereda_uninitialised",
                            FunctionType::get(Type::getVoidTy(m.getContext()),
                                              {PointerType::getUnqual(m.getContext())}, false))
          .getCallee());
  opaque->setMemoryEffects(MemoryEffects::argMemOnly(ModRefInfo::Mod));
  opaque->addParamAttr(0, Attribute::getWithCaptureInfo(m.getContext(), CaptureInfo::none()));
  auto markUninitialised = [&](IRBuilder<> &b, AllocaInst *a) { b.CreateCall(opaque, {a}); };
  // A vector whose elements lie in memory as those of an array do, and are
  // scalars: each gets a value.
  auto scalars = [&](Type *ty) -> FixedVectorType * {
    auto *vec = dyn_cast<FixedVectorType>(ty);
    if (!vec || !scalar(vec->getElementType()))
      return nullptr;
    const DataLayout &dl = m.getDataLayout();
    return dl.getTypeSizeInBits(vec->getElementType()) ==
                   dl.getTypeAllocSizeInBits(vec->getElementType())
               ? vec
               : nullptr;
  };
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    // Decided before anything is inserted, which would make each dominance
    // query within the entry block renumber it.
    DominatorTree dt(f);
    SmallVector<AllocaInst *, 8> locals;
    for (Instruction &inst : instructions(f))
      if (auto *a = dyn_cast<AllocaInst>(&inst))
        if (Type *ty = localType(*a); !a->isStaticAlloca() || a->isArrayAllocation() ||
                                      ty->isAggregateType() || !writtenBeforeRead(a, dt, ty))
          locals.push_back(a);
    for (AllocaInst *a : locals) {
      IRBuilder<> b(a->getNextNode());
      b.SetCurrentDebugLocation(DebugLoc()); // no source line: not a store to show
      if (uninitCheck || !a->isStaticAlloca()) {
        markUninitialised(b, a);
        continue;
      }
      // Whether the local holds bytes that leaves gives no value: an array
      // with elements (a flexible or zero-length array member holds no bytes
      // to read), or a type such as i1 or bfloat.
      std::function<bool(Type *)> hasOpaque = [&](Type *ty) {
        if (auto *st = dyn_cast<StructType>(ty))
          return any_of(st->elements(), hasOpaque);
        if (auto *at = dyn_cast<ArrayType>(ty))
          return at->getNumElements() > 0;
        return !scalar(ty) && !scalars(ty);
      };
      Type *local = a->isArrayAllocation() ? a->getAllocatedType() : localType(*a);
      if (a->isArrayAllocation() || hasOpaque(local))
        markUninitialised(b, a);
      TinyPtrVector<DbgVariableRecord *> declares = findDVRDeclares(a);
      MDNode *variable = declares.empty() ? nullptr : declares.front()->getVariable();
      // The scalar leaves of the local, with their index paths.
      std::function<void(Type *, SmallVector<Value *, 4> &)> leaves =
          [&](Type *ty, SmallVector<Value *, 4> &path) {
            if (auto *st = dyn_cast<StructType>(ty)) {
              for (unsigned i = 0; i < st->getNumElements(); ++i) {
                path.push_back(b.getInt32(i));
                leaves(st->getElementType(i), path);
                path.pop_back();
              }
              return;
            }
            if (auto *vec = scalars(ty)) {
              for (unsigned i = 0; i < vec->getNumElements(); ++i) {
                path.push_back(b.getInt32(i));
                leaves(vec->getElementType(), path);
                path.pop_back();
              }
              return;
            }
            if (!scalar(ty))
              return;
            FunctionCallee &fn = nondet[ty];
            if (!fn) {
              std::string name;
              raw_string_ostream(name) << "__VERIFIER_nondet_uninitialised." << *ty;
              fn = m.getOrInsertFunction(name, FunctionType::get(ty, false));
            }
            Value *at = path.size() == 1 ? a : b.CreateInBoundsGEP(local, a, path);
            CallInst *value = b.CreateCall(fn);
            generated.emplace_back(value);
            if (variable)
              value->setMetadata(UninitialisedMD, MDNode::get(m.getContext(), {variable}));
            b.CreateStore(value, at);
          };
      SmallVector<Value *, 4> path{b.getInt32(0)};
      leaves(local, path);
    }
  }
  return generated;
}

// Removes the debug records that assign a local its own uninitialised value
// when nothing reads that value (its only users are the stores nondetLocals
// made, into the local itself): the local is written before it is read, and
// ESBMC shows no declaration for it. When the value is read, copied into
// another variable included, its record stays, as ESBMC shows that
// declaration with its value.
static void dropUninitialisedRecords(Module &m) {
  for (Function &f : m)
    for (Instruction &inst : instructions(f))
      for (DbgVariableRecord &rec : make_early_inc_range(filterDbgVars(inst.getDbgRecordRange())))
        if (rec.getNumVariableLocationOps() == 1)
          if (auto *c = dyn_cast_or_null<CallInst>(rec.getVariableLocationOp(0)))
            if (MDNode *md = c->getMetadata(UninitialisedMD))
              if (all_of(c->users(),
                         [&](User *u) {
                           auto *st = dyn_cast<StoreInst>(u);
                           return st && !st->getDebugLoc() &&
                                  isa<AllocaInst>(st->getPointerOperand()->stripInBoundsOffsets());
                         }) &&
                  md->getOperand(0) == rec.getVariable())
                rec.eraseFromParent();
}

// A cleanup block can merge both a destination tag and a return pointer.
// A pointer used only on outgoing PHI edges is dead on every other edge.
// Exclude such inputs before the walker builds a pointer choice, otherwise
// even an unused uninitialised arm can feed address recovery and bounds
// checks. Keep the producers, the control flow and all debug uses intact.
static void pruneUnusedPointerInputs(Function &f) {
  for (BasicBlock &bb : f) {
    auto *sw = dyn_cast<SwitchInst>(bb.getTerminator());
    auto *br = dyn_cast<CondBrInst>(bb.getTerminator());
    if (!sw && !br)
      continue;
    auto *tag = dyn_cast<PHINode>(sw ? sw->getCondition() : br->getCondition());
    if (!tag || tag->getParent() != &bb ||
        none_of(bb.phis(), [](PHINode &p) { return p.getType()->isPointerTy(); }))
      continue;

    // Match PHIs by predecessor, independent of incoming operand order.
    // A nonconstant tag (including poison or undef) proves no destination.
    DenseMap<ConstantInt *, BasicBlock *> cases;
    if (sw)
      for (auto c : sw->cases())
        cases[c.getCaseValue()] = c.getCaseSuccessor();
    DenseMap<BasicBlock *, BasicBlock *> destinations;
    for (unsigned i = 0; i < tag->getNumIncomingValues(); ++i)
      if (auto *k = dyn_cast<ConstantInt>(tag->getIncomingValue(i))) {
        auto *dest = sw ? cases.lookup(k) : br->getSuccessor(k->isZero());
        destinations[tag->getIncomingBlock(i)] = dest ? dest : sw->getDefaultDest();
      }
    if (destinations.empty())
      continue;

    for (PHINode &phi : bb.phis()) {
      if (!phi.getType()->isPointerTy() || phi.use_empty() || phi.isUsedByMetadata())
        continue;
      SmallPtrSet<BasicBlock *, 4> used;
      for (Use &use : phi.uses()) {
        auto *next = dyn_cast<PHINode>(use.getUser());
        // A use from another predecessor may read this value later,
        // including after a trip around a loop.
        if (!next || next->getIncomingBlock(use) != &bb) {
          used.clear();
          break;
        }
        used.insert(next->getParent());
      }
      if (used.empty())
        continue;
      for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i) {
        auto *dest = destinations.lookup(phi.getIncomingBlock(i));
        if (dest && !used.contains(dest))
          phi.setIncomingValue(i, Constant::getNullValue(phi.getType()));
      }
    }
  }
}

// Optimisation can prove a scalar fully initialised after its initial choice
// was inserted. Only discard our own surviving, unobserved choices: a source
// definition of the same reserved name may still have effects. Pointer choices
// can materialise layout constraints, so this cleanup is integer-only.
static void dropUnusedNondetLocals(ArrayRef<WeakVH> generated) {
  for (const WeakVH &value : generated) {
    auto *call = dyn_cast_or_null<CallInst>(static_cast<Value *>(value));
    if (!call || !call->getType()->isIntegerTy() || !call->use_empty() ||
        call->getDebugLoc() || call->hasOperandBundles())
      continue;
    Function *callee = calledFunction(*call);
    if (!callee || !callee->getName().starts_with("__VERIFIER_nondet_uninitialised.") ||
        !callee->isDeclaration() || callee->isVarArg() ||
        !callee->arg_empty() || callee->getFunctionType() != call->getFunctionType() ||
        callee->getCallingConv() != CallingConv::C ||
        call->getCallingConv() != CallingConv::C || call->doesNotReturn())
      continue;
    SmallVector<DbgVariableRecord *, 2> debugUsers;
    findDbgUsers(call, debugUsers);
    if (debugUsers.empty())
      call->eraseFromParent();
  }
}

// The models of models/signal.c that may run a handler.
static bool sendsSignal(StringRef n) {
  return is_contained<StringRef>({"__vereda_raise", "__vereda_kill", "__vereda_kill_forked",
                                  "__vereda_pthread_kill", "__vereda_signal_abort"},
                                 n);
}

// setjmp and longjmp become ordinary control flow (#11), as ESBMC's
// lower_longjmp does. Globals hold a jump in flight: pending, the value
// setjmp is to return and a token naming the setjmp's frame and call site.
// A setjmp takes a token from a counter the first time its frame runs it,
// keeps it in a slot of the frame, stores it in its jmp_buf and returns 0
// into a block of its own, its resume block. A longjmp loads the token from
// its jmp_buf, sets the value (1 for 0, C11 7.13.2.1p4) and pending, and
// goes to a dispatch; so does each call that may longjmp when it returns
// with pending set. The dispatch compares the token with the slot of each
// setjmp of its function: a match clears pending and goes back to that
// setjmp's resume block with the value, a loop the walker bounds like any
// other. No match calls __vereda_longjmp_unmatched and returns, for the
// caller to dispatch in turn; in the outermost frame the walker checks it as
// a longjmp to a setjmp no longer active, undefined behaviour by
// 7.13.2.1p2, as ESBMC does.
//
// The jump leaves the blocks entered since the setjmp, and so ends their
// locals (C17 6.2.4p6), but skips the markers that say so. Where the resume
// block starts, a local whose block, by the debug information, does not
// enclose the setjmp ends: without a jump it is not alive there anyway. So
// do the variable-length arrays made since, as the jump goes back to before
// their declaration (6.2.4p7), by a llvm.stackrestore. The locals of the
// functions the jump leaves end where the dispatch returns from them.
//
// This runs before mem2reg, which gives each local that is not volatile
// the value it had at the longjmp when the jump arrives. 7.13.2.1p3 makes
// those changed since the setjmp indeterminate; the value they had is the
// one a program compiled at -O0 sees, and sv-benchmarks' longjmp tasks
// expect it (42-poison-reduced_true).
static void lowerLongjmp(Module &m, bool checkTargets, StringRef entry) {
  if (none_of(m, [](Function &f) { return isSetjmp(f.getName()) || isLongjmp(f.getName()); }))
    return;
  lowerCalls(m, checkTargets, entry); // a longjmp through a pointer becomes a direct call
  auto callee = [](Instruction &inst) -> Function * {
    auto *c = dyn_cast<CallInst>(&inst);
    return c ? calledFunction(*c) : nullptr;
  };
  // The setjmps and longjmps this pass can lower; any other is left to the
  // walker, which refuses it when reached.
  auto lowerable = [&](Instruction &inst, bool (*is)(StringRef)) {
    Function *f = callee(inst);
    if (!f || !f->isDeclaration() || !is(f->getName()))
      return false;
    auto &c = cast<CallInst>(inst);
    return c.arg_size() >= 1 + (is == isLongjmp) && c.getArgOperand(0)->getType()->isPointerTy() &&
           (is == isSetjmp ? c.use_empty() || c.getType()->isIntegerTy()
                           : c.getArgOperand(1)->getType()->isIntegerTy());
  };
  // The functions that may longjmp out of a call to them.
  DenseSet<Function *> jumps;
  auto mayJump = [&](Instruction &inst) {
    Function *g = callee(inst);
    return lowerable(inst, isLongjmp) || (g && jumps.contains(g));
  };
  for (bool changed = true; changed;) {
    changed = false;
    for (Function &f : m)
      if (!jumps.contains(&f) && any_of(instructions(f), mayJump)) {
        jumps.insert(&f);
        changed = true;
      }
  }

  // A signal handler that longjmps leaves the model that runs it, not a call
  // the code below knows, so it is refused where the model returns.
  SmallVector<CallInst *, 4> signals;
  for (Function &f : m)
    for (Instruction &inst : instructions(f))
      if (Function *g = callee(inst); g && sendsSignal(g->getName()))
        signals.push_back(cast<CallInst>(&inst));

  LLVMContext &ctx = m.getContext();
  Type *i8 = Type::getInt8Ty(ctx), *i32 = Type::getInt32Ty(ctx), *i64 = Type::getInt64Ty(ctx);
  auto global = [&](Type *ty, StringRef name) {
    return new GlobalVariable(m, ty, false, GlobalValue::InternalLinkage,
                              Constant::getNullValue(ty), name);
  };
  GlobalVariable *pending = global(i8, "__vereda_longjmp_pending"),
                 *value = global(i32, "__vereda_longjmp_value"),
                 *token = global(i64, "__vereda_longjmp_token"),
                 *counter = global(i64, "__vereda_setjmp_count");
  FunctionType *voidFn = FunctionType::get(Type::getVoidTy(ctx), false);
  FunctionCallee unmatched = m.getOrInsertFunction("__vereda_longjmp_unmatched", voidFn),
                 unsupported = m.getOrInsertFunction("__vereda_longjmp_unsupported", voidFn);
  for (CallInst *c : signals) {
    IRBuilder<> b(c->getNextNode());
    b.SetCurrentDebugLocation(c->getDebugLoc());
    b.CreateCall(m.getOrInsertFunction("__vereda_signal_left", b.getVoidTy(), i8),
                 {b.CreateLoad(i8, pending)});
  }

  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    SmallVector<CallInst *, 4> setjmps, points;
    for (Instruction &inst : instructions(f)) {
      if (lowerable(inst, isSetjmp))
        setjmps.push_back(cast<CallInst>(&inst));
      else if (mayJump(inst))
        points.push_back(cast<CallInst>(&inst));
    }

    struct Site {
      AllocaInst *slot;
      BasicBlock *resume;
      PHINode *result;
    };
    SmallVector<Site, 2> sites;
    BasicBlock &entry = f.getEntryBlock();
    // The slots are zeroed in a block of the static allocas alone, which
    // mem2reg still promotes.
    if (!setjmps.empty()) {
      Instruction *first = &*find_if(entry, [](Instruction &i) { return !isa<AllocaInst>(i); });
      for (Instruction &i : make_early_inc_range(make_range(first->getIterator(), entry.end())))
        if (auto *a = dyn_cast<AllocaInst>(&i); a && isa<Constant>(a->getArraySize()))
          a->moveBefore(first->getIterator());
      entry.splitBasicBlock(first);
    }
    // The locals whose life clang marks, with their blocks. Without its
    // markers a local would not start again where its block is entered again.
    SmallVector<std::pair<AllocaInst *, const DILocalScope *>, 8> scoped;
    bool dynamic = false;
    if (!setjmps.empty())
      for (Instruction &i : instructions(f))
        if (auto *a = dyn_cast<AllocaInst>(&i)) {
          dynamic |= !a->isStaticAlloca();
          auto declares = findDVRDeclares(a);
          if (!declares.empty() &&
              any_of(a->users(), [](User *u) { return isa<LifetimeIntrinsic>(u); }))
            scoped.emplace_back(
                a, declares.front()->getVariable()->getScope()->getNonLexicalBlockFileScope());
        }
    auto encloses = [](const DILocalScope *block, const DebugLoc &at) {
      const DIScope *s = at ? at->getScope() : block;
      while (s && s != block)
        s = s->getScope();
      return s != nullptr;
    };
    DebugLoc loopLoc = setjmps.empty() ? DebugLoc() : setjmps.front()->getDebugLoc();
    for (CallInst *c : setjmps) {
      IRBuilder<> b(entry.getTerminator());
      AllocaInst *slot = b.CreateAlloca(i64);
      b.CreateStore(b.getInt64(0), slot);
      AllocaInst *stack = nullptr;
      if (dynamic) {
        stack = b.CreateAlloca(b.getPtrTy());
        b.CreateStore(ConstantPointerNull::get(b.getPtrTy()), stack);
      }
      b.SetInsertPoint(c);
      if (stack)
        b.CreateStore(b.CreateStackSave(), stack);
      Value *next = b.CreateAdd(b.CreateLoad(i64, counter), b.getInt64(1));
      Value *old = b.CreateLoad(i64, slot);
      Value *n = b.CreateSelect(b.CreateIsNull(old), next, old);
      b.CreateStore(next, counter);
      b.CreateAlignedStore(n, c->getArgOperand(0), Align(1));
      b.CreateStore(n, slot);
      BasicBlock *from = c->getParent(), *resume = from->splitBasicBlock(c, "setjmp.resume");
      from->getTerminator()->setDebugLoc(c->getDebugLoc()); // the jump-back loop's location
      PHINode *result = nullptr;
      if (!c->use_empty()) {
        result = PHINode::Create(c->getType(), 0, "setjmp", resume->begin());
        result->addIncoming(ConstantInt::get(c->getType(), 0), from);
        c->replaceAllUsesWith(result);
      }
      b.SetInsertPoint(c);
      for (auto [a, scope] : scoped)
        if (!encloses(scope, c->getDebugLoc()))
          b.CreateLifetimeEnd(a);
      if (stack)
        b.CreateStackRestore(b.CreateLoad(b.getPtrTy(), stack));
      c->eraseFromParent();
      sites.push_back({slot, resume, result});
    }

    // When each resume block dominates every jump, a jump goes straight
    // back to it, making a loop with the resume block as its head. Else all
    // go through restart, between the allocas and the rest of the function,
    // which switches to the resume block: those loops' head is restart,
    // which dominates every block. Mixing the two would let restart skip
    // the head of a direct jump's loop. The loops are irreducible after all
    // when restart enters a loop at a resume block; fixIrreducible makes
    // them loops again.
    DominatorTree dt(f);
    bool direct = all_of(points, [&](CallInst *p) {
      return all_of(sites, [&](Site &s) { return dt.dominates(s.resume, p->getParent()); });
    });
    PHINode *target = nullptr; // in restart, the site a jump resumes, from 1
    if (!direct) {
      BasicBlock *restart = entry.splitBasicBlock(entry.getTerminator(), "longjmp.restart");
      BasicBlock *rest = restart->getUniqueSuccessor();
      restart->getTerminator()->eraseFromParent();
      IRBuilder<> b(restart);
      b.SetCurrentDebugLocation(loopLoc);
      target = b.CreatePHI(i32, 0);
      target->addIncoming(b.getInt32(0), &entry);
      Value *resumed = b.CreateLoad(i32, value);
      for (Site &s : sites)
        if (s.result)
          s.result->addIncoming(b.CreateSExtOrTrunc(resumed, s.result->getType()), restart);
      SwitchInst *sw = b.CreateSwitch(target, rest, sites.size());
      for (auto [i, s] : enumerate(sites))
        sw->addCase(b.getInt32(i + 1), s.resume);
    }

    for (CallInst *p : points) {
      BasicBlock *from = p->getParent();
      BasicBlock *dispatch = BasicBlock::Create(ctx, "longjmp.dispatch", &f);
      IRBuilder<> b(p); // the dispatch's checks and calls get p's location
      bool longjmp = lowerable(*p, isLongjmp);
      if (longjmp) {
        Value *v = b.CreateSExtOrTrunc(p->getArgOperand(1), i32);
        b.CreateStore(b.CreateAlignedLoad(i64, p->getArgOperand(0), Align(1)), token);
        b.CreateStore(b.CreateSelect(b.CreateIsNull(v), b.getInt32(1), v), value);
        b.CreateStore(b.getInt8(1), pending);
      }
      // After a longjmp, the block left holds the call itself, now dead.
      BasicBlock *next = from->splitBasicBlock(longjmp ? p : p->getNextNode());
      from->getTerminator()->eraseFromParent();
      b.SetInsertPoint(from);
      if (longjmp)
        b.CreateBr(dispatch);
      else
        b.CreateCondBr(b.CreateIsNotNull(b.CreateLoad(i8, pending)), dispatch, next);
      b.SetInsertPoint(dispatch);
      Value *n = b.CreateLoad(i64, token);
      for (auto [i, s] : enumerate(sites)) {
        Value *slot = b.CreateLoad(i64, s.slot);
        BasicBlock *hit = BasicBlock::Create(ctx, "longjmp.hit", &f),
                   *miss = BasicBlock::Create(ctx, "longjmp.miss", &f);
        b.CreateCondBr(b.CreateAnd(b.CreateIsNotNull(slot), b.CreateICmpEQ(n, slot)), hit, miss);
        b.SetInsertPoint(hit);
        b.CreateStore(b.getInt8(0), pending);
        if (direct) {
          if (s.result)
            s.result->addIncoming(b.CreateSExtOrTrunc(b.CreateLoad(i32, value), s.result->getType()),
                                  hit);
          b.CreateBr(s.resume);
        } else {
          b.CreateBr(target->getParent());
          target->addIncoming(b.getInt32(i + 1), hit);
        }
        b.SetInsertPoint(miss);
      }
      b.CreateCall(unmatched);
      if (f.getReturnType()->isVoidTy())
        b.CreateRetVoid();
      else
        b.CreateRet(PoisonValue::get(f.getReturnType()));
    }

    // Through restart, a jump skips the code before its setjmp, which may
    // define a value used after it (a VLA's address). Such a function only
    // calls __vereda_longjmp_unsupported, which gives UNKNOWN when reached.
    if (target && verifyFunction(f)) {
      DISubprogram *sp = f.getSubprogram();
      f.dropAllReferences();
      f.setSubprogram(sp);
      IRBuilder<> b(BasicBlock::Create(ctx, "", &f));
      b.SetCurrentDebugLocation(loopLoc);
      b.CreateCall(unsupported);
      b.CreateUnreachable();
    }
  }
}

// A mustprogress that LLVM inferred from willreturn (inferAttributesFromOthers)
// is no assumption that removed a loop. On a declaration there is no body
// to have lost one, and a caller's loop is never deleted for its callee's
// attribute. On a definition this holds for Rust only: rustc never states
// mustprogress, as a Rust loop may run forever, so willreturn there was
// itself inferred from a body without loops whose calls all return, where a
// C++ function can owe willreturn to a stated mustprogress. The optimised
// Rust standard library carries both attributes on such functions and on
// the C library functions it declares. They are stripped with the others.
static bool inferredMustProgress(const Function &f) {
  if (!f.hasFnAttribute(Attribute::WillReturn))
    return false;
  if (f.isDeclaration())
    return true;
  // Linking renames a local symbol that clashes by adding a .N suffix.
  char *rust = llvm::rustDemangle(f.getName().split('.').first);
  bool isRust = rust != nullptr;
  std::free(rust);
  return isRust;
}

// -fno-finite-loops should have kept these out; any left would let LoopInfo
// and SCEV assume termination.
static bool hasMustProgress(const Module &m) {
  for (const Function &f : m) {
    if (f.hasFnAttribute(Attribute::MustProgress) && !inferredMustProgress(f))
      return true;
    for (const Instruction &inst : instructions(f))
      if (MDNode *loopMD = inst.getMetadata(LLVMContext::MD_loop))
        for (const MDOperand &op : loopMD->operands())
          if (auto *node = dyn_cast<MDNode>(op))
            if (node->getNumOperands() > 0)
              if (auto *str = dyn_cast<MDString>(node->getOperand(0)))
                if (str->getString() == "llvm.loop.mustprogress")
                  return true;
  }
  return false;
}

// Irreducible control flow, a goto into a loop as the reducer-made SV-COMP
// tasks have (#176), becomes natural loops: FixIrreducible routes every way
// into an irreducible cycle, and every edge back to the block it takes as
// the cycle's header, through a new block, irr.guard, that branches to the
// entry taken. The walker unrolls the cycle as a loop headed there, once
// per pass through irr.guard: ESBMC's count of the backward goto, or one
// more on some paths when the pass takes another block than the goto's
// target as the cycle's header. Its branches carry no location, so no
// branching waypoint or trace step comes from them. The loop's location,
// unless its latches already agree on one, is that of a jump back to
// irr.guard; it goes in loop metadata, which loop-simplify also gives the
// preheader it makes. The pass takes only branches, so a switch of such a
// function becomes branches first; one with another terminator
// (indirectbr) is left for the walker to refuse.
static void fixIrreducible(Module &m) {
  FunctionAnalysisManager fam;
  PassBuilder().registerFunctionAnalyses(fam);
  auto reducible = [](Cycle *top) {
    return all_of(depth_first(top), [](Cycle *c) { return c->isReducible(); });
  };
  for (Function &f : m) {
    if (f.isDeclaration() || all_of(fam.getResult<CycleAnalysis>(f).toplevel_cycles(), reducible))
      continue;
    fam.invalidate(f, LowerSwitchPass().run(f, fam));
    if (!hasOnlySimpleTerminator(f))
      continue;
    fam.invalidate(f, FixIrreduciblePass().run(f, fam));
    for (Loop *l : fam.getResult<LoopAnalysis>(f).getLoopsInPreorder()) {
      SmallVector<BasicBlock *, 4> latches;
      l->getLoopLatches(latches);
      auto back =
          find_if(latches, [](BasicBlock *b) { return bool(b->getTerminator()->getDebugLoc()); });
      if (!l->getHeader()->getName().starts_with("irr.guard") || l->getLoopID() ||
          back == latches.end())
        continue;
      MDNode *id = MDNode::getDistinct(
          m.getContext(), {nullptr, (*back)->getTerminator()->getDebugLoc().get()});
      id->replaceOperandWith(0, id);
      for (BasicBlock *b : latches)
        b->getTerminator()->setMetadata(LLVMContext::MD_loop, id);
    }
  }
}

// Destination argument index of a C library call that InstCombine's
// LibCallSimplifier may lower into a write, or -1 otherwise. Only destination
// arguments are unconstanted so source and format string literals stay constant
// for InstCombine's normal simplifications (e.g. stpcpy, sprintf).
static int libCallWriteArg(const Function *f) {
  if (!f || !f->isDeclaration())
    return -1;
  StringRef name = f->getName();
  if (name == "bcopy")
    return 1;
  if (name == "strcpy" || name == "strncpy" || name == "stpcpy" || name == "stpncpy" ||
      name == "strcat" || name == "strncat" || name == "sprintf" || name == "snprintf" ||
      name == "vsprintf" || name == "vsnprintf" || name == "bzero" || name == "memccpy" ||
      name == "mempcpy" || name == "strlcpy" || name == "strlcat" || name == "wcscpy" ||
      name == "wcsncpy" || name == "wcscat" || name == "wcsncat" || name == "gets" ||
      name == "fgets" || name == "fread" || name == "memcpy" || name == "memmove" ||
      name == "memset" || name == "memset_pattern16" || name == "__strcpy_chk" ||
      name == "__strncpy_chk" || name == "__stpcpy_chk" || name == "__stpncpy_chk" ||
      name == "__strcat_chk" || name == "__strncat_chk" || name == "__sprintf_chk" ||
      name == "__snprintf_chk" || name == "__memcpy_chk" || name == "__memmove_chk" ||
      name == "__memset_chk" || name == "__mempcpy_chk")
    return 0;
  return -1;
}

// InstCombine deletes a write into a constant global as undefined
// behaviour, which the walker checks (a write into a string literal or an
// object defined const). This makes the constant globals a store, memory
// intrinsic, or writing library call may write writable, and returns them for
// the caller to make constant again once InstCombine has run.
static SmallVector<GlobalVariable *, 4> unconstantWritten(Module &m) {
  SmallSetVector<GlobalVariable *, 4> written;
  auto mark = [&](const Value *ptr) {
    SmallVector<const Value *, 4> objects;
    getUnderlyingObjects(ptr, objects, nullptr, 0);
    for (const Value *o : objects)
      if (auto *g = dyn_cast<GlobalVariable>(o); g && g->isConstant())
        written.insert(const_cast<GlobalVariable *>(g));
  };
  for (Function &f : m)
    for (Instruction &i : instructions(f)) {
      if (auto *s = dyn_cast<StoreInst>(&i)) {
        mark(s->getPointerOperand());
      } else if (auto *mi = dyn_cast<MemIntrinsic>(&i)) {
        mark(mi->getRawDest());
      } else if (auto *cb = dyn_cast<CallBase>(&i)) {
        int dst = libCallWriteArg(calledFunction(*cb));
        if (dst >= 0 && static_cast<unsigned>(dst) < cb->arg_size() &&
            cb->getArgOperand(dst)->getType()->isPointerTy())
          mark(cb->getArgOperand(dst));
      }
    }
  for (GlobalVariable *g : written)
    g->setConstant(false);
  return written.takeVector();
}

// A program that includes glibc's headers declares atoi, strlen and others
// pure or const, which clang turns into willreturn and memory(read) or
// memory(none) on the declaration and each call: InstCombine then deletes a
// call whose result is unused, before linkModels links the model whose
// checks it should run (#702). Those attributes go from the declarations of
// the functions the models define, and from their calls.
static void keepModelledCalls(Module &m, const StringSet<> &models) {
  AttributeMask fn, ret;
  fn.addAttribute(Attribute::WillReturn);
  fn.addAttribute(Attribute::Memory);
  ret.addAttribute(Attribute::NoAlias);
  for (Function &f : m) {
    if (!f.isDeclaration() || !models.contains(f.getName()))
      continue;
    f.removeFnAttrs(fn);
    f.removeRetAttrs(ret);
    for (User *u : f.users())
      if (auto *c = dyn_cast<CallBase>(u); c && calledFunction(*c) == &f) {
        c->removeFnAttrs(fn);
        c->removeRetAttrs(ret);
      }
  }
}

// Whether v names, on every path, constant bytes a library call may read: at
// least size elements of the given width or, with no size, up to a zero, and
// with something before that zero when nonempty.
static bool readsConstant(const Value *v, unsigned width, std::optional<uint64_t> size,
                          bool nonempty, SmallPtrSetImpl<const Value *> &seen) {
  if (!seen.insert(v).second)
    return true;
  auto same = [&](const Value *in) { return readsConstant(in, width, size, nonempty, seen); };
  if (auto *s = dyn_cast<SelectInst>(v))
    return same(s->getTrueValue()) && same(s->getFalseValue());
  if (auto *phi = dyn_cast<PHINode>(v))
    return all_of(phi->incoming_values(), [&](const Use &in) { return same(in); });
  ConstantDataArraySlice bytes;
  if (!getConstantDataArrayInfo(v, bytes, width) || !bytes.Length)
    return false;
  if (size)
    return *size <= bytes.Length;
  if (!bytes.Array) // all zero
    return !nonempty;
  for (uint64_t i = 0; i < bytes.Length; ++i)
    if (!bytes[i])
      return i || !nonempty;
  return false;
}

// Whether v decides anything but values nothing uses.
static bool matters(const Value *v, SmallPtrSetImpl<const Value *> &seen) {
  return seen.insert(v).second && any_of(v->users(), [&](const User *u) {
    auto *i = cast<Instruction>(u);
    return i->isTerminator() || i->mayHaveSideEffects() || matters(i, seen);
  });
}

// Whether InstCombine folds this call to the C library function called name
// without losing a read that may fail. It takes a string to end and a range
// to be readable, so strlen(s) == 0 becomes a test of the first byte,
// strchr(s, c) == s and memchr(s, c, n) == s too, strcmp(s, s) is 0 and
// strcat(s, "") is s. Those folds are right where the bytes read are constant
// and hold the end.
static bool foldKeepsReads(const CallBase &c, StringRef name) {
  auto known = [&](unsigned i, std::optional<uint64_t> size = {}, bool nonempty = false) {
    SmallPtrSet<const Value *, 4> seen;
    return readsConstant(c.getArgOperand(i), name == "wcslen" ? 32 : 8, size, nonempty, seen);
  };
  auto constant = [&](unsigned i) {
    auto *n = dyn_cast<ConstantInt>(c.getArgOperand(i));
    return n ? n->getValue().getLimitedValue() : 0;
  };
  if (is_contained<StringRef>({"strlen", "wcslen", "strnlen", "strchr", "strrchr", "strspn",
                               "strcspn", "strpbrk"}, name))
    return known(0);
  if (name == "strstr")
    return known(0) && known(1);
  if (name == "strcpy" || name == "stpcpy")
    return known(1);
  if (name == "strcat")
    return known(1, {}, true);
  if (name == "strncat")
    return constant(2) && known(1, {}, true);
  if (name == "memchr")
    return constant(2) && known(0, constant(2));
  // Against one constant string no two operands are the same, and the fold
  // to a memcmp needs the other to have the bytes. The loads that makes, or
  // the one of an empty string, go when nothing uses the result.
  SmallPtrSet<const Value *, 8> seen;
  if (is_contained<StringRef>({"strcmp", "strncmp", "memcmp", "bcmp"}, name) && !matters(&c, seen))
    return false;
  if (name == "strcmp")
    return known(0) || known(1);
  if (name == "strncmp")
    return constant(2) && (known(0) || known(1));
  if (name == "memcmp" || name == "bcmp")
    return constant(2) && (known(0, constant(2)) || known(1, constant(2)));
  return true;
}

// Leaves the other calls to the models, which make every read.
static void keepLibraryReads(Module &m, const StringSet<> &models) {
  for (Function &f : m) {
    if (!f.isDeclaration() || !models.contains(f.getName()))
      continue;
    for (User *u : f.users())
      if (auto *c = dyn_cast<CallBase>(u); c && calledFunction(*c) == &f &&
                                           c->getFunctionType() == f.getFunctionType() &&
                                           !foldKeepsReads(*c, f.getName()))
        c->addFnAttr(Attribute::NoBuiltin);
  }
}

// InstCombine's library call simplification marks the strings strcmp,
// strcpy, strdup or puts take nonnull, and then drops a null choice passed
// to one as undefined behaviour, before the model, linked later, can check
// it (#649). Until InstCombine has run, such a choice reaches a modelled
// function through __vereda_keep_null, which InstCombine cannot see
// through; keepNullChoices(m, {}) then puts the choice back, without the
// nonnull marks InstCombine gave the argument.
static void keepNullChoices(Module &m, const StringSet<> &models) {
  if (Function *keep = m.getFunction("__vereda_keep_null")) {
    for (User *u : make_early_inc_range(keep->users())) {
      auto *k = cast<CallInst>(u);
      for (Use &use : make_early_inc_range(k->uses()))
        if (auto *c = dyn_cast<CallBase>(use.getUser()); c && c->isArgOperand(&use)) {
          c->removeParamAttr(c->getArgOperandNo(&use), Attribute::NonNull);
          c->removeParamAttr(c->getArgOperandNo(&use), Attribute::Dereferenceable);
        }
      k->replaceAllUsesWith(k->getArgOperand(0));
      k->eraseFromParent();
    }
    keep->eraseFromParent();
    return;
  }
  auto maybeNull = [](Value *v) {
    if (auto *s = dyn_cast<SelectInst>(v))
      return isa<ConstantPointerNull>(s->getTrueValue()) ||
             isa<ConstantPointerNull>(s->getFalseValue());
    auto *phi = dyn_cast<PHINode>(v);
    return phi && any_of(phi->incoming_values(),
                         [](Value *in) { return isa<ConstantPointerNull>(in); });
  };
  auto *ptr = PointerType::getUnqual(m.getContext());
  FunctionCallee keep;
  for (Function &f : m) {
    if (!f.isDeclaration() || !models.contains(f.getName()))
      continue;
    for (User *u : f.users()) {
      auto *c = dyn_cast<CallBase>(u);
      if (!c || calledFunction(*c) != &f)
        continue;
      for (Use &arg : c->args())
        if (arg->getType()->isPointerTy() && maybeNull(arg)) {
          if (!keep)
            keep = m.getOrInsertFunction("__vereda_keep_null", ptr, ptr);
          arg.set(IRBuilder<>(c).CreateCall(keep, {arg.get()}));
        }
    }
  }
}

// A program sees that a heap block took a freed block's address (#753) only
// through pointers converted to integers. The module flag
// vereda.address-compares, which turns on Memory::reuseFreed, is set where
// the value of a ptrtoint or ptrtoaddr, through integer arithmetic, selects,
// phis, casts other than inttoptr, freeze and the integer intrinsics
// InstCombine sees through, either
//   - leaves them for anything but a comparison, a branch or a check: a
//     store, call, return, inttoptr or address computation. From there it
//     may meet a later conversion, in another iteration or function (#1667);
//   - or is compared (icmp, br, switch) with a value computed from another
//     conversion, or from a phi, which may hold the same conversion's value
//     from an earlier iteration.
// A conversion compared only with constants, such as an alignment test,
// cannot tell a reused address from a fresh one and leaves the flag off.
//
// InstCombine turns a comparison of two pointers converted to integers into
// one of the pointers, through selects, phis, differences and byte swaps,
// which the walker compares by object: two objects never share an address
// then. It also folds inttoptr(ptrtoint p) back to p, so a pointer rebuilt
// from an address taken before a free and compared with another pointer
// becomes p, compared by object too. Without a call between that may free
// p's object, the fold is right and keeps p's provenance, which a lookup by
// address loses for an address past the object's end: SROA's split of a
// union holding arr + 100 (github_9937_nested.c) rebuilds the pointer so.
// Until InstCombine has run, each conversion that reaches either kind of
// comparison goes through __vereda_keep_address, which
// keepAddressCompares(m, false) then removes; settleOverflowChecks, which
// runs InstCombine again, is wrapped the same way. The other uses are left to
// InstCombine, which cannot see through memory, calls or returns; keeping
// every conversion made IR-built pointer tables
// (mem_roundtrip_table_safe.c) look each address up.
//
// InstCombine also gives a load the value stored there before it in the same
// block, converted if the types differ. That is done first for a pointer read
// as an integer and for a value computed from a conversion, so that an
// address compared after a trip through memory is kept too.

// Integer operations InstCombine can fold an address comparison through.
static bool carriesAddress(User *u) {
  if (isa<BinaryOperator, PHINode, SelectInst, FreezeInst>(u) ||
      (isa<CastInst>(u) && !isa<IntToPtrInst>(u)))
    return true;
  auto *ii = dyn_cast<IntrinsicInst>(u);
  switch (ii ? ii->getIntrinsicID() : Intrinsic::not_intrinsic) {
  case Intrinsic::bswap:
  case Intrinsic::bitreverse:
  case Intrinsic::fshl:
  case Intrinsic::fshr:
  case Intrinsic::abs:
  case Intrinsic::smax:
  case Intrinsic::smin:
  case Intrinsic::umax:
  case Intrinsic::umin:
    return true;
  default:
    return false;
  }
}

static void forwardStoredAddresses(Module &m) {
  PassAnalyses analyses;
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    // The values computed from a converted pointer.
    SmallPtrSet<Value *, 16> reached;
    auto reach = [&](Value *from) {
      SmallVector<Value *, 8> work{from};
      while (!work.empty()) {
        Value *v = work.pop_back_val();
        if (reached.insert(v).second)
          copy_if(v->users(), std::back_inserter(work), carriesAddress);
      }
    };
    for (Instruction &i : instructions(f))
      if (addressOperand(&i) && i.getType()->isIntegerTy())
        reach(&i);
    AAResults &aa = analyses.functions.getResult<AAManager>(f);
    // A load forwarded late may reach, through a phi, a value stored earlier.
    for (bool changed = true; changed;) {
      changed = false;
      for (Instruction &i : make_early_inc_range(instructions(f))) {
        auto *load = dyn_cast<LoadInst>(&i);
        if (!load || !load->isSimple())
          continue;
        // The cache of one query must not outlive the loads erased here.
        BatchAAResults batch(aa);
        bool sameLoad = false;
        Value *v = FindAvailableLoadedValue(load, batch, &sameLoad, /*MaxInstsToScan=*/~0u);
        if (!v || sameLoad ||
            !(reached.contains(v) || (v->getType()->isPointerTy() && load->getType()->isIntegerTy())))
          continue;
        Value *value = IRBuilder<>(load).CreateBitOrPointerCast(v, load->getType());
        load->replaceAllUsesWith(value);
        load->eraseFromParent();
        if (value->getType()->isIntegerTy()) {
          reached.erase(value); // it has new users
          reach(value);
        }
        changed = true;
      }
    }
  }
}

static void keepAddressCompares(Module &m, bool keep) {
  if (!keep) {
    for (Function &f : make_early_inc_range(m))
      if (f.getName().starts_with("__vereda_keep_address")) {
        for (User *u : make_early_inc_range(f.users())) {
          auto *c = cast<CallInst>(u);
          c->replaceAllUsesWith(c->getArgOperand(0));
          c->eraseFromParent();
        }
        f.eraseFromParent();
      }
    return;
  }
  forwardStoredAddresses(m);
  // A check, or UBSan's report of one, reads the value only to decide or
  // print the property; the program never sees what it read.
  auto reportsOnly = [](User *u) {
    auto *c = dyn_cast<CallBase>(u);
    Function *callee = c ? calledFunction(*c) : nullptr;
    return callee && (callee->getName().starts_with("__ubsan_handle_") ||
                      callee->getName().starts_with("__vereda_check_"));
  };
  // Whether the pointer an inttoptr makes, through selects, phis and address
  // computations, is compared with a non-constant pointer, or leaves the
  // function, where it may be.
  auto pointerCompared = [&](Instruction *i) {
    SmallVector<Value *, 8> work{i};
    SmallPtrSet<Value *, 8> seen;
    while (!work.empty()) {
      Value *v = work.pop_back_val();
      if (!seen.insert(v).second)
        continue;
      for (User *u : v->users())
        if (auto *cmp = dyn_cast<ICmpInst>(u)) {
          if (!isa<Constant>(cmp->getOperand(0)) && !isa<Constant>(cmp->getOperand(1)))
            return true;
        } else if (isa<SelectInst, PHINode, GetElementPtrInst, AddrSpaceCastInst>(u)) {
          work.push_back(u);
        } else if (isa<ReturnInst>(u) || (isa<CallBase>(u) && !reportsOnly(u)) ||
                   (isa<StoreInst>(u) && cast<StoreInst>(u)->getValueOperand() == v)) {
          return true;
        }
    }
    return false;
  };
  // A difference of two fixed offsets from the same SSA pointer cannot
  // reveal its address. The base cancels modulo the pointer width, even
  // after a wrapping GEP. A wider conversion could expose that wrap.
  auto relative = [&](User *u) {
    auto *sub = dyn_cast<BinaryOperator>(u);
    if (!sub || sub->getOpcode() != Instruction::Sub || !sub->getType()->isIntegerTy())
      return false;
    const Value *a = addressOperand(sub->getOperand(0));
    const Value *b = addressOperand(sub->getOperand(1));
    if (!a || !b || a->getType()->getPointerAddressSpace() ||
        b->getType()->getPointerAddressSpace())
      return false;
    const DataLayout &dl = m.getDataLayout();
    unsigned bits = dl.getIndexSizeInBits(0);
    if (sub->getType()->getIntegerBitWidth() > bits)
      return false;
    APInt x(bits, 0), y(bits, 0);
    auto *base = a->stripAndAccumulateConstantOffsets(dl, x, true);
    return !isa<UndefValue>(base) &&
           base == b->stripAndAccumulateConstantOffsets(dl, y, true);
  };
  SetVector<Instruction *> kept;
  bool escapes = false;
  for (Function &f : m) {
    // The values a converted pointer flows into, and the comparisons they
    // reach. The walk back from a comparison stays among these: without
    // that, each comparison of a long integer computation walked all of it,
    // which was quadratic in the size of a function.
    SmallPtrSet<Value *, 16> reached;
    SetVector<User *> compares, rebuilt;
    SmallVector<Value *, 8> work;
    for (Instruction &i : instructions(f))
      if (addressOperand(&i) && i.getType()->isIntegerTy())
        work.push_back(&i);
    while (!work.empty()) {
      Value *v = work.pop_back_val();
      if (!reached.insert(v).second)
        continue;
      for (User *u : v->users())
        if (carriesAddress(u)) {
          if (!relative(u))
            work.push_back(u);
        } else if (isa<ICmpInst, CondBrInst, SwitchInst>(u))
          compares.insert(u);
        else if (!reportsOnly(u)) {
          escapes = true;
          if (isa<IntToPtrInst>(u) && pointerCompared(cast<Instruction>(u))) {
            compares.insert(u);
            rebuilt.insert(u);
          }
        }
    }
    // Index candidate calls only if a rebuilt pointer needs a lifetime check.
    std::optional<SmallVector<CallBase *>> mayFree;
    auto mayFreeBetween = [&](Instruction *from, Instruction *to) {
      if (!mayFree) {
        mayFree.emplace();
        for (Instruction &i : instructions(f))
          if (auto *c = dyn_cast<CallBase>(&i); c && !isa<IntrinsicInst>(c) && !reportsOnly(c) &&
              !c->hasFnAttr(Attribute::NoFree))
            mayFree->push_back(c);
      }
      return any_of(*mayFree, [&](CallBase *c) {
        return isPotentiallyReachable(from, c) && isPotentiallyReachable(c, to);
      });
    };
    // Every reached node in a single-source, PHI-free walk has the same
    // source. Reuse it when another comparison shares part of the expression.
    DenseMap<Value *, Instruction *> single;
    for (User *u : compares) {
      work.assign(u->op_begin(), u->op_end());
      SmallPtrSet<Value *, 16> seen;
      SetVector<Instruction *> from;
      bool phi = false;
      while (!work.empty()) {
        Value *v = work.pop_back_val();
        if (!reached.contains(v) || !seen.insert(v).second)
          continue;
        if (auto *source = single.lookup(v)) {
          from.insert(source);
        } else if (addressOperand(v)) {
          from.insert(cast<Instruction>(v));
        } else {
          phi |= isa<PHINode>(v);
          append_range(work, cast<Instruction>(v)->operands());
        }
      }
      if (from.size() == 1 && !phi)
        for (Value *v : seen)
          single.try_emplace(v, from.front());
      if (from.size() > 1 || phi ||
          (rebuilt.contains(u) && any_of(from, [&](Instruction *pi) {
             return mayFreeBetween(pi, cast<Instruction>(u));
           })))
        kept.insert(from.begin(), from.end());
    }
  }
  for (Instruction *pi : kept) {
    Type *ty = pi->getType();
    FunctionCallee k = m.getOrInsertFunction(
        ("__vereda_keep_address." + Twine(ty->getIntegerBitWidth())).str(), ty, ty);
    auto *c = CallInst::Create(k, {pi}, "", std::next(pi->getIterator()));
    pi->replaceUsesWithIf(c, [c](Use &u) { return u.getUser() != c; });
  }
  if (escapes || !kept.empty())
    m.setModuleFlag(Module::Max, "vereda.address-compares", 1);
}

static Error runPipeline(Module &m, StringRef pipeline,
                         const TargetLibraryInfoImpl *library = nullptr) {
  ir::PassAnalyses analyses(library);
  ModulePassManager mpm;
  if (Error e = analyses.builder.parsePassPipeline(mpm, pipeline))
    return e;
  mpm.run(m, analyses.modules);
  return Error::success();
}

// Holds the locals keepExpiredLocals marked in memory, markers included,
// across a late pass, as that function does across SROA and the first
// InstCombine: once InstCombine has forwarded the address to its accesses
// and a global that held it has become a local (promoteEntryGlobals), such
// a local is only loaded and stored, and mem2reg would promote it; the
// InstCombine that settles the overflow checks would erase a start and an
// end with nothing between them. Either drops the expired-local check
// (#2633). A zero-length deref check after the local and before each end
// holds them, until releaseExpiredLocals.
static SmallVector<WeakVH, 8> holdExpiredLocals(Module &m) {
  SmallVector<WeakVH, 8> held;
  auto hold = [&](Instruction *before, AllocaInst *a) {
    IRBuilder<> b(before);
    b.SetCurrentDebugLocation(DebugLoc());
    held.push_back(b.CreateCall(derefCheckFunction(m),
                                {a, b.getInt1(false), b.getInt64(0), b.getInt32(0)}));
  };
  for (Function &f : m)
    if (!f.isDeclaration())
      for (Instruction &i : make_early_inc_range(f.getEntryBlock()))
        if (auto *a = dyn_cast<AllocaInst>(&i); a && a->getMetadata(AccessedAfterEnd)) {
          for (User *u : make_early_inc_range(a->users()))
            if (auto *ii = dyn_cast<IntrinsicInst>(u);
                ii && ii->getIntrinsicID() == Intrinsic::lifetime_end)
              hold(ii, a);
          hold(a->getNextNode(), a);
        }
  return held;
}

static void releaseExpiredLocals(Module &m, ArrayRef<WeakVH> held) {
  for (const WeakVH &h : held)
    if (auto *c = cast_or_null<CallInst>(h))
      c->eraseFromParent();
  if (Function *check = m.getFunction("__vereda_check_deref"); check && check->use_empty())
    check->eraseFromParent();
}

// Where only comparisons use a local's address, InstCombine takes the local
// to lie elsewhere and folds an equality with any other address to false. In
// C the local may lie there (#2622). A call that captures the address holds
// back that fold and leaves the known bits, so an alignment test still folds,
// as does a comparison with null. releaseComparedLocals removes the calls.
static SmallVector<WeakVH, 4> holdComparedLocals(Module &m) {
  auto foreign = [](AllocaInst *a) {
    SmallPtrSet<Value *, 8> reached{a};
    SmallVector<Value *, 8> work{a};
    SmallVector<ICmpInst *, 4> compares;
    while (!work.empty())
      for (User *u : work.pop_back_val()->users()) {
        auto *op = dyn_cast<BinaryOperator>(u);
        if (auto *cmp = dyn_cast<ICmpInst>(u)) {
          if (cmp->isEquality())
            compares.push_back(cmp);
        } else if ((isa<GEPOperator, CastInst, PHINode, SelectInst, FreezeInst>(u) ||
                    (op && is_contained({Instruction::Add, Instruction::Sub, Instruction::Xor},
                                        op->getOpcode()))) &&
                   reached.insert(u).second) {
          work.push_back(u);
        }
      }
    return any_of(compares, [&](ICmpInst *cmp) {
      Value *x = cmp->getOperand(0), *y = cmp->getOperand(1);
      return !isa<ConstantPointerNull>(x) && !isa<ConstantPointerNull>(y) &&
             reached.contains(x) != reached.contains(y);
    });
  };
  SmallVector<WeakVH, 4> held;
  for (Function &f : m)
    for (Instruction &i : make_early_inc_range(instructions(f)))
      if (auto *a = dyn_cast<AllocaInst>(&i); a && foreign(a)) {
        FunctionCallee hold = m.getOrInsertFunction(
            "__vereda_hold_address", Type::getVoidTy(m.getContext()), a->getType());
        auto *fn = cast<Function>(hold.getCallee());
        fn->setDoesNotThrow();
        fn->setOnlyAccessesInaccessibleMemory();
        held.push_back(CallInst::Create(hold, {a}, "", std::next(a->getIterator())));
      }
  return held;
}

static void releaseComparedLocals(Module &m, ArrayRef<WeakVH> held) {
  for (const WeakVH &h : held)
    if (auto *c = cast_or_null<CallInst>(h))
      c->eraseFromParent();
  if (Function *hold = m.getFunction("__vereda_hold_address"))
    hold->eraseFromParent();
}

static Error runLatePromotion(Module &m, StringRef pipeline) {
  auto held = holdExpiredLocals(m);
  Error e = runPipeline(m, pipeline);
  releaseExpiredLocals(m, held);
  return e;
}

// A register-only function has the same failure, divergence and return
// value on identical inputs. Establish this bottom up, including every
// callee. Vereda binds formals and instructions once per execution, but
// undef (also inside a constant expression) gets a fresh value per use.
static bool integerInput(const Value *v) {
  return v->getType()->isIntegerTy() && (!isa<Constant>(v) || isa<ConstantInt>(v));
}

static bool repeatableCall(const CallInst &call) {
  const Function *g = call.getCalledFunction();
  return g && call.getFunctionType() == g->getFunctionType() &&
         !call.hasOperandBundles() && !call.isConvergent() && !call.isMustTailCall() &&
         !call.hasFnAttr(Attribute::ReturnsTwice) && all_of(call.args(), integerInput);
}

static void shareIntegerCalls(ArrayRef<Function *> order) {
  SmallPtrSet<Function *, 16> repeatable;
  for (Function *f : order) {
    // A returning call dominates its later copies in the block. A failure
    // or infinite execution of the first never reaches those copies.
    for (BasicBlock &bb : *f) {
      DenseMap<size_t, SmallVector<CallInst *, 1>> seen;
      for (Instruction &i : make_early_inc_range(bb)) {
        auto *c = dyn_cast<CallInst>(&i);
        if (!c || !repeatable.contains(c->getCalledFunction()) || !repeatableCall(*c))
          continue;
        auto &sites = seen[hash_combine_range(c->value_op_begin(), c->value_op_end())];
        auto same = find_if(sites, [&](CallInst *a) { return a->isIdenticalTo(c); });
        if (same == sites.end()) {
          sites.push_back(c);
          continue;
        }
        if (!c->getType()->isVoidTy())
          c->replaceAllUsesWith(*same);
        c->eraseFromParent();
      }
    }
    if (!f->hasLocalLinkage() || f->isVarArg() || f->getName().starts_with("__") ||
        (!f->getReturnType()->isVoidTy() && !f->getReturnType()->isIntegerTy()) ||
        !all_of(f->args(), [](Argument &a) { return integerInput(&a); }))
      continue;
    if (all_of(instructions(f), [&](Instruction &i) {
          if (auto *c = dyn_cast<CallInst>(&i))
            return repeatableCall(*c) && (repeatable.contains(c->getCalledFunction()) ||
                   c->getCalledFunction()->getName() == "reach_error");
          if (!isa<BinaryOperator, ICmpInst, PHINode, SelectInst, TruncInst, ZExtInst,
                   SExtInst, CondBrInst, UncondBrInst, SwitchInst, ReturnInst,
                   UnreachableInst>(i))
            return false;
          return all_of(i.operands(), [](Value *v) {
            return isa<BasicBlock>(v) || integerInput(v);
          });
        }))
      repeatable.insert(f);
  }
}

// The step's arbitrary header covers iterations within one invocation: its
// invariant inputs and object roots still belong to that invocation. Expand
// repeated call paths instead of sharing that state or its candidate evidence.
Error separateInductionCalls(Function &entry, bool unreachCall) {
  SmallPtrSet<Function *, 16> active, done;
  SmallVector<Function *, 16> order;
  DenseMap<Function *, SmallVector<CallBase *, 4>> calls;
  DenseMap<Function *, bool> hasLoops, needsStep, expandable;
  DenseSet<const CallBase *> frameCalls;
  for (GlobalVariable &g : entry.getParent()->globals())
    if (g.getName().starts_with("__vereda_longjmp_"))
      return Error::success();
  auto visit = [&](auto &self, Function &f) -> bool {
    if (active.contains(&f))
      return false;
    if (!done.insert(&f).second)
      return true;
    active.insert(&f);
    DominatorTree dt(f);
    LoopInfo li(dt);
    hasLoops[&f] = !li.empty();
    // A closed whitelist keeps frame-sensitive calls and models intact.
    // Allocas (including implicit argument copies), varargs and lowered
    // longjmp state cannot acquire a different enclosing invocation.
    bool safe = !f.isVarArg();
    for (Argument &arg : f.args())
      safe &= !arg.hasByValAttr() && !arg.hasInAllocaAttr() &&
              !arg.hasAttribute(Attribute::Preallocated);
    for (Instruction &i : instructions(f)) {
      safe &= !isa<AllocaInst, VAArgInst>(i);
      auto *c = dyn_cast<CallBase>(&i);
      if (!c)
        continue;
      if (c->isInlineAsm()) {
        safe = false;
        continue;
      }
      Function *g = calledFunction(*c);
      if (!g)
        return false;
      StringRef name = g->getName();
      bool verifier = name.starts_with("__VERIFIER_nondet_") ||
                      name == "__VERIFIER_assume" || name == "__VERIFIER_assert" ||
                      name == "abort" || reportsError(name, c->arg_size());
      bool intrinsic = g->isIntrinsic() && !name.starts_with("llvm.lifetime") &&
                       !name.starts_with("llvm.stack") && !name.starts_with("llvm.va") &&
                       name != "llvm.returnaddress" && name != "llvm.frameaddress";
      bool frameCall = c->hasFnAttr(Attribute::ReturnsTwice);
      for (unsigned a = 0; a < c->arg_size(); ++a)
        frameCall |= c->paramHasAttr(a, Attribute::ByVal) ||
                     c->paramHasAttr(a, Attribute::InAlloca) ||
                     c->paramHasAttr(a, Attribute::Preallocated);
      if (frameCall)
        frameCalls.insert(c);
      safe &= !frameCall;
      if (g->isDeclaration()) {
        safe &= verifier || intrinsic;
        continue;
      }
      if (!self(self, *g))
        return false;
      safe &= expandable[g];
      if (!li.getLoopFor(i.getParent()))
        calls[&f].push_back(c);
    }
    expandable[&f] = safe;
    active.erase(&f);
    order.push_back(&f);
    return true;
  };
  // Leave recursion and indirect calls to the existing induction audit.
  if (!visit(visit, entry))
    return Error::success();
  DenseMap<Function *, unsigned> entries;
  entries[&entry] = 1;
  for (Function *f : reverse(order))
    for (CallBase *c : calls[f]) {
      Function *g = calledFunction(*c);
      entries[g] = std::min(2u, entries[g] + entries[f]);
    }
  // Only inspect trip counts for paths that are actually expansion candidates.
  // In particular, single-entry nonlinear loops keep their original analysis.
  for (Function *f : order) {
    if (entries[f] < 2 || !hasLoops[f] || !expandable[f])
      continue;
    DominatorTree dt(*f);
    LoopInfo li(dt);
    TargetLibraryInfoImpl tlii(f->getParent()->getTargetTriple());
    TargetLibraryInfo tli(tlii, f);
    AssumptionCache ac(*f);
    ScalarEvolution se(*f, tli, ac, dt, li);
    // The base can finish constant-trip callees exactly; duplicating them
    // needlessly opens potentially inconclusive steps at every bound.
    needsStep[f] = any_of(li, [&](Loop *l) {
      return !isa<SCEVConstant>(se.getBackedgeTakenCount(l));
    });
  }
  bool changed = false, promote = false;
  SmallPtrSet<Function *, 16> tagged;
  // Only a function with such a loop of its own is expanded, never a wrapper
  // that only calls one: wrappers nested N deep would make 2^N copies. Calls
  // inside loops stay in the nested-step audit and unrolling. Single-entry
  // loop callees receiving a caller's alloca (e.g. tail-recursive loops over
  // local arrays and counters) are inlined too so mem2reg and array summaries
  // see the original local objects and scalar recurrences.
  for (Function *f : order)
    for (CallBase *c : calls[f]) {
      Function *g = calledFunction(*c);
      if (!hasLoops[g] || !expandable[g] || frameCalls.contains(c) ||
          c->getCalledFunction() != g ||
          c->getFunctionType() != g->getFunctionType())
        continue;
      bool singleAlloca = entries[g] == 1 && any_of(c->args(), [](const Use &u) {
        return u->getType()->isPointerTy() && isa<AllocaInst>(getUnderlyingObject(u.get()));
      });
      if (!singleAlloca && (entries[g] < 2 || !needsStep[g]))
        continue;
      // The walker checks these call boundaries even when a body exists.
      // Inlining must not erase reach_error or a model's whole-range checks.
      StringRef name = g->getName();
      if (name == "reach_error" || name.starts_with("__ubsan_") ||
          name.starts_with("__vereda_") || name.starts_with("_R") ||
          name.starts_with("_ZN") ||
          (g->getMetadata("vereda.linked.model") &&
           is_contained({"memcmp", "bcmp", "memchr", "strlen", "puts", "fputs", "perror"}, name)))
        continue;
      // Only copied functions need origins. Retain tags inherited from
      // inner callees, which were expanded earlier in this order.
      SmallVector<Instruction *, 16> added;
      if (!tagged.contains(g))
        for (Instruction &i : instructions(*g))
          if (!i.getMetadata("vereda.check.origin")) {
            i.setMetadata("vereda.check.origin", MDNode::getDistinct(
                i.getContext(), {MDString::get(i.getContext(), g->getName())}));
            added.push_back(&i);
          }
      InlineFunctionInfo info;
      if (InlineFunction(*c, info).isSuccess()) {
        tagged.insert(g);
        changed = true;
        promote |= singleAlloca;
      } else {
        for (Instruction *i : added)
          i->setMetadata("vereda.check.origin", nullptr);
      }
    }
  if (unreachCall)
    shareIntegerCalls(order);
  if (!changed)
    return Error::success();
  // Restore the shape expected by LoopInfo, candidates and the walker;
  // no combining pass may discard the copied property checks.
  if (Error e = promote ? runLatePromotion(*entry.getParent(),
                                           "function(mem2reg,loop-simplify,lcssa)")
                        : runPipeline(*entry.getParent(), "function(loop-simplify,lcssa)"))
    return e;
  stripUBAssumptions(*entry.getParent());
  return Error::success();
}

// Expose only exact returns hidden behind unconditional PHI forwarding.
// Keep the live forwarding blocks and all surviving instructions in place:
// witnesses hold identities into this IR. Failed elimination probes never
// apply this edit to the original function.
static void normalizeRecursiveReturns(Function &f) {
  SmallVector<CallInst *, 8> calls;
  for (Instruction &i : instructions(f))
    if (auto *c = dyn_cast<CallInst>(&i); c && c->getCalledFunction() == &f)
      calls.push_back(c);
  bool changed = false;
  for (CallInst *call : calls) {
    // Holding the result as a leak root would keep the call from the tail.
    for (User *u : make_early_inc_range(call->users()))
      if (auto *hold = dyn_cast<CallInst>(u);
          hold && hold->getCalledFunction() &&
          hold->getCalledFunction()->getName() == "__vereda_hold_root")
        hold->eraseFromParent();
    auto *branch = dyn_cast_or_null<UncondBrInst>(call->getNextNode());
    if (!branch)
      continue;
    BasicBlock *pred = call->getParent();
    BasicBlock *block = branch->getSuccessor();
    SmallPtrSet<BasicBlock *, 8> visited;
    DenseMap<Value *, Value *> forwarded;
    ReturnInst *result = nullptr;
    while (visited.insert(block).second) {
      // Resolve PHIs simultaneously on this edge, before entering the block.
      SmallVector<std::pair<Value *, Value *>, 8> incoming;
      for (PHINode &phi : block->phis()) {
        Value *v = phi.getIncomingValueForBlock(pred);
        auto it = forwarded.find(v);
        incoming.emplace_back(&phi, it == forwarded.end() ? v : it->second);
      }
      for (auto [phi, v] : incoming)
        forwarded[phi] = v;
      Instruction *term = &*block->getFirstNonPHIIt();
      if (auto *ret = dyn_cast<ReturnInst>(term)) {
        Value *v = ret->getReturnValue();
        auto it = forwarded.find(v);
        if (it != forwarded.end())
          v = it->second;
        if (call->getType()->isVoidTy() ? !v : v == call)
          result = ret;
        break;
      }
      auto *next = dyn_cast<UncondBrInst>(term);
      if (!next)
        break;
      pred = block;
      block = next->getSuccessor();
    }
    if (!result)
      continue;
    BasicBlock *successor = branch->getSuccessor();
    auto *ret = ReturnInst::Create(f.getContext(),
                                  call->getType()->isVoidTy() ? nullptr : call,
                                  branch->getIterator());
    ret->setDebugLoc(result->getDebugLoc());
    ret->adoptDbgRecords(branch->getParent(), branch->getIterator(), false);
    successor->removePredecessor(call->getParent());
    branch->eraseFromParent();
    changed = true;
  }
  // A join whose every predecessor now returns is dead, yet its PHIs still
  // use the calls TailCallElim is about to erase (#1485): drop such blocks.
  if (changed)
    EliminateUnreachableBlocks(f);
}

// Probe a clone first: partially eliminating a recursive function would
// mix loop and recursion bounds. Reapply only a complete elimination to the
// original so its surviving instructions, debug records and weak handles keep
// their identities. Failed probes leave the original body untouched.
// One frame for all calls loses the variables of the waiting ones, which the
// leak check reads as roots, so with memtrack a function changes only where
// no root can be missed. A tail call's frame does nothing more once the call
// returns: what it alone held is lost then in either form. Its variables
// matter only to a leak check that runs while it waits, where the program
// ends or another function returns. A function that calls only itself and
// what the walker answers without a body has none, unless another thread
// runs. Any other function changes only if its frame holds no pointer.
static void eliminateTailRecursion(Module &m, bool memtrack, const StringSet<> &modelled) {
  bool threads = needsThreadModel(m);
  auto checksWhileWaiting = [&](Function &f) {
    return threads || any_of(instructions(f), [&](Instruction &i) {
      auto *call = dyn_cast<CallBase>(&i);
      if (!call)
        return false;
      Function *callee = calledFunction(*call);
      if (!callee)
        return true;
      StringRef name = callee->getName();
      return callee != &f && !callee->isIntrinsic() &&
             (!callee->isDeclaration() || modelled.contains(name) ||
              !(name.starts_with("__vereda_") || name.starts_with("__VERIFIER_nondet_")));
    });
  };
  auto holdsPointer = [](const Value &v) {
    return v.getType()->isPtrOrPtrVectorTy() || v.getType()->isAggregateType();
  };
  auto recursive = [](Function &f) {
    return any_of(instructions(f), [&](Instruction &i) {
      auto *call = dyn_cast<CallBase>(&i);
      return call && call->getCalledFunction() == &f;
    });
  };
  ir::PassAnalyses analyses;
  FunctionPassManager passes;
  passes.addPass(TailCallElimPass());
  SmallVector<Function *, 16> candidates;
  for (Function &f : m)
    if (!f.isDeclaration() && recursive(f) &&
        !(memtrack && (any_of(f.args(), holdsPointer) || any_of(instructions(f), holdsPointer)) &&
          checksWhileWaiting(f)))
      candidates.push_back(&f);
  for (Function *f : candidates) {
    ValueToValueMapTy values;
    Function *probe = CloneFunction(f, values);
    for (Instruction &i : instructions(probe))
      if (auto *call = dyn_cast<CallBase>(&i); call && call->getCalledFunction() == f)
        call->setCalledFunction(probe);
    normalizeRecursiveReturns(*probe);
    passes.run(*probe, analyses.functions);
    bool complete = !recursive(*probe);
    analyses.functions.clear(*probe, probe->getName());
    probe->eraseFromParent();
    if (!complete)
      continue;
    SmallVector<WeakVH, 16> ordinaryCalls;
    for (Instruction &i : instructions(*f))
      if (auto *call = dyn_cast<CallInst>(&i);
          call && call->getTailCallKind() == CallInst::TCK_None)
        ordinaryCalls.push_back(call);
    normalizeRecursiveReturns(*f);
    passes.run(*f, analyses.functions);
    // Newly added tail hints on surviving calls block the termination proof
    // copy. Preserve pre-existing annotations, without adding these hints.
    for (WeakVH &handle : ordinaryCalls)
      if (auto *call = dyn_cast_or_null<CallInst>(handle); call && call->isTailCall())
        call->setTailCallKind(CallInst::TCK_None);
  }
}

// Whether printf format f has a %p or %n conversion, or one cut short.
static bool pointsOrCounts(StringRef f, bool counts = true) {
  for (size_t i = f.find('%'); i != StringRef::npos; i = f.find('%', i + 1)) {
    i = f.find_first_not_of("0123456789$-+ #'I.*hljztLq", i + 1);
    if (i == StringRef::npos || f[i] == 'p' || (counts && f[i] == 'n'))
      return true;
  }
  return false;
}

// Every possible format must keep pointer values private before printf's
// variadic operands can be marked non-capturing. %n writes the pointee but
// does not publish its address; %p does publish it. Cyclic/unknown formats
// conservatively keep their original capture contract.
static bool privatePrintFormat(Value *v, SmallPtrSetImpl<Value *> &active) {
  StringRef f;
  if (getConstantStringInfo(v, f))
    return !pointsOrCounts(f, false);
  if (!active.insert(v).second)
    return false;
  bool result = false;
  if (auto *s = dyn_cast<SelectInst>(v))
    result = privatePrintFormat(s->getTrueValue(), active) &&
             privatePrintFormat(s->getFalseValue(), active);
  else if (auto *p = dyn_cast<PHINode>(v))
    result = all_of(p->incoming_values(),
                    [&](Value *a) { return privatePrintFormat(a, active); });
  active.erase(v);
  return result;
}

// A linked formatter writes through its arguments but cannot name a private
// scalar. Audit its helpers too, since a program can override vsnprintf or
// another dependency. Never extend this summary to an arbitrary declaration.
static void markClosedFormatter(Function &root, const SmallPtrSetImpl<Function *> &linked) {
  SmallVector<Function *, 8> pending{&root};
  SmallPtrSet<Function *, 8> seen;
  while (!pending.empty()) {
    Function *f = pending.pop_back_val();
    if (!seen.insert(f).second)
      continue;
    if (!linked.contains(f))
      return;
    for (Instruction &i : instructions(f)) {
      auto *call = dyn_cast<CallBase>(&i);
      if (!call)
        continue;
      Function *callee = call->getCalledFunction();
      // A C declaration without a prototype can win over a model's
      // zero-argument declaration. The walker resolves the same target.
      if (!callee && call->arg_empty()) {
        auto *decl = calledFunction(*call);
        if (decl && decl->isDeclaration() && decl->isVarArg() && decl->arg_empty() &&
            decl->getReturnType() == call->getType() &&
            decl->getName().starts_with("__VERIFIER_nondet_"))
          callee = decl;
      }
      if (!callee || !isa<CallInst>(i) || call->hasOperandBundles())
        return;
      StringRef name = callee->getName();
      if (name == "reach_error" || name == "__vereda_error_label")
        return;
      if (!callee->isDeclaration())
        pending.push_back(callee);
      else if (name != "__vereda_format_unsupported" &&
               callee->getIntrinsicID() != Intrinsic::vastart &&
               callee->getIntrinsicID() != Intrinsic::vaend &&
               !(callee->isIntrinsic() && call->onlyReadsMemory()) &&
               name != "__VERIFIER_assume" && name != "__vereda_object_size" &&
               name != "__vereda_c_locale" && !name.starts_with("__vereda_check_") &&
               name != "__VERIFIER_nondet_char" && name != "__VERIFIER_nondet_int" &&
               name != "__VERIFIER_nondet_uint" && name != "__VERIFIER_nondet_ulong")
        return;
    }
  }
  // The walker also needs the validated bodies behind the public entry
  // point, where the variadic arguments are consumed.
  for (Function *f : seen)
    f->setMetadata("vereda.closed.formatter", MDNode::get(f->getContext(), {}));
}

// Links the models a module calls without defining, after its passes, so
// that calls the passes created (bcmp from memcmp) find theirs too. The
// models went through the same passes when built; calls into them whose
// type differs from the definition are converted as lowerCalls does.
static Error linkModels(Module &m, StringRef dir, bool divByZeroCheck, bool countZeroCheck,
                        bool floatCastOverflowCheck, bool alignmentCheck, bool derefCheck,
                        StringRef entry) {
  SmallString<128> path(dir);
  sys::path::append(path, "models-" + std::to_string(m.getDataLayout().getPointerSizeInBits()) +
                              ".bc");
  if (dir.empty() || !sys::fs::exists(path))
    return Error::success();
  // Read lazily: the linker reads the bodies of the few functions the
  // program needs, not those of every model.
  SMDiagnostic diag;
  std::unique_ptr<Module> models = getLazyIRFileModule(path, diag, m.getContext());
  if (!models)
    return createStringError(inconvertibleErrorCode(), "cannot read " + path);
  models->setTargetTriple(m.getTargetTriple());
  models->setDataLayout(m.getDataLayout());
  // Sequential memory transfers use the walker's range implementation.
  if (!needsThreadModel(m))
    for (StringRef name : {"memcpy", "memmove", "memset"})
      if (Function *model = models->getFunction(name))
        model->deleteBody();
  // The walker keeps the keys of a program with threads, or whose main ends by
  // pthread_exit, which runs their destructors.
  if (needsThreadModel(m))
    for (StringRef name : {"pthread_key_create", "pthread_key_delete", "pthread_getspecific",
                           "pthread_setspecific"})
      if (Function *model = models->getFunction(name))
        model->deleteBody();
  // An intrinsic still has LLVM transfer semantics when the program
  // supplies its own C function. Give just these calls a separate model.
  // Port wrappers in the input can likewise define insb and friends.
  for (StringRef name : {"memcpy", "memmove", "memset", "insb", "insw", "insl",
                         "outsb", "outsw", "outsl"}) {
    std::string alias = ((name.starts_with("mem") ? "__vereda_thread_" : "__vereda_rep_") + name).str();
    Function *decl = m.getFunction(alias);
    Function *model = models->getFunction(name);
    if (!decl || !decl->isDeclaration() || !model || !model->isMaterializable()) continue;
    if (Error e = model->materialize()) return e;
    ValueToValueMapTy values;
    CloneFunction(model, values)->setName(alias);
  }
  // A program calling a library function with a signature lowerCalls cannot
  // convert (double remainder(double), ESBMC's github_10007) calls a
  // function of its own, not the model, which stays unlinked so the call
  // remains bodyless.
  for (Function &f : *models)
    if (Function *d = m.getFunction(f.getName()); d && d->isDeclaration() && !f.isDeclaration())
      if (any_of(d->users(), [&](User *u) {
            auto *c = dyn_cast<CallInst>(u);
            return c && c->getCalledOperand() == d && !compatible(*c, f, m.getDataLayout());
          }))
        f.deleteBody();
  // Mark the models' globals as their functions are below. A program's
  // definition that wins symbol resolution stays unmarked.
  for (GlobalVariable &g : models->globals())
    if (!g.isDeclaration())
      g.setMetadata("vereda.linked.model", MDNode::get(m.getContext(), {}));
  SmallPtrSet<Function *, 16> own, linked;
  for (Function &f : m)
    if (!f.isDeclaration())
      own.insert(&f);
  if (Linker::linkModules(m, std::move(models), Linker::Flags::LinkOnlyNeeded))
    return createStringError(inconvertibleErrorCode(), "cannot link " + path);
  // The program's functions have their checks; the models it now holds get
  // theirs here, each once.
  for (Function &f : m)
    if (!f.isDeclaration() && !own.contains(&f)) {
      linked.insert(&f);
      f.setMetadata("vereda.linked.model", MDNode::get(m.getContext(), {}));
      // Inlined model helpers can leave constant-false allocation branches.
      // Remove only unreachable blocks before auditing their call graphs;
      // broader CFG canonicalisation can invent extra unreachable checks.
      removeUnreachableBlocks(f);
      for (Instruction &inst : instructions(f))
        if (auto *d = dyn_cast<PossiblyDisjointInst>(&inst))
          d->setIsDisjoint(false);
    }
  if (divByZeroCheck)
    checkDivisors(m, &linked);
  if (countZeroCheck)
    checkCountZeros(m, &linked);
  if (floatCastOverflowCheck)
    checkFloatCasts(m, &linked);
  if (alignmentCheck)
    checkAlignments(m, false, &linked);
  if (derefCheck)
    checkDereferences(m, &linked);
  lowerCalls(m, derefCheck, entry);
  for (Function *f : linked)
    if (f->getName() == "sprintf" || f->getName() == "snprintf" ||
        f->getName() == "vsprintf" || f->getName() == "vsnprintf")
      markClosedFormatter(*f, linked);
  stripUBAssumptions(m);
  return Error::success();
}

// The err family prints as warn does, then performs normal exit. Expose that
// exit before installing runtime shutdown, including calls through pointers.
static void lowerErrorExits(Module &m) {
  for (auto names : {std::pair{"err", "warn"}, {"errx", "warnx"},
                     {"verr", "vwarn"}, {"verrx", "vwarnx"}}) {
    Function *f = m.getFunction(names.first);
    if (!f || !f->isDeclaration() || f->arg_empty() ||
        !f->getArg(0)->getType()->isIntegerTy(32))
      continue;
    FunctionCallee terminate = m.getOrInsertFunction("exit", Type::getVoidTy(m.getContext()),
                                                    Type::getInt32Ty(m.getContext()));
    if (Function *adapter = m.getFunction("__vereda_global_exit"))
      terminate = adapter;
    SmallVector<CallInst *, 4> calls;
    for (User *u : f->users())
      if (auto *c = dyn_cast<CallInst>(u); c && c->getCalledOperand() == f)
        calls.push_back(c);
    if (calls.empty())
      continue;

    // libc does not call a program-defined warn. Give its diagnostic a
    // fresh declaration even if the public name is an alias or gets
    // pruned between the two rounds of lowering.
    auto *type = FunctionType::get(Type::getVoidTy(m.getContext()),
                                   f->getFunctionType()->params().drop_front(), f->isVarArg());
    Function *diagnostic = Function::Create(type, Function::ExternalLinkage,
                                             Twine("__vereda_") + names.second, m);
    diagnostic->addFnAttr("vereda.diagnostic", names.second);
    for (CallInst *c : calls) {
      IRBuilder<> b(c);
      SmallVector<Value *, 4> args;
      for (unsigned i = 1; i < c->arg_size(); ++i)
        args.push_back(c->getArgOperand(i));
      b.CreateCall(diagnostic, args);
      b.CreateCall(terminate, {c->getArgOperand(0)});
      c->eraseFromParent();
    }
  }
}

using Initializer = std::pair<uint64_t, Constant *>;

// An ELF section can register callbacks without an llvm.global_ctors entry.
// Keep the data itself intact. Only LLVM retention lists may refer to it,
// since an earlier callback could otherwise overwrite a later registration.
static void appendInitArrays(Module &m, SmallVectorImpl<Initializer> &ctors) {
  // Module assembly can contribute slots without creating a global.
  for (const auto &fragment : m.getModuleInlineAsm())
    for (StringRef name : {".init_array", ".preinit_array", ".fini_array", ".ctors", ".dtors"})
      if (StringRef(fragment.Asm).contains(name))
        throw Unsupported("module-level assembly");

  SmallDenseSet<uint64_t, 8> priorities;
  for (const auto &ctor : ctors)
    priorities.insert(ctor.first);
  for (GlobalObject &object : m.global_objects()) {
    StringRef section = object.getSection();
    if (!section.consume_front("."))
      continue;
    StringRef kind = section.split('.').first;
    if (is_contained<StringRef>({"preinit_array", "fini_array", "ctors", "dtors"}, kind))
      throw Unsupported("unsupported runtime section ." + section.str());
    if (kind != "init_array")
      continue;
    unsigned priority = 65535;
    if (section.consume_front("init_array.") &&
        (section.getAsInteger(10, priority) || priority > 65535))
      throw Unsupported("unsupported .init_array priority");
    // Equal priorities in different registrations depend on linker order.
    // Over-alignment can insert padding that the loader calls as a pointer.
    if (!priorities.insert(priority).second)
      throw Unsupported("ambiguous .init_array order");
    auto *g = dyn_cast<GlobalVariable>(&object);
    if (!m.getTargetTriple().isOSBinFormatELF() || !g || !g->hasUniqueInitializer() ||
        g->isThreadLocal() || g->hasComdat() || g->getAddressSpace() ||
        g->getAlign().valueOrOne().value() > m.getDataLayout().getPointerSize())
      throw Unsupported("unsupported .init_array storage");
    for (User *u : g->users()) {
      auto *list = dyn_cast<ConstantArray>(u);
      if (!list || !all_of(list->users(), [](User *user) {
            auto *v = dyn_cast<GlobalVariable>(user);
            return v && (v->getName() == "llvm.used" || v->getName() == "llvm.compiler.used");
          }))
        throw Unsupported("observable .init_array storage");
    }
    auto append = [&](Value *v) {
      auto *f = dyn_cast<Function>(v);
      if (!f || f->isDeclarationForLinker() || f->getCallingConv() != CallingConv::C ||
          !f->getReturnType()->isVoidTy() || f->isVarArg() || f->getAddressSpace())
        throw Unsupported("unsupported .init_array callback");
      for (Argument &arg : f->args())
        if (arg.getArgNo() == 0 ? !arg.getType()->isIntegerTy(32)
                                : arg.getType() != PointerType::getUnqual(m.getContext()))
          throw Unsupported("unsupported .init_array argument");
      ctors.emplace_back(priority, f);
    };
    if (auto *array = dyn_cast<ConstantArray>(g->getInitializer())) {
      for (Value *v : array->operands())
        append(v);
    } else {
      append(g->getInitializer());
    }
  }
}

// Materialise the runtime entry before any reachability or termination audit.
// Keep the public signature so argv initialisation and --function still select
// the same entry. Inline the source main so induction sees its loops directly.
static CallInst *lowerGlobalInitializers(Module &m, StringRef entry) {
  Function *main = m.getFunction("main");
  if (entry != "main" || !main || main->isDeclaration())
    return nullptr;
  auto read = [&](StringRef name) {
    SmallVector<Initializer, 8> list;
    if (GlobalVariable *g = m.getGlobalVariable(name)) {
      if (g->hasInitializer()) {
        Constant *array = g->getInitializer();
        for (unsigned i = 0; i < array->getType()->getArrayNumElements(); ++i) {
          Constant *item = array->getAggregateElement(i);
          auto *priority = dyn_cast<ConstantInt>(item->getAggregateElement(0u));
          Constant *callee = item->getAggregateElement(1u);
          if (!priority || !callee)
            throw Unsupported("malformed global initializer list");
          if (!callee->isNullValue())
            list.emplace_back(priority->getZExtValue(), callee);
        }
      }
      g->eraseFromParent();
    }
    if (name == "llvm.global_ctors")
      appendInitArrays(m, list);
    llvm::stable_sort(list, [](const Initializer &a, const Initializer &b) {
      return a.first < b.first;
    });
    return list;
  };
  auto ctors = read("llvm.global_ctors");
  auto dtors = read("llvm.global_dtors");
  if (ctors.empty() && dtors.empty())
    return nullptr;
  main->setName("__vereda_source_main");
  SmallVector<Type *, 3> parameters(main->getFunctionType()->params());
  bool ctorArguments = llvm::any_of(ctors, [](const Initializer &i) {
    auto *f = dyn_cast<Function>(i.second->stripPointerCasts());
    return f && !f->arg_empty();
  });
  if (ctorArguments)
    while (parameters.size() < 3)
      parameters.push_back(parameters.empty() ? static_cast<Type *>(Type::getInt32Ty(m.getContext()))
                                             : PointerType::getUnqual(m.getContext()));
  Function *root = Function::Create(FunctionType::get(main->getReturnType(), parameters,
      main->isVarArg()), main->getLinkage(), "main", m);
  DebugLoc start, returned;
  if (DISubprogram *sp = main->getSubprogram()) {
    root->setSubprogram(cast<DISubprogram>(MDNode::replaceWithDistinct(sp->clone())));
    start = DILocation::get(m.getContext(), sp->getLine(), 0, root->getSubprogram());
    for (BasicBlock &bb : *main)
      if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()); ret && ret->getDebugLoc()) {
        returned = DILocation::get(m.getContext(), ret->getDebugLoc().getLine(),
            ret->getDebugLoc().getCol(), root->getSubprogram());
        break;
      }
  }
  if (!returned)
    returned = start;
  root->setCallingConv(main->getCallingConv());
  IRBuilder<> b(BasicBlock::Create(m.getContext(), "entry", root));
  auto *voidFn = FunctionType::get(b.getVoidTy(), false);
  b.SetCurrentDebugLocation(start);
  for (auto [priority, callee] : ctors) {
    auto *f = dyn_cast<Function>(callee->stripPointerCasts());
    if (!f || f->arg_size() > 3)
      throw Unsupported("unsupported constructor signature");
    SmallVector<Value *, 3> arguments;
    for (unsigned i = 0; i < f->arg_size(); ++i) {
      Value *a = root->getArg(i);
      Type *ty = f->getArg(i)->getType();
      if (a->getType() != ty) {
        if (a->getType()->isIntegerTy() && ty->isIntegerTy())
          a = b.CreateIntCast(a, ty, true);
        else if (a->getType()->isPointerTy() && ty->isPointerTy())
          a = b.CreatePointerCast(a, ty);
        else
          throw Unsupported("unsupported constructor argument");
      }
      arguments.push_back(a);
    }
    b.CreateCall(f->getFunctionType(), callee, arguments);
  }
  SmallVector<Value *, 3> args;
  for (unsigned i = 0; i < main->arg_size(); ++i)
    args.push_back(root->getArg(i));
  CallInst *call = b.CreateCall(main, args);
  call->setCallingConv(main->getCallingConv());
  b.SetCurrentDebugLocation(returned);
  if (root->getReturnType()->isVoidTy())
    b.CreateRetVoid();
  else
    b.CreateRet(call);

  // Insert after the atexit runner (added later), before actual termination.
  // Keep the sites explicit until atexit insertion, then inline the adapter.
  if (!dtors.empty()) {
    Function *finish = Function::Create(voidFn, GlobalValue::InternalLinkage,
                                        "__vereda_global_dtors", m);
    auto *started = new GlobalVariable(m, b.getInt1Ty(), false,
        GlobalValue::InternalLinkage, b.getFalse(), "__vereda_dtors_started");
    BasicBlock *begin = BasicBlock::Create(m.getContext(), "entry", finish);
    BasicBlock *run = BasicBlock::Create(m.getContext(), "run", finish);
    BasicBlock *done = BasicBlock::Create(m.getContext(), "done", finish);
    IRBuilder<> d(begin);
    d.SetCurrentDebugLocation(returned);
    d.CreateCondBr(d.CreateLoad(d.getInt1Ty(), started), done, run);
    d.SetInsertPoint(run);
    // The entire fini array is one runtime handler. A nested exit abandons
    // its suspended invocation; it must not restart or resume the array.
    d.CreateStore(d.getTrue(), started);
    for (auto it = dtors.rbegin(); it != dtors.rend(); ++it)
      d.CreateCall(voidFn, it->second);
    d.CreateBr(done);
    d.SetInsertPoint(done);
    d.CreateRetVoid();
    SmallVector<ReturnInst *, 4> returns;
    for (BasicBlock &bb : *root)
      if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
        returns.push_back(ret);
    for (ReturnInst *ret : returns)
      CallInst::Create(finish, "", ret->getIterator())->setDebugLoc(returned);

    // Redirect every use, including function pointers. The only remaining
    // call of the library exit is in this adapter, where the existing exit
    // model and atexit insertion still see it.
    if (Function *exit = m.getFunction("exit"); exit && exit->isDeclaration()) {
      Function *adapter = Function::Create(exit->getFunctionType(),
          GlobalValue::InternalLinkage, "__vereda_global_exit", m);
      adapter->setCallingConv(exit->getCallingConv());
      exit->replaceAllUsesWith(adapter);
      IRBuilder<> e(BasicBlock::Create(m.getContext(), "entry", adapter));
      e.CreateCall(finish);
      SmallVector<Value *, 1> status;
      for (Argument &a : adapter->args())
        status.push_back(&a);
      e.CreateCall(exit, status)->setCallingConv(exit->getCallingConv());
      e.CreateUnreachable();
    }
  }
  return call;
}

// When the program calls atexit or on_exit, the models' __vereda_atexit_run,
// which calls the handlers they registered, runs before each call of exit and
// each return of the entry function (C17 7.22.4.4p3, 5.1.2.2.3), with the
// status on_exit's handlers are given. _Exit and abort run none, and
// quick_exit those of at_quick_exit alone (7.22.4.7p2). Before linkModels,
// which then brings in the models.
static void runExitHandlers(Module &m, StringRef entry) {
  auto registers = [&](StringRef name) {
    Function *f = m.getFunction(name);
    return f && f->isDeclaration() && !f->use_empty();
  };
  Function *f = m.getFunction(entry);
  if (!f || f->isDeclaration())
    return;
  auto callsOf = [&](StringRef name) {
    SmallVector<CallInst *, 4> calls;
    for (Function &g : m)
      for (Instruction &i : instructions(g))
        if (auto *c = dyn_cast<CallInst>(&i))
          if (Function *callee = calledFunction(*c);
              callee && callee->isDeclaration() && callee->getName() == name)
            calls.push_back(c);
    return calls;
  };
  Type *voidTy = Type::getVoidTy(m.getContext()), *i32 = Type::getInt32Ty(m.getContext());
  if (registers("at_quick_exit")) {
    FunctionCallee run = m.getOrInsertFunction("__vereda_quick_exit_run", voidTy);
    for (CallInst *c : callsOf("quick_exit"))
      CallInst::Create(run, "", c->getIterator())->setDebugLoc(c->getDebugLoc());
  }
  if (!registers("atexit") && !registers("on_exit"))
    return;
  FunctionCallee run = m.getOrInsertFunction("__vereda_atexit_run", voidTy, i32);
  auto runAt = [&](BasicBlock::iterator at, Value *status, DebugLoc loc) {
    if (!status || status->getType() != i32) { // a void main leaves any status
      auto *any = CallInst::Create(m.getOrInsertFunction("__VERIFIER_nondet_int", i32), "", at);
      any->setDebugLoc(loc);
      status = any;
    }
    CallInst::Create(run, {status}, "", at)->setDebugLoc(loc);
  };
  Function *dtors = m.getFunction("__vereda_global_dtors");
  Function *exitAdapter = m.getFunction("__vereda_global_exit");
  for (CallInst *c : callsOf("exit"))
    if (c->getFunction() != exitAdapter)
      runAt(c->getIterator(), c->arg_empty() ? nullptr : c->getArgOperand(0), c->getDebugLoc());
  if (!dtors) {
    for (BasicBlock &bb : *f)
      if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
        runAt(ret->getIterator(), ret->getReturnValue(), ret->getDebugLoc());
    return;
  }
  SmallVector<CallInst *, 4> finishes;
  for (User *u : dtors->users())
    if (auto *c = dyn_cast<CallInst>(u))
      finishes.push_back(c);
  for (CallInst *c : finishes) {
    Value *status = nullptr;
    if (Function *g = c->getFunction(); g == exitAdapter)
      status = g->arg_empty() ? nullptr : g->getArg(0);
    else if (auto *ret = dyn_cast<ReturnInst>(c->getParent()->getTerminator()))
      status = ret->getReturnValue();
    runAt(c->getIterator(), status, c->getDebugLoc());
    // A destructor can register another exit handler. The runtime drains
    // those registrations after the finalizer list has returned too.
    runAt(std::next(c->getIterator()), status, c->getDebugLoc());
  }
}

static void pruneUnreachable(Module &m, StringRef entry);
static void markInsideGlobals(Module &m, StringRef entry);

// Prepares a program that can send itself a signal for the models of
// models/signal.c (C17 7.14, POSIX 2.4). Its calls of signal, sigaction, raise
// and kill go to the models. A call that makes a signal arrive later, changes
// the signal mask or ends in abort gets a call of a model in front, which
// answers UNKNOWN where a handler could run that the walk would miss. A
// program that installs a handler and sends nothing is left alone: a signal
// from outside is not considered. First of all, as glibc declares raise a leaf
// function, which would let a pass keep a global's value across a handler.
static void modelSignals(Module &m, StringRef entry) {
  auto calls = [&](StringRef name) {
    SmallVector<CallInst *, 4> found;
    if (Function *f = m.getFunction(name); f && f->isDeclaration())
      for (User *u : f->users())
        if (auto *c = dyn_cast<CallInst>(u); c && c->getCalledOperand() == f)
          found.push_back(c);
    return found;
  };
  auto used = [&](StringRef name) {
    Function *f = m.getFunction(name);
    return f && f->isDeclaration() && !f->use_empty();
  };
  static constexpr const char *installers[] = {"signal", "bsd_signal", "ssignal", "sysv_signal",
                                               "__sysv_signal", "sigset", "sigaction"};
  // Code the program never runs sends nothing.
  if (any_of(installers, used))
    pruneUnreachable(m, entry);
  // The signals that may have a handler of the program, by number less one. A
  // handler read from memory is a function of the program only if one's address
  // is kept somewhere, not just called or given to a library function.
  auto isInstaller = [](const Function &f) { return ir::isSignalInstaller(f.getName()); };
  bool kept = any_of(m, [&](Function &f) {
    return !f.isDeclaration() && any_of(f.uses(), [&](Use &u) {
      auto *c = dyn_cast<CallBase>(u.getUser());
      Function *callee = c ? c->getCalledFunction() : nullptr;
      return !c || (!c->isCallee(&u) &&
                    (!callee || !callee->isDeclaration() || isInstaller(*callee)));
    });
  });
  uint64_t handled = 0;
  for (StringRef name : installers) {
    if (!used(name) || !kept)
      continue;
    if (!m.getFunction(name)->hasNUses(calls(name).size()))
      handled = ~0ull; // called through a pointer
    for (CallInst *c : calls(name)) {
      if (c->arg_size() < 2)
        continue;
      if (auto *h = dyn_cast<Constant>(c->getArgOperand(1)->stripPointerCasts());
          h && isDisposition(h))
        continue;
      auto *s = dyn_cast<ConstantInt>(c->getArgOperand(0));
      if (!s)
        handled = ~0ull;
      else if (s->getValue().uge(1) && s->getValue().ule(64))
        handled |= 1ull << (s->getZExtValue() - 1);
    }
  }
  auto handles = [&](int s) { return handled >> (s - 1) & 1; };

  LLVMContext &ctx = m.getContext();
  Type *i32 = Type::getInt32Ty(ctx);
  auto before = [&](CallInst *c, StringRef model, ArrayRef<Value *> args) {
    SmallVector<Type *, 4> types;
    for (Value *a : args)
      types.push_back(a->getType());
    CallInst::Create(m.getOrInsertFunction(
                         model, FunctionType::get(Type::getVoidTy(ctx), types, false)),
                     args, "", c->getIterator())
        ->setDebugLoc(c->getDebugLoc());
  };
  bool sends = used("raise") || used("gsignal") || used("kill") || used("pthread_kill");

  // Calls after which a signal arrives at some later point.
  static constexpr std::pair<const char *, int> later[] = {
      {"alarm", SIGALRM},        {"ualarm", SIGALRM},      {"setitimer", SIGALRM},
      {"setitimer", SIGVTALRM},  {"setitimer", SIGPROF},   {"timer_create", SIGALRM},
      {"fork", SIGCHLD},         {"vfork", SIGCHLD},       {"system", SIGCHLD},
      {"popen", SIGCHLD},        {"posix_spawn", SIGCHLD}, {"posix_spawnp", SIGCHLD}};
  for (auto [name, s] : later)
    if (handles(s))
      for (CallInst *c : calls(name)) {
        auto *time = c->arg_empty() ? nullptr : dyn_cast<Constant>(c->getArgOperand(0));
        if (StringRef(name).ends_with("alarm") && time && time->isNullValue())
          continue; // cancels the alarm
        before(c, "__vereda_signal_arm", {ConstantInt::get(i32, s)});
        sends = true;
      }
  // The same, with the argument that is the signal.
  static constexpr std::pair<const char *, unsigned> numbered[] = {
      {"sigqueue", 1}, {"killpg", 1}, {"tgkill", 2},
      {"tkill", 1},    {"pthread_sigqueue", 1}, {"pidfd_send_signal", 1}};
  for (auto [name, n] : numbered)
    if (handled)
      for (CallInst *c : calls(name))
        if (c->arg_size() > n && c->getArgOperand(n)->getType() == i32) {
          before(c, "__vereda_signal_arm", {c->getArgOperand(n)});
          sends = true;
        }
  // Calls that take a sigevent, which may ask for a signal or a thread: the
  // model and the arguments it is given.
  static constexpr struct {
    const char *name, *model;
    unsigned first, count;
  } events[] = {{"aio_read", "__vereda_sigevent_aio", 0, 1},
                {"aio_read64", "__vereda_sigevent_aio", 0, 1},
                {"aio_write", "__vereda_sigevent_aio", 0, 1},
                {"aio_write64", "__vereda_sigevent_aio", 0, 1},
                {"aio_fsync", "__vereda_sigevent_aio", 1, 1},
                {"aio_fsync64", "__vereda_sigevent_aio", 1, 1},
                {"lio_listio", "__vereda_sigevent_lio", 0, 4},
                {"lio_listio64", "__vereda_sigevent_lio", 0, 4},
                {"getaddrinfo_a", "__vereda_sigevent_gai", 0, 4}};
  for (auto &e : events)
    for (CallInst *c : calls(e.name))
      if (c->arg_size() >= e.first + e.count) {
        SmallVector<Value *, 4> args(drop_begin(c->args(), e.first));
        before(c, e.model, args);
        sends = true;
      }
  if (handles(SIGABRT)) {
    for (CallInst *c : calls("abort")) {
      before(c, "__vereda_signal_abort", {});
      sends = true;
    }
    for (Function &f : m)
      if (f.isDeclaration() && isAssertFail(f.getName(), f.arg_size()))
        for (CallInst *c : calls(f.getName())) {
          before(c, "__vereda_signal_assert", {});
          sends = true;
        }
  }
  if (!sends)
    return;
  for (StringRef name : {"sigprocmask", "pthread_sigmask", "sigsuspend", "sigpending", "sigwait",
                         "sigwaitinfo", "sigtimedwait", "sighold", "sigrelse", "sigignore",
                         "sigset", "sigpause", "__sigpause", "sigblock", "sigsetmask", "signalfd",
                         "sigvec", "sigreturn", "setcontext", "swapcontext"})
    for (CallInst *c : calls(name))
      before(c, "__vereda_signal_opaque", {});

  bool forks = used("fork") || used("vfork") || used("clone") || used("syscall");
  auto to = [&](StringRef name, StringRef model) {
    if (!used(name))
      return;
    Function *f = m.getFunction(name);
    for (CallInst *c : calls(name))
      c->setAttributes(AttributeList());
    f->replaceAllUsesWith(m.getOrInsertFunction(model, f->getFunctionType()).getCallee());
  };
  if (used("kill") && !forks)
    to("getpid", "__vereda_getpid");
  to("kill", forks ? "__vereda_kill_forked" : "__vereda_kill");
  to("raise", "__vereda_raise");
  to("gsignal", "__vereda_raise");
  to("pthread_kill", "__vereda_pthread_kill");
  for (StringRef name : {"signal", "bsd_signal", "ssignal"})
    to(name, "__vereda_signal");
  for (StringRef name : {"sysv_signal", "__sysv_signal"})
    to(name, "__vereda_sysv_signal");
  to("sigaction", "__vereda_sigaction");
}

// Defines the function the models send a signal with. While a handler runs, its
// signal waits, which only a handler that sends one can see, or a function it
// calls; sigaction and System V's signal also have flags to follow. Else the
// simple form is enough. Before linkModels.
static void defineSignalSend(Module &m) {
  if (none_of(m, [](Function &f) { return sendsSignal(f.getName()); }))
    return;
  SmallVector<Function *, 16> work;
  SmallPtrSet<Function *, 16> seen;
  for (Function &f : m)
    if (!f.isDeclaration() && f.hasAddressTaken() && seen.insert(&f).second)
      work.push_back(&f);
  bool nested = m.getFunction("__vereda_sigaction") || m.getFunction("__vereda_sysv_signal");
  while (!nested && !work.empty())
    for (Instruction &i : instructions(*work.pop_back_val()))
      if (auto *c = dyn_cast<CallBase>(&i)) {
        Function *g = calledFunction(*c);
        nested |= !g || sendsSignal(g->getName()) || g->getName() == "__vereda_signal_opaque";
        if (g && !g->isDeclaration() && seen.insert(g).second)
          work.push_back(g);
      }
  LLVMContext &ctx = m.getContext();
  auto *type = FunctionType::get(Type::getVoidTy(ctx), {Type::getInt32Ty(ctx)}, false);
  auto *send = Function::Create(type, Function::ExternalLinkage, "__vereda_signal_send", m);
  IRBuilder<> b(BasicBlock::Create(ctx, "", send));
  b.CreateCall(m.getOrInsertFunction(
                   nested ? "__vereda_signal_nested" : "__vereda_signal_direct", type),
               {send->getArg(0)});
  b.CreateRetVoid();
}

// Functions of the C library and POSIX that run a function they are given and
// have no model here, each with the argument that is that function or a
// structure holding it. What they pass to it (a path, a tree node) is not
// modelled, so a call that may run code of the program is marked, and a walk
// that reaches the mark answers UNKNOWN. A function in neither library is
// still taken to call nothing, as SV-COMP's driver tasks expect. signal,
// sigaction and the calls that take a sigevent are modelSignals'.
static void markLibraryCallbacks(Module &m) {
  static constexpr std::pair<const char *, unsigned> takes[] = {
      {"ftw", 1},           {"ftw64", 1},          {"nftw", 1},           {"nftw64", 1},
      {"scandir64", 2},     {"scandir64", 3},      {"scandirat", 2},      {"scandirat", 3},
      {"scandirat64", 2},   {"scandirat64", 3},    {"glob64", 2},         {"fts_open", 2},
      {"tsearch", 2},       {"tfind", 2},          {"tdelete", 2},        {"twalk", 1},
      {"twalk_r", 1},       {"tdestroy", 1},       {"lfind", 4},          {"lsearch", 4},
      {"qsort_r", 3},       {"dl_iterate_phdr", 0}, {"pthread_atfork", 0}, {"pthread_atfork", 1},
      {"pthread_atfork", 2}, {"call_once", 1},     {"thrd_create", 1},    {"tss_create", 1},
      {"makecontext", 1},   {"clone", 0},          {"timer_create", 1},   {"mq_notify", 1},
      {"fopencookie", 2},   {"argp_parse", 0},     {"__cxa_atexit", 0}};
  for (auto [name, n] : takes) {
    Function *f = m.getFunction(name);
    if (!f || !f->isDeclaration())
      continue;
    for (User *u : make_early_inc_range(f->users())) {
      auto *c = dyn_cast<CallInst>(u);
      if (!c || c->getCalledOperand() != f || c->arg_size() <= n)
        continue;
      Value *given = c->getArgOperand(n)->stripPointerCasts();
      auto *library = dyn_cast<Function>(given);
      if (isa<ConstantPointerNull>(given) || (library && library->isDeclaration()))
        continue;
      CallInst::Create(m.getOrInsertFunction("__vereda_callback_unsupported",
                                             Type::getVoidTy(m.getContext())),
                       "", c->getIterator())
          ->setDebugLoc(c->getDebugLoc());
    }
  }
}

// A call to a bodyless ioctl whose third argument is a pointer goes to the
// models' __vereda_ioctl, which checks and writes what the request says
// (#720). A variadic model cannot tell a pointer from an integer argument
// (FICLONE passes a descriptor) or see that there is none (_IO requests),
// so the other calls stay bodyless, as before. Before linkModels.
static void redirectIoctl(Module &m) {
  Function *ioctl = m.getFunction("ioctl");
  if (!ioctl || !ioctl->isDeclaration())
    return;
  LLVMContext &ctx = m.getContext();
  Type *i32 = Type::getInt32Ty(ctx), *ptr = PointerType::getUnqual(ctx),
       *request = m.getDataLayout().getIntPtrType(ctx);
  for (User *u : make_early_inc_range(ioctl->users()))
    if (auto *c = dyn_cast<CallInst>(u);
        c && c->getCalledOperand() == ioctl && c->getType() == i32 && c->arg_size() == 3 &&
        c->getArgOperand(0)->getType() == i32 && c->getArgOperand(1)->getType() == request &&
        c->getArgOperand(2)->getType() == ptr) {
      c->setCalledFunction(m.getOrInsertFunction("__vereda_ioctl", i32, i32, request, ptr));
      c->setTailCallKind(CallInst::TCK_None);
    }
}

// The walker resolves the global in the executing thread's memory state.
// It checks for address escape before using this representation with threads.
static void dropThreadLocalAddresses(Module &m) {
  for (Function &f : m)
    if (f.getIntrinsicID() == Intrinsic::threadlocal_address)
      for (User *u : make_early_inc_range(f.users())) {
        auto *c = cast<CallInst>(u);
        c->replaceAllUsesWith(c->getArgOperand(0));
        c->eraseFromParent();
      }
}

// The address of a symbol the program only declares, weakly, is null unless a
// library outside the program defines it. Each such symbol gets a constant of
// unknown value that says whether one does, and every use of the address
// becomes a choice between the symbol and null by that constant, so that all
// uses in a run agree. The symbol itself becomes an ordinary external one,
// whose address is not null. Runs before any pass or analysis, none of which
// then meets an extern_weak symbol. A C library symbol is always defined.
static void resolveWeakDeclarations(Module &m, StringRef modelsDir, StringRef entry,
                                    bool checkTargets) {
  SmallVector<Constant *, 4> weak;
  for (GlobalObject &g : m.global_objects())
    if (g.hasExternalWeakLinkage())
      weak.push_back(&g);
  if (weak.empty())
    return;
  dropThreadLocalAddresses(m); // the intrinsic takes only a global
  StringSet<> models = modelled(modelsDir, m.getDataLayout(), /*variables=*/true);
  TargetLibraryInfoImpl library(m.getTargetTriple());
  erase_if(weak, [&](Constant *c) {
    auto *g = cast<GlobalObject>(c);
    g->setLinkage(GlobalValue::ExternalLinkage);
    StringRef name = g->getName();
    LibFunc known;
    return models.contains(name) ||
           (isa<Function>(g) &&
            (library.getLibFunc(name, known) || name.starts_with("__VERIFIER_") ||
             name.starts_with("__vereda_") || name.starts_with("pthread_") ||
             is_contained<StringRef>({"reach_error", "__assert_fail"}, name)));
  });

  if (weak.empty())
    return;

  // Assembly names an object without an IR use.
  std::string assembly;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i); call && call->isInlineAsm())
        assembly += asmText(*call) + "\n";
  // Whether nothing that runs can read g: every chain of its users ends in
  // private globals or in the compiler's retention list. A function, an alias,
  // a global another module or the loader sees, and assembly can all read it.
  auto unread = [&](const GlobalVariable &g) {
    if (!m.getModuleInlineAsm().empty())
      return false;
    SmallSetVector<const Constant *, 8> holders;
    holders.insert(&g);
    for (unsigned i = 0; i < holders.size(); ++i) {
      if (auto *held = dyn_cast<GlobalValue>(holders[i])) {
        auto *var = dyn_cast<GlobalVariable>(held);
        if (var && compilerRetentionList(*var))
          continue;
        if (!var || !var->hasLocalLinkage() || runsAtLoad(*var) ||
            StringRef(assembly).contains(GlobalValue::dropLLVMManglingEscape(var->getName())))
          return false;
      }
      for (const User *user : holders[i]->users()) {
        auto *holder = dyn_cast<Constant>(user);
        if (!holder)
          return false;
        holders.insert(holder);
      }
    }
    return true;
  };

  // An initializer cannot choose, so the entry function stores the parts that
  // hold such an address before anything else runs. A global nothing reads
  // keeps its initializer.
  std::function<bool(Constant *)> refers = [&](Constant *c) {
    return is_contained(weak, c) ||
           (!isa<GlobalValue>(c) &&
            any_of(c->operands(), [&](Value *v) {
              auto *op = dyn_cast<Constant>(v); // a blockaddress holds a block
              return op && refers(op);
            }));
  };
  Function *start = m.getFunction(entry);
  for (GlobalVariable &g : m.globals()) {
    if (!g.hasInitializer() || g.getName().starts_with("llvm.") || !refers(g.getInitializer()) ||
        unread(g))
      continue;
    if (!start || start->isDeclaration())
      continue; // nothing runs
    if (g.isThreadLocal() || !start->use_empty())
      throw Unsupported("undefined weak symbol in the initializer of " + g.getName().str());
    g.setConstant(false);
    IRBuilder<> b(&*start->getEntryBlock().getFirstInsertionPt());
    b.SetCurrentDebugLocation(DebugLoc()); // no source line: not a store to show
    std::function<void(Constant *, Value *)> store = [&](Constant *c, Value *at) {
      if (!refers(c))
        return;
      if (!isa<ConstantAggregate>(c)) {
        b.CreateStore(c, at);
        return;
      }
      for (unsigned i = 0; i < c->getNumOperands(); ++i)
        store(cast<Constant>(c->getOperand(i)),
              b.CreateConstInBoundsGEP2_32(c->getType(), at, 0, i));
    };
    store(g.getInitializer(), &g);
  }

  convertUsersOfConstantsToInstructions(weak);
  for (Constant *symbol : weak) {
    Type *byte = Type::getInt8Ty(m.getContext());
    auto *defined = new GlobalVariable(m, byte, /*isConstant=*/true, GlobalValue::ExternalLinkage,
                                       nullptr, "__vereda_defined." + symbol->getName());
    DenseMap<Function *, Value *> addresses;
    for (Use &use : make_early_inc_range(symbol->uses())) {
      auto *user = dyn_cast<Instruction>(use.getUser());
      if (!user)
        continue;
      Value *&address = addresses[user->getFunction()];
      if (!address) {
        IRBuilder<> b(&*user->getFunction()->getEntryBlock().getFirstInsertionPt());
        b.SetCurrentDebugLocation(DebugLoc());
        address = b.CreateSelect(b.CreateIsNotNull(b.CreateLoad(byte, defined)), symbol,
                                 Constant::getNullValue(symbol->getType()));
      }
      auto *call = dyn_cast<CallBase>(user);
      if (!call || !call->isCallee(&use)) {
        use.set(address);
        continue;
      }
      // The call stays direct; one of a null pointer does not return.
      IRBuilder<> b(call);
      if (checkTargets)
        b.CreateCall(m.getOrInsertFunction("__vereda_check_call", b.getVoidTy(),
                                           address->getType()),
                     {address});
      b.CreateCall(m.getOrInsertFunction("__VERIFIER_assume", b.getVoidTy(), b.getInt32Ty()),
                   {b.CreateZExt(b.CreateIsNotNull(address), b.getInt32Ty())});
    }
  }
}

// Rust's C main passes the source main to std::rt::lang_start. Verify that
// function directly rather than the unavailable runtime's startup machinery.
static void lowerRustMain(Module &m) {
  Function *main = m.getFunction("main");
  if (!main)
    return;
  for (BasicBlock &bb : *main)
    for (Instruction &inst : make_early_inc_range(bb)) {
      auto *call = dyn_cast<CallInst>(&inst);
      Function *start = call ? call->getCalledFunction() : nullptr;
      if (!start || !StringRef(llvm::demangle(start->getName().str())).starts_with("std::rt::lang_start::<") ||
          call->arg_empty())
        continue;
      auto *entry = dyn_cast<Function>(call->getArgOperand(0)->stripPointerCasts());
      if (!entry || !entry->arg_empty())
        continue;
      IRBuilder<> builder(call);
      builder.CreateCall(entry);
      call->replaceAllUsesWith(Constant::getNullValue(call->getType()));
      call->eraseFromParent();
    }
}

// rustc mangles the allocator shims (__rust_alloc and the rest) as
// __rustc::__rust_alloc with a hash that depends on the compiler build;
// give them their plain names so models/rust.c defines them.
static void renameRustShims(Module &m) {
  for (Function &f : m) {
    if (!f.isDeclaration() || !f.getName().starts_with("_R"))
      continue;
    char *raw = llvm::rustDemangle(f.getName());
    StringRef name = raw ? StringRef(raw) : "";
    if (name.consume_front("__rustc::") && name.starts_with("__rust_"))
      f.setName(name);
    std::free(raw);
  }
}

std::string rustSymbol(StringRef name) {
  char *raw = llvm::rustDemangle(name.str());
  std::string symbol = raw ? raw : "";
  std::free(raw);
  // Older rustc uses Itanium-style symbols ending in a Rust hash.
  if (symbol.empty() && name.starts_with("_ZN") && name.size() >= 20 &&
      name.substr(name.size() - 20, 3) == "17h" && name.ends_with("E") &&
      name.substr(name.size() - 17, 16).find_first_not_of("0123456789abcdef") == StringRef::npos)
    symbol = llvm::demangle(name.str());
  return symbol;
}

// The formatting code behind a panic would otherwise stay in the module, each
// of its functions and tables an object an address may name.
static void dropPanicBodies(Module &m) {
  SmallPtrSet<const GlobalObject *, 4> aliased; // an alias needs a definition
  for (const GlobalAlias &alias : m.aliases())
    aliased.insert(alias.getAliaseeObject());
  for (Function &f : m)
    if (!f.isDeclaration() && !aliased.contains(&f) && rustPanic(rustSymbol(f.getName())))
      f.deleteBody();
}

bool runsAtLoad(const GlobalValue &g) {
  StringRef s = isa<GlobalObject>(g) ? cast<GlobalObject>(g).getSection() : "";
  return isa<GlobalIFunc>(g) || g.getName() == "llvm.global_ctors" ||
         g.getName() == "llvm.global_dtors" || s.contains("init_array") ||
         s.contains("fini_array") || s.contains("ctors") || s.contains("dtors");
}

// What roots names, through initializers, function bodies and the text of asm.
static SmallPtrSet<const GlobalValue *, 32> namedFrom(const Module &m,
                                                      ArrayRef<const GlobalValue *> roots) {
  SmallPtrSet<const GlobalValue *, 32> reachable;
  SmallPtrSet<const Constant *, 32> seenConsts;
  SmallVector<const GlobalValue *, 64> work;
  SmallVector<const Constant *, 16> constWork;
  auto mark = [&](const Value *rootVal) {
    auto enqueue = [&](const Value *v) {
      if (auto *gv = dyn_cast<GlobalValue>(v)) {
        if (reachable.insert(gv).second)
          work.push_back(gv);
      } else if (auto *c = dyn_cast<Constant>(v)) {
        if (!isa<ConstantData>(c) && seenConsts.insert(c).second)
          constWork.push_back(c);
      }
    };
    enqueue(rootVal);
    while (!constWork.empty()) {
      const Constant *c = constWork.pop_back_val();
      for (const Use &u : c->operands())
        enqueue(u.get());
    }
  };

  for (const GlobalValue *root : roots)
    mark(root);
  while (!work.empty()) {
    const GlobalValue *gv = work.pop_back_val();
    if (auto *f = dyn_cast<Function>(gv)) {
      if (f->hasPersonalityFn())
        mark(f->getPersonalityFn());
      if (f->hasPrefixData())
        mark(f->getPrefixData());
      if (f->hasPrologueData())
        mark(f->getPrologueData());
      for (const Instruction &inst : instructions(*f))
        for (const Use &u : inst.operands()) {
          mark(u.get());
          // An inline asm names a global only in its text (call f): what it
          // names stays, so that what it calls is known to be defined.
          if (isa<InlineAsm>(u.get())) {
            std::string text = asmText(cast<CallBase>(inst));
            SmallVector<StringRef, 8> names;
            SplitString(text, names, " \t\n\r;,()*$%+-:{}@");
            for (StringRef name : names)
              if (const GlobalValue *named = asmSymbol(m, name))
                mark(named);
          }
        }
    } else if (auto *g = dyn_cast<GlobalVariable>(gv)) {
      if (g->hasInitializer())
        mark(g->getInitializer());
    } else if (auto *a = dyn_cast<GlobalAlias>(gv)) {
      if (const Constant *aliasee = a->getAliasee())
        mark(aliasee);
    } else if (auto *ifunc = dyn_cast<GlobalIFunc>(gv)) {
      if (const Constant *resolver = ifunc->getResolver())
        mark(resolver);
    }
  }
  return reachable;
}

// Marks the globals that no code outside the program can name: outside code
// sees every definition and alias without local linkage, but entry, and
// everything placed in a section or kept by a used list, and so what these
// name. Runs while the module still holds the definitions entry does not
// reach. A global without the mark counts as named outside.
static void markInsideGlobals(Module &m, StringRef entry) {
  SmallVector<const GlobalValue *, 32> roots;
  for (const GlobalValue &g : m.global_values()) {
    auto *object = dyn_cast<GlobalObject>(&g);
    if ((!g.isDeclaration() && !g.hasLocalLinkage() && g.getName() != entry) ||
        (object && object->hasSection()))
      roots.push_back(&g);
  }
  auto outside = namedFrom(m, roots);
  for (GlobalVariable &g : m.globals())
    g.setMetadata("vereda.inside", !g.isDeclaration() && !outside.contains(&g)
                                       ? MDNode::get(m.getContext(), {}) : nullptr);
}

// Drops functions, globals, aliases and ifuncs not reachable from entry
// (plus the module's used lists and what the loader runs) before the passes
// and model linking run.
static void pruneUnreachable(Module &m, StringRef entry) {
  if (entry.empty())
    return;
  Function *root = m.getFunction(entry);
  if (!root || root->isDeclaration())
    return;

  SmallVector<const GlobalValue *, 16> roots;
  roots.push_back(root);
  // Library exits are exposed after indirect-call lowering. Keep their
  // runtime target even when no direct exit currently references it.
  if (Function *exit = m.getFunction("__vereda_global_exit"))
    roots.push_back(exit);
  for (StringRef special : {"llvm.used", "llvm.compiler.used"})
    if (GlobalVariable *g = m.getNamedGlobal(special))
      roots.push_back(g);
  for (GlobalValue &g : m.global_values())
    if (runsAtLoad(g))
      roots.push_back(&g);
  // A C library model linked later may call a library function the program
  // defines, as realloc calls malloc; the program's definition must stay, or
  // the model's or the walker's would replace it.
  TargetLibraryInfoImpl tlii(m.getTargetTriple());
  LibFunc lf;
  for (Function &f : m)
    if (!f.isDeclaration() && !f.hasLocalLinkage() && tlii.getLibFunc(f.getName(), lf))
      roots.push_back(&f);
  // An inline asm that may define a symbol stays, reached or not, so that an
  // asm calling a symbol by name can tell that the program may define it.
  for (Function &f : m)
    if (any_of(instructions(f), [](const Instruction &inst) {
          auto *c = dyn_cast<CallBase>(&inst);
          auto *ia = c ? dyn_cast<InlineAsm>(c->getCalledOperand()) : nullptr;
          return ia && asmMayDefineSymbol(*ia);
        }))
      roots.push_back(&f);

  auto reachable = namedFrom(m, roots);

  SmallVector<Function *, 32> deadFns;
  SmallVector<GlobalVariable *, 32> deadGlobals;
  SmallVector<GlobalAlias *, 8> deadAliases;
  SmallVector<GlobalIFunc *, 4> deadIFuncs;
  for (Function &f : m)
    if (!reachable.contains(&f))
      deadFns.push_back(&f);
  for (GlobalVariable &g : m.globals())
    if (!reachable.contains(&g))
      deadGlobals.push_back(&g);
  for (GlobalAlias &a : m.aliases())
    if (!reachable.contains(&a))
      deadAliases.push_back(&a);
  for (GlobalIFunc &ifunc : m.ifuncs())
    if (!reachable.contains(&ifunc))
      deadIFuncs.push_back(&ifunc);

  for (Function *f : deadFns)
    f->dropAllReferences();
  for (GlobalVariable *g : deadGlobals)
    if (g->hasInitializer())
      g->setInitializer(nullptr);
  for (GlobalAlias *a : deadAliases)
    a->setAliasee(nullptr);
  for (GlobalIFunc *ifunc : deadIFuncs)
    ifunc->setResolver(nullptr);

  for (GlobalAlias *a : deadAliases) {
    a->removeDeadConstantUsers();
    if (a->use_empty())
      a->eraseFromParent();
  }
  for (GlobalIFunc *ifunc : deadIFuncs) {
    ifunc->removeDeadConstantUsers();
    if (ifunc->use_empty())
      ifunc->eraseFromParent();
  }
  for (Function *f : deadFns) {
    f->removeDeadConstantUsers();
    if (f->use_empty())
      f->eraseFromParent();
  }
  for (GlobalVariable *g : deadGlobals) {
    g->removeDeadConstantUsers();
    if (g->use_empty())
      g->eraseFromParent();
  }
}

// Threads trivial i1-phi merge blocks (clang's land.end / lor.end for && and
// ||) whose predecessor supplies a constant boolean, so loops like
// `while (y < 1000 && nondet())` expose `y < 1000` as a direct loop exit to
// SCEV without running full simplifycfg or disturbing witness block names.
static void threadBoolPhis(Module &m) {
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    bool changed = true;
    while (changed) {
      changed = false;
      for (BasicBlock &bb : make_early_inc_range(f)) {
        auto *br = dyn_cast<CondBrInst>(bb.getTerminator());
        if (!br)
          continue;
        auto *phi = dyn_cast<PHINode>(br->getCondition());
        if (!phi || phi->getParent() != &bb || !phi->hasOneUse())
          continue;
        if (&bb.front() != phi || phi->getNextNode() != br)
          continue;
        SmallVector<BasicBlock *, 4> toThread;
        for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
          if (isa<ConstantInt>(phi->getIncomingValue(i)))
            toThread.push_back(phi->getIncomingBlock(i));
        for (BasicBlock *pred : toThread) {
          int idx = phi->getBasicBlockIndex(pred);
          if (idx < 0)
            continue;
          auto *ci = cast<ConstantInt>(phi->getIncomingValue(idx));
          BasicBlock *target = ci->isOne() ? br->getSuccessor(0) : br->getSuccessor(1);
          if (target == &bb || pred == &bb || is_contained(successors(pred), target))
            continue;
          Instruction *term = pred->getTerminator();
          unsigned count = 0;
          for (unsigned s = 0; s < term->getNumSuccessors(); ++s)
            if (term->getSuccessor(s) == &bb)
              ++count;
          if (count != 1)
            continue;
          for (unsigned s = 0; s < term->getNumSuccessors(); ++s)
            if (term->getSuccessor(s) == &bb)
              term->setSuccessor(s, target);
          for (PHINode &tp : target->phis())
            tp.addIncoming(tp.getIncomingValueForBlock(&bb), pred);
          phi->removeIncomingValue(idx, /*DeletePHIIfEmpty=*/false);
          changed = true;
        }
        if (phi->getNumIncomingValues() == 0) {
          for (BasicBlock *succ : successors(&bb))
            succ->removePredecessor(&bb);
          bb.eraseFromParent();
          changed = true;
        } else if (phi->getNumIncomingValues() == 1) {
          br->setCondition(phi->getIncomingValue(0));
          phi->eraseFromParent();
          changed = true;
        }
      }
    }
  }
}

// Tags each alloca with the variable its declare names (debug.h,
// declaredVariable): InstCombine turns a declare into a dbg_value per stored
// value and drops it, leaving nothing on an alloca whose address escapes
// through a store, which the counterexample still names when a pointer
// points into it (#525).
static void tagDeclaredAllocas(Module &m) {
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange()))
        if (auto *a = dyn_cast_or_null<AllocaInst>(d.getAddress());
            a && d.isDbgDeclare() && !d.getExpression()->getNumElements())
          a->setMetadata(DeclaredVariable, MDNode::get(m.getContext(), {d.getVariable()}));
}

// Observations preserve source scalar state, including locals whose next
// source read follows an overwrite. They are not assumptions or checks. Add
// them after safety instrumentation and remove them after optimisation; only
// their SSA operands and declaration records survive for candidate import.
static SmallVector<Function *, 4> keepWitnessLocals(Module &m, bool promotedGlobals = false) {
  SmallVector<Function *, 4> observers;
  DenseMap<Type *, Function *> byType;
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    DominatorTree dt(f);
    LoopInfo loops(dt);
    struct Local {
      AllocaInst *slot;
      DILocalVariable *variable;
      Instruction *declaration;
      DebugLoc location;
    };
    SmallVector<Local, 8> locals;
    SmallPtrSet<AllocaInst *, 8> seen;
    for (Instruction &i : instructions(f))
      for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange()))
        if (auto *a = dyn_cast_or_null<AllocaInst>(d.getAddress());
            d.isDbgDeclare() && a && a->getAllocatedType()->isIntegerTy() &&
            !d.getExpression()->getNumElements() && isAllocaPromotable(a))
          if (seen.insert(a).second)
            locals.push_back({a, d.getVariable(), d.getInstruction(), d.getDebugLoc()});
    if (promotedGlobals)
      for (Instruction &i : instructions(f)) {
        auto *a = dyn_cast<AllocaInst>(&i);
        auto *tag = a ? a->getMetadata("vereda.witness.global") : nullptr;
        if (!a || !a->getAllocatedType()->isIntegerTy() || !isAllocaPromotable(a) ||
            !tag || !seen.insert(a).second)
          continue;
        auto *var = cast<DILocalVariable>(tag->getOperand(0));
        locals.push_back({a, var, a, DILocation::get(m.getContext(), var->getLine(), 0,
                                                   var->getScope())});
      }
    for (Loop *loop : loops.getLoopsInPreorder()) {
      auto *at = &*loop->getHeader()->getFirstInsertionPt();
      IRBuilder<> b(at);
      for (auto [slot, variable, declaration, location] : locals) {
        // A declaration inside the body does not name header state.
        if (!dt.dominates(declaration, at) || declaration == at)
          continue;
        Type *type = slot->getAllocatedType();
        Function *&observer = byType[type];
        if (!observer) {
          observer = Function::Create(FunctionType::get(b.getVoidTy(), {type}, false),
                                      GlobalValue::ExternalLinkage,
                                      "__vereda_observe_local", m);
          observer->setMemoryEffects(MemoryEffects::inaccessibleMemOnly(ModRefInfo::ModRef));
          observer->addFnAttr(Attribute::NoUnwind);
          observer->addFnAttr(Attribute::WillReturn);
          observers.push_back(observer);
        }
        auto *call = b.CreateCall(observer, {b.CreateLoad(type, slot)});
        call->setMetadata("vereda.witness.local", MDNode::get(m.getContext(), variable));
        call->setDebugLoc(location);
      }
    }
  }
  return observers;
}

static void restoreWitnessLocals(Module &m, ArrayRef<Function *> observers) {
  DIBuilder dib(m, true);
  DenseMap<BasicBlock *, Instruction *> anchors;
  for (Function *observer : observers) {
    for (User *user : make_early_inc_range(observer->users())) {
      auto *call = cast<CallInst>(user);
      auto *var = cast<DILocalVariable>(call->getMetadata("vereda.witness.local")->getOperand(0));
      // Put the binding at the header entry. The observed operand is exactly
      // the value read there, even if no ordinary use kept it live.
      auto *&at = anchors[call->getParent()];
      if (!at) {
        // A dedicated, inert anchor separates captured entry bindings from
        // ordinary debug updates of instructions executed inside the header.
        auto insert = call->getParent()->getFirstInsertionPt();
        insert.setHeadBit(true);
        at = new FreezeInst(ConstantInt::getFalse(m.getContext()), "", insert);
        at->setMetadata("vereda.witness.entry", MDNode::get(m.getContext(), {}));
      }
      dib.insertDbgValueIntrinsic(call->getArgOperand(0), var, dib.createExpression(),
                                  call->getDebugLoc().get(), at->getIterator());
      call->eraseFromParent();
    }
    observer->eraseFromParent();
  }
  dib.finalize();
}

// Preserve byte-copy provenance through SROA and InstCombine. Turning a
// memcpy into integer loads and stores loses which bytes held a pointer;
// this matters for the tracked-heap-block rule even in character storage.
// Hide transfer intrinsics from those passes and restore them afterwards.
static SmallVector<std::pair<Function *, std::string>, 4> keepMemoryTransfers(Module &m) {
  SmallVector<std::pair<Function *, std::string>, 4> saved;
  for (Function &f : m) {
    // A plain library call can become a fresh transfer intrinsic during
    // InstCombine, after the original intrinsics have been hidden.
    if (f.isDeclaration() && (f.getName() == "memcpy" || f.getName() == "memmove"))
      for (User *u : f.users())
        if (auto *c = dyn_cast<CallBase>(u); c && calledFunction(*c) == &f)
          c->addFnAttr(Attribute::NoBuiltin);
    if (f.getIntrinsicID() == Intrinsic::memcpy || f.getIntrinsicID() == Intrinsic::memmove ||
        f.getIntrinsicID() == Intrinsic::memcpy_inline) {
      saved.push_back({&f, f.getName().str()});
      f.setName("__vereda_keep_" + f.getName());
    }
  }
  return saved;
}

// --error-label: a call to the bodyless __vereda_error_label, a failed
// check for the walker, at each debug label record named label, as ESBMC's
// assert(false) at the C label. It goes before the instruction the record
// is attached to, at the label's location.
static void markErrorLabels(Module &m, StringRef label) {
  SmallVector<std::pair<Instruction *, DebugLoc>, 1> at;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      for (DbgRecord &r : i.getDbgRecordRange())
        if (auto *l = dyn_cast<DbgLabelRecord>(&r); l && l->getLabel()->getName() == label)
          at.push_back({&i, l->getDebugLoc()});
  if (at.empty())
    return;
  FunctionCallee error =
      m.getOrInsertFunction("__vereda_error_label", Type::getVoidTy(m.getContext()));
  for (auto &[i, loc] : at)
    CallInst::Create(error, "", i->getIterator())->setDebugLoc(loc);
}

// Turns a scalar global that only the entry function uses into a local of
// it, so that mem2reg and SCEV see a loop over a global counter as they see
// one over a local, and its array loop is summarised (#380, cause 5). Sound
// only when nothing else can see the global: every use is a plain load or
// store of its whole value in the entry function, which nothing calls (C
// allows calling main), so no other function, constructor, destructor,
// atexit handler or thread reaches it; the module has no inline assembly,
// which names globals without a use; and no call in the entry function
// returns twice. The initial value is stored at the entry. Runs after
// linkModels, so that a model using a global of the same name still shares it.
// With memtrack, a pointer stays global (load.h), and so does an integer that
// may hold an address: both keep a heap block reachable after the return.
static bool promoteEntryGlobals(Module &m, StringRef entry, bool memtrack, bool witness) {
  Function *f = m.getFunction(entry);
  if (!f || f->isDeclaration() || !f->use_empty() || !m.getModuleInlineAsm().empty())
    return false;
  for (Function &g : m)
    for (Instruction &i : instructions(g))
      if (auto *c = dyn_cast<CallBase>(&i);
          c && (c->isInlineAsm() || (&g == f && c->hasFnAttr(Attribute::ReturnsTwice))))
        return false;
  auto plainUse = [f](User *u, GlobalVariable &g) {
    Type *ty = g.getValueType();
    if (auto *l = dyn_cast<LoadInst>(u))
      return l->getFunction() == f && l->isSimple() && l->getType() == ty;
    if (auto *s = dyn_cast<StoreInst>(u))
      return s->getFunction() == f && s->isSimple() && s->getPointerOperand() == &g &&
             s->getValueOperand() != &g && s->getValueOperand()->getType() == ty;
    return false;
  };
  std::optional<AddressIntegers> addresses;
  if (memtrack)
    addresses.emplace(m).addLoads(m);
  auto holdsAddress = [&](User *u) {
    auto *s = dyn_cast<StoreInst>(u);
    return s && addresses && addresses->contains(s->getValueOperand());
  };
  SmallVector<GlobalVariable *, 4> promoted;
  for (GlobalVariable &g : m.globals()) {
    Type *ty = g.getValueType();
    if (g.hasInitializer() && !g.isConstant() && !g.isThreadLocal() &&
        !g.isExternallyInitialized() && !g.hasSection() &&
        (g.hasLocalLinkage() || g.hasExternalLinkage()) &&
        (ty->isIntegerTy() || (ty->isPointerTy() && !memtrack) || ty->isFloatingPointTy()) &&
        llvm::all_of(g.users(), [&](User *u) { return plainUse(u, g) && !holdsAddress(u); }))
      promoted.push_back(&g);
  }
  // The global's debug variable becomes one of the entry function's. A
  // declaration lets mem2reg also name its header phis, including when
  // incoming stores were sunk to the header. Explicit assignment records
  // retain the source store locations instead of attributing them to line 0.
  DIBuilder dib(m);
  DISubprogram *sp = f->getSubprogram();
  IRBuilder<> b(&*f->getEntryBlock().getFirstInsertionPt());
  for (GlobalVariable *g : promoted) {
    // Outside code could read the global, and an address in it: nothing
    // in the module shows that once it is a local.
    if (!g->hasMetadata("vereda.inside") && any_of(g->users(), [](User *u) {
          auto *s = dyn_cast<StoreInst>(u);
          return s && !isa<ConstantData>(s->getValueOperand());
        }))
      m.getOrInsertNamedMetadata("vereda.outside.stores");
    AllocaInst *a = b.CreateAlloca(g->getValueType(), nullptr, g->getName());
    b.CreateStore(g->getInitializer(), a);
    SmallVector<DIGlobalVariableExpression *, 1> vars;
    g->getDebugInfo(vars);
    if (sp && !vars.empty()) {
      DIGlobalVariable *v = vars[0]->getVariable();
      DILocalVariable *local =
          dib.createAutoVariable(sp, v->getName(), v->getFile(), v->getLine(), v->getType());
      a->setMetadata("vereda.witness.global", MDNode::get(m.getContext(), local));
      DILocation *declared = DILocation::get(m.getContext(), v->getLine(), 0, sp);
      if (witness)
        dib.insertDeclare(a, local, dib.createExpression(),
                          DILocation::get(m.getContext(), 0, 0, sp), b.GetInsertPoint());
      for (User *u : g->users())
        if (auto *s = dyn_cast<StoreInst>(u)) {
          const DILocation *at = s->getDebugLoc() ? s->getDebugLoc().get() : declared;
          // The assignment precedes any records already attached to the next
          // instruction. A plain iterator inserts after those records, reversing
          // this store and the following local assignment when mem2reg erases it.
          auto next = std::next(s->getIterator());
          next.setHeadBit(true);
          dib.insertDbgValueIntrinsic(s->getValueOperand(), local, dib.createExpression(), at,
                                      next);
        }
    }
    g->replaceAllUsesWith(a);
    g->eraseFromParent();
  }
  dib.finalize();
  return !promoted.empty();
}

// Under no-overflow the walker checks Clang's sanitizer traps and handlers
// and Rust's overflow panics. Conservatively count every Rust mangled name.
static bool overflowSite(StringRef n) {
  return n == "llvm.ubsantrap" || n.starts_with("__ubsan_handle_") ||
         n.starts_with("_R") || n.starts_with("_ZN");
}

bool hasOverflowChecks(const Module &m) {
  return any_of(m, [](const Function &f) {
    return !f.use_empty() && overflowSite(f.getName());
  });
}

// These external calls cannot run or register application code. Accept
// definitions only by inspecting their bodies, including linked models.
static bool closedOverflowCall(const CallBase &call) {
  auto *f = call.getCalledFunction();
  if (!f || !isa<CallInst>(call) || call.hasOperandBundles() ||
      call.hasFnAttr(Attribute::ReturnsTwice))
    return false;
  StringRef n = f->getName();
  if (!f->isDeclaration() || isSanitizerTrap(n))
    return true;
  if (f->isIntrinsic())
    return call.hasFnAttr(Attribute::NoCallback) && !n.starts_with("llvm.eh.");
  // The IR pass marks local arrays with a no-op declaration. It cannot
  // register callbacks or reach another overflow check.
  if (n == "__vereda_uninitialised" && call.arg_size() == 1 &&
      call.getArgOperand(0)->getType()->isPointerTy() && call.getType()->isVoidTy())
    return true;
  return nondetSignature(call, *f) || assumeSignature(call, *f) ||
         isAssertFail(n, call.arg_size()) ||
         is_contained<StringRef>({"malloc", "free", "calloc", "realloc", "exit", "abort"}, n);
}

static Value *privateReload(LoadInst &load, DominatorTree &dt) {
  return PrivateLoadForwarder(*load.getFunction(), dt, /*allowGlobals=*/false).forward(load);
}

// A trap reached only on the overflow bit of a checked operation is
// unreachable when the explicit guards imply no wrap. Avoid LLVM ranges
// that assume a variable shift elsewhere in the function is defined.
static bool forwardAndProveNoWrap(BasicBlock &trap, DominatorTree &dt) {
  auto *pred = trap.getSinglePredecessor();
  auto *br = pred ? dyn_cast<CondBrInst>(pred->getTerminator()) : nullptr;
  if (!br || br->getSuccessor(0) != &trap || br->getSuccessor(1) == &trap)
    return false;
  auto *bit = dyn_cast<ExtractValueInst>(br->getCondition());
  auto *op = bit ? dyn_cast<WithOverflowInst>(bit->getAggregateOperand()) : nullptr;
  if (!op || bit->getIndices()[0] != 1 || !op->getLHS()->getType()->isIntegerTy())
    return false;
  // Preserve the SSA recurrence even when the check itself stays.
  // ScalarEvolution can then see the finite trip count of a loop
  // whose induction variable was spilled for a later read.
  for (Use &arg : op->args())
    if (auto *load = dyn_cast<LoadInst>(arg.get()))
      if (Value *stored = privateReload(*load, dt); stored && !isa<UndefValue>(stored))
        arg.set(stored);
  auto range = [&](Value *v) {
    return guardedRange(v, op->getParent(), nullptr, dt, /*guardedBounds=*/true);
  };
  ConstantRange left = range(op->getLHS()), right = range(op->getRHS());
  return !left.isEmptySet() && !right.isEmptySet() &&
         ConstantRange::makeGuaranteedNoWrapRegion(op->getBinaryOp(), right,
                                                   op->getNoWrapKind()).contains(left);
}

// A sequential entry has no caller to observe what the final region
// writes. Stop on edges from which no sanitizer site can be reached,
// counting a site in a callee as reachable at every call to it.
void pruneOverflowSuffix(Function &entry) {
  Module &m = *entry.getParent();
  if (!entry.use_empty() || entry.isDeclaration() || entry.doesNotReturn() ||
      !entry.getReturnType()->isIntegerTy() || !m.ifunc_empty() ||
      any_of(m.globals(), [](auto &g) {
        return runsAtLoad(g) || g.getName().starts_with("__vereda_longjmp_");
      }))
    return;
  SmallVector<std::pair<const BasicBlock *, const BasicBlock *>> backedges;
  FindFunctionBackedges(entry, backedges);
  if (backedges.empty())
    return;

  // Demand a closed call graph. Even calls before the suffix can register
  // deferred callbacks or establish targets for nonlocal transfers.
  SmallVector<Function *> work;
  SmallPtrSet<Function *, 16> checked;
  DenseMap<Function *, SmallVector<CallBase *>> callers;
  for (Function &f : m) {
    if (runsAtLoad(f))
      return;
    if (overflowSite(f.getName())) {
      checked.insert(&f);
      work.push_back(&f);
    }
    for (BasicBlock &b : f) {
      if (b.hasAddressTaken() ||
          !isa<CondBrInst, UncondBrInst, SwitchInst, ReturnInst, UnreachableInst>(b.getTerminator()))
        return;
      for (Instruction &i : b)
        if (auto *c = dyn_cast<CallBase>(&i)) {
          if (!closedOverflowCall(*c))
            return;
          callers[c->getCalledFunction()].push_back(c);
        }
    }
  }

  DominatorTree dt(entry);
  SmallPtrSet<BasicBlock *, 32> live;
  SmallVector<BasicBlock *> blocks;
  while (!work.empty()) {
    for (auto *call : callers[work.pop_back_val()]) {
      Function *f = call->getFunction();
      if (f == &entry && !forwardAndProveNoWrap(*call->getParent(), dt) &&
          live.insert(call->getParent()).second)
        blocks.push_back(call->getParent());
      if (checked.insert(f).second)
        work.push_back(f);
    }
  }
  if (blocks.empty())
    return;
  while (!blocks.empty())
    for (auto *pred : predecessors(blocks.pop_back_val()))
      if (live.insert(pred).second)
        blocks.push_back(pred);

  // Cut only paths into a check-free cycle. Preserving unrelated exits
  // matters to the walker, which recognizes allocation failure that
  // immediately calls exit and can omit its symbolic choice.
  SmallPtrSet<const BasicBlock *, 32> suffix;
  SmallVector<const BasicBlock *> pending;
  auto add = [&](const BasicBlock *b) {
    if (!live.contains(b) && suffix.insert(b).second)
      pending.push_back(b);
  };
  for (auto edge : backedges)
    add(edge.first);
  if (!live.contains(&entry.getEntryBlock()) || pending.empty())
    return;
  while (!pending.empty())
    for (auto *pred : predecessors(pending.pop_back_val()))
      add(pred);

  auto *done = BasicBlock::Create(m.getContext(), "overflow.done", &entry);
  ReturnInst::Create(m.getContext(), Constant::getNullValue(entry.getReturnType()), done);
  for (auto *b : live) {
    auto *end = b->getTerminator();
    for (unsigned i = 0; i < end->getNumSuccessors(); ++i)
      if (suffix.contains(end->getSuccessor(i)))
        end->setSuccessor(i, done);
  }
  EliminateUnreachableBlocks(entry);
}

static Expected<std::unique_ptr<Module>> readModule(StringRef path, LLVMContext &ctx) {
  SMDiagnostic diag;
  std::unique_ptr<Module> module = parseIRFile(path, diag, ctx);
  if (!module) {
    std::string msg;
    raw_string_ostream os(msg);
    diag.print(nullptr, os, /*ShowColors=*/false);
    return createStringError(inconvertibleErrorCode(), StringRef(msg).rtrim());
  }
  // A direct function alias denotes the same address, including in
  // constant expressions and static function tables. Resolve it before
  // collecting call targets or deciding which functions escape.
  for (GlobalAlias &alias : make_early_inc_range(module->aliases())) {
    auto *target = dyn_cast_or_null<Function>(alias.getAliasee());
    if (!target || alias.isInterposable() || target->isInterposable() ||
        target->isDeclarationForLinker() || alias.getAddressSpace() != target->getAddressSpace() ||
        alias.getValueType() != target->getFunctionType())
      continue;
    alias.replaceAllUsesWith(target);
    alias.eraseFromParent();
  }
  return module;
}

Expected<std::unique_ptr<Module>> loadMarkers(StringRef path, LLVMContext &ctx) {
  auto module = readModule(path, ctx);
  if (!module)
    return module.takeError();
  if (Error e = runPipeline(**module, "function(mem2reg,simplifycfg)"))
    return std::move(e);
  return module;
}

// Debug records are not uses: InstCombine can erase a named recurrence or
// move a global's store out of its source loop before candidate discovery.
// Keep real uses until the last combining pass. These declarations are fresh
// (never input-supplied helpers), and every call is removed before analysis.
// They carry no assumptions and do not contribute to a proof.
static SmallVector<WeakTrackingVH, 4> keepWitnessState(Module &m) {
  SmallVector<WeakTrackingVH, 4> anchors;
  DenseMap<Type *, Function *> scalars;
  DenseMap<Type *, Function *> memories;
  auto scalar = [&](Type *ty) {
    auto &f = scalars[ty];
    if (!f) {
      f = Function::Create(FunctionType::get(Type::getVoidTy(m.getContext()), {ty}, false),
                           GlobalValue::ExternalLinkage, "__vereda_witness_scalar", m);
      f->setMemoryEffects(MemoryEffects::inaccessibleMemOnly());
      f->addFnAttr(Attribute::NoUnwind);
      f->addFnAttr(Attribute::WillReturn);
      anchors.push_back(f);
    }
    return f;
  };
  SmallVector<PHINode *, 16> phis;
  SmallVector<StoreInst *, 16> stores;
  SmallPtrSet<PHINode *, 16> seen;
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    DominatorTree dt(f);
    LoopInfo loops(dt);
    for (Instruction &i : instructions(f)) {
      for (DbgRecord &rec : i.getDbgRecordRange()) {
        auto *d = dyn_cast<DbgVariableRecord>(&rec);
        if (!d || !d->isDbgValue() || d->hasArgList() ||
            d->getNumVariableLocationOps() != 1 || d->getExpression()->getNumElements())
          continue;
        auto *phi = dyn_cast_or_null<PHINode>(d->getVariableLocationOp(0));
        if (phi && phi->getFunction() == &f && phi->getType()->isIntegerTy())
          if (auto *loop = loops.getLoopFor(phi->getParent());
              loop && loop->getHeader() == phi->getParent() && seen.insert(phi).second)
            phis.push_back(phi);
      }
      if (auto *s = dyn_cast<StoreInst>(&i); s && s->isSimple())
        if (auto *g = dyn_cast<GlobalVariable>(s->getPointerOperand());
            g && g->getValueType()->isIntegerTy()) {
          SmallVector<DIGlobalVariableExpression *, 1> vars;
          g->getDebugInfo(vars);
          if (!vars.empty())
            stores.push_back(s);
        }
    }
  }
  for (PHINode *phi : phis) {
    IRBuilder<> b(&*phi->getParent()->getFirstInsertionPt());
    b.CreateCall(scalar(phi->getType()), {phi});
  }
  for (StoreInst *s : stores) {
    Type *pointerType = s->getPointerOperand()->getType();
    Function *&memory = memories[pointerType];
    if (!memory) {
      memory = Function::Create(
          FunctionType::get(Type::getVoidTy(m.getContext()), {pointerType}, false),
          GlobalValue::ExternalLinkage, "__vereda_witness_memory", m);
      // Observe this cell without exposing its address or writing source memory.
      // The inaccessible effect prevents deletion of the otherwise unused call.
      memory->setMemoryEffects(MemoryEffects::argMemOnly(ModRefInfo::Ref) |
                               MemoryEffects::inaccessibleMemOnly(ModRefInfo::ModRef));
      memory->addParamAttr(0, Attribute::getWithCaptureInfo(m.getContext(), CaptureInfo::none()));
      memory->addFnAttr(Attribute::NoUnwind);
      memory->addFnAttr(Attribute::WillReturn);
      anchors.push_back(memory);
    }
    IRBuilder<> b(s->getNextNode());
    b.CreateCall(memory, {s->getPointerOperand()});
  }
  return anchors;
}

static void dropWitnessState(ArrayRef<WeakTrackingVH> anchors) {
  for (Value *value : anchors) {
    // A whole source function can become unreachable during preparation.
    auto *f = dyn_cast_or_null<Function>(value);
    if (!f)
      continue;
    for (User *u : make_early_inc_range(f->users()))
      cast<CallInst>(u)->eraseFromParent();
    f->eraseFromParent();
  }
}

// BDCE can replace an operand by zero when none of its bits reach
// an observable use. Debug uses do not count. Before that rewrite,
// record how much of each local is safe to name in a C predicate.
static void witnessBits(Module &m, WitnessBits &bits) {
  for (Function &f : m) {
    if (f.isDeclaration() || !f.getSubprogram())
      continue;
    DominatorTree dt(f);
    AssumptionCache ac(f);
    DemandedBits demand(f, ac, dt);
    for (Instruction &i : instructions(f))
      for (DbgRecord &rec : i.getDbgRecordRange()) {
        auto *d = dyn_cast<DbgVariableRecord>(&rec);
        if (!d || !d->isDbgValue() || d->hasArgList() ||
            d->getNumVariableLocationOps() != 1 || d->getExpression()->getNumElements())
          continue;
        auto *v = dyn_cast_or_null<Instruction>(d->getVariableLocationOp(0));
        if (!v || !v->getType()->isIntegerTy() || v->getFunction() != &f)
          continue;
        APInt used = demand.getDemandedBits(v);
        if (used.isAllOnes())
          continue;
        unsigned n = used.countr_one();
        auto [it, inserted] = bits.low.try_emplace(d->getVariable(), n);
        if (!inserted)
          it->second = std::min(it->second, n);
      }
  }
}

// Use the same byte models as explicit calls for ordinary address-space
// memory intrinsics, including copies introduced by InstCombine.
static void lowerThreadTransfers(Module &m) {
  for (Function &f : m)
    for (Instruction &i : make_early_inc_range(instructions(f))) {
      auto *op = dyn_cast<MemIntrinsic>(&i);
      if (!op || op->getDestAddressSpace() ||
          op->getLength()->getType()->getIntegerBitWidth() >
              m.getDataLayout().getPointerSizeInBits())
        continue;
      bool fill = isa<MemSetInst>(op);
      if (!fill && (!isa<MemTransferInst>(op) || cast<MemTransferInst>(op)->getSourceAddressSpace()))
        continue;
      StringRef name = fill ? "memset" : isa<MemMoveInst>(op) ? "memmove" : "memcpy";
      std::string alias;
      if (Function *decl = m.getFunction(name); decl && !decl->isDeclaration()) {
        alias = ("__vereda_thread_" + name).str();
        if (Function *other = m.getFunction(alias); other && !other->isDeclaration())
          continue;
        name = alias;
      }
      IRBuilder<> b(op);
      Value *arg = op->getArgOperand(1);
      if (fill) arg = b.CreateZExt(arg, b.getInt32Ty());
      Type *size = b.getIntPtrTy(m.getDataLayout());
      auto fn = m.getOrInsertFunction(name, b.getPtrTy(), b.getPtrTy(), arg->getType(), size);
      b.CreateCall(fn, {op->getRawDest(), arg, b.CreateZExtOrTrunc(op->getLength(), size)});
      op->eraseFromParent();
    }
}

// Split a whole aggregate access before marking shared operations volatile.
// Separate LLVM instructions give each field its own SC clock, object offset
// and pointer provenance. GEP uses the target layout and skips padding.
static void splitThreadAggregate(Instruction &i) {
  auto *store = dyn_cast<StoreInst>(&i);
  auto *load = dyn_cast<LoadInst>(&i);
  if (!store && !load) return;
  Type *root = store ? store->getValueOperand()->getType() : load->getType();
  if (!root->isAggregateType()) return;
  IRBuilder<> b(&i);
  Value *base = store ? store->getPointerOperand() : load->getPointerOperand();
  Value *value = store ? store->getValueOperand() : PoisonValue::get(root);
  SmallVector<unsigned, 8> path;
  SmallVector<Value *, 8> indices{b.getInt32(0)};
  unsigned budget = 65536;
  auto visit = [&](auto &self, Type *ty) -> void {
    if (!budget-- || path.size() > 256)
      throw Unsupported("threaded aggregate too large to scalarize");
    if (ty->isAggregateType()) {
      auto *st = dyn_cast<StructType>(ty);
      uint64_t count = st ? st->getNumElements() : ty->getArrayNumElements();
      for (unsigned j = 0; j < count; ++j) {
        path.push_back(j);
        indices.push_back(b.getInt32(j));
        self(self, st ? st->getElementType(j) : ty->getArrayElementType());
        indices.pop_back();
        path.pop_back();
      }
      return;
    }
    Value *p = b.CreateGEP(root, base, indices);
    if (store)
      b.CreateAlignedStore(b.CreateExtractValue(value, path), p, Align(1), store->isVolatile());
    else {
      Value *v = b.CreateAlignedLoad(ty, p, Align(1), load->isVolatile());
      value = b.CreateInsertValue(value, v, path);
    }
  };
  visit(visit, root);
  if (load) load->replaceAllUsesWith(value);
  i.eraseFromParent();
}

// The start routine as pthread_create takes it: a copy that returns the int as
// a pointer. A copy, and not a call of the routine, keeps the value it returns
// in view of the checks on a thread's result.
static Function *pointerStart(Function &f) {
  Type *ptr = PointerType::getUnqual(f.getContext());
  auto *type = FunctionType::get(ptr, f.getFunctionType()->params(), false);
  Function *copy = Function::Create(type, GlobalValue::InternalLinkage, f.getName(), f.getParent());
  ValueToValueMapTy values;
  for (unsigned i = 0; i < f.arg_size(); ++i)
    values[f.getArg(i)] = copy->getArg(i);
  SmallVector<ReturnInst *, 4> returns;
  CloneFunctionInto(copy, &f, values, CloneFunctionChangeType::LocalChangesOnly, returns);
  copy->setAttributes(copy->getAttributes().removeAttributesAtIndex(f.getContext(), AttributeList::ReturnIndex));
  for (ReturnInst *ret : returns) {
    IRBuilder<> b(ret);
    Type *word = f.getDataLayout().getIntPtrType(f.getContext());
    ret->setOperand(0, b.CreateIntToPtr(b.CreateSExt(ret->getReturnValue(), word), ptr));
  }
  return copy;
}

// Put the bodies of models/threads.c in place of the C11 thread calls. Runs
// before anything looks for threads or locks, so that no later stage needs the
// C11 names. A name used other than by a direct call keeps its body.
static Error mapC11Threads(Module &m, StringRef dir) {
  static constexpr const char *names[] = {
      "thrd_create", "thrd_join", "thrd_exit", "thrd_detach", "thrd_current", "thrd_equal",
      "thrd_yield", "thrd_sleep", "mtx_init", "mtx_lock", "mtx_trylock", "mtx_timedlock",
      "mtx_unlock", "mtx_destroy", "cnd_init", "cnd_wait", "cnd_timedwait", "cnd_signal",
      "cnd_broadcast", "cnd_destroy", "call_once", "tss_create", "tss_get", "tss_set",
      "tss_delete"};
  if (none_of(names, [&](StringRef name) {
        Function *f = m.getFunction(name);
        return f && f->isDeclaration() && !f->use_empty();
      }))
    return Error::success();
  SmallString<128> path(dir);
  sys::path::append(path, "models-" + std::to_string(m.getDataLayout().getPointerSizeInBits()) +
                              ".bc");
  if (dir.empty() || !sys::fs::exists(path))
    return Error::success();
  SMDiagnostic diag;
  std::unique_ptr<Module> models = getLazyIRFileModule(path, diag, m.getContext());
  if (!models)
    return createStringError(inconvertibleErrorCode(), "cannot read " + path);
  models->setTargetTriple(m.getTargetTriple());
  models->setDataLayout(m.getDataLayout());
  // Everything else a program needs of the models comes in linkModels.
  SmallVector<StringRef, 25> mapped;
  for (Function &f : *models) {
    if (f.isDeclaration())
      continue;
    Function *used = m.getFunction(f.getName());
    if (is_contained(names, f.getName()) && used && used->isDeclaration() &&
        used->getFunctionType() == f.getFunctionType())
      mapped.push_back(used->getName());
    else
      f.deleteBody();
  }
  for (GlobalVariable &g : models->globals())
    if (!g.hasLocalLinkage() && !g.isDeclaration()) {
      g.setInitializer(nullptr);
      g.setLinkage(GlobalValue::ExternalLinkage);
      g.setComdat(nullptr);
    }
  if (Linker::linkModules(m, std::move(models), Linker::Flags::LinkOnlyNeeded))
    return createStringError(inconvertibleErrorCode(), "cannot link " + path);
  for (StringRef name : mapped) {
    if (name.starts_with("mtx_") || name.starts_with("cnd_"))
      m.getOrInsertNamedMetadata("vereda.c11.sync");
    Function *f = m.getFunction(name);
    f->setLinkage(GlobalValue::InternalLinkage);
    for (User *u : make_early_inc_range(f->users()))
      if (auto *c = dyn_cast<CallInst>(u); c && c->getCalledOperand() == f) {
        InlineFunctionInfo info;
        InlineFunction(*c, info, /*MergeAttributes=*/false, /*CalleeAAR=*/nullptr,
                       /*InsertLifetime=*/false);
      }
    if (f->use_empty())
      f->eraseFromParent();
  }
  if (Function *result = m.getFunction("__vereda_c11_result")) {
    // thrd_success is 0, thrd_busy 1, thrd_error 2, thrd_nomem 3 and
    // thrd_timedout 4.
    for (User *u : make_early_inc_range(result->users())) {
      auto *c = cast<CallInst>(u);
      IRBuilder<> b(c);
      Value *error = c->getArgOperand(0), *value = b.getInt32(2);
      for (auto [from, to] : {std::pair{110, 4}, {12, 3}, {16, 1}, {0, 0}})
        value = b.CreateSelect(b.CreateICmpEQ(error, b.getInt32(from)), b.getInt32(to), value);
      c->replaceAllUsesWith(value);
      c->eraseFromParent();
    }
    result->eraseFromParent();
  }
  if (Function *start = m.getFunction("__vereda_c11_start")) {
    SmallVector<std::pair<Function *, Function *>, 4> starts;
    for (Function &f : m)
      if (!f.isDeclaration() && !f.isVarArg() && f.getCallingConv() == CallingConv::C &&
          f.getReturnType()->isIntegerTy(32) && f.hasAddressTaken() &&
          (f.arg_empty() || (f.arg_size() == 1 && f.getArg(0)->getType()->isPointerTy())))
        starts.emplace_back(&f, nullptr);
    // A pointer to none of them stays as it is: the walker, which starts only
    // functions that return a pointer, then answers UNKNOWN.
    for (User *u : make_early_inc_range(start->users())) {
      auto *c = cast<CallInst>(u);
      Value *given = c->getArgOperand(0), *chosen = given;
      IRBuilder<> b(c);
      for (auto &[f, copy] : starts) {
        if (isa<Function>(given->stripPointerCasts()) && given->stripPointerCasts() != f)
          continue;
        if (!copy)
          copy = pointerStart(*f);
        chosen = b.CreateSelect(b.CreateICmpEQ(given, f), copy, chosen);
      }
      c->replaceAllUsesWith(chosen);
      c->eraseFromParent();
    }
    start->eraseFromParent();
  }
  // The walker chooses how to encode a mutex by whether this one exists.
  if (Function *f = m.getFunction("pthread_mutexattr_settype"); f && f->use_empty())
    f->eraseFromParent();
  return Error::success();
}

// A function the program defines under a library name does what its body
// does. LLVM goes by the name alone, and would fold its calls or make new
// ones: every function gets clang's -fno-builtin-<name> attribute, also in
// the units that only declare it.
static void keepOwnLibraryNames(Module &m) {
  TargetLibraryInfoImpl library(m.getTargetTriple());
  SmallVector<std::string, 4> own;
  LibFunc known;
  for (Function &f : m)
    if (!f.isDeclaration() && library.getLibFunc(f.getName(), known))
      own.push_back(("no-builtin-" + f.getName()).str());
  for (Function &f : m)
    if (!f.isDeclaration())
      for (const std::string &name : own)
        f.addFnAttr(name);
}

// A header promises things of the library's function: that malloc returns fresh
// memory, that strlen writes none. The program's own definition of that name
// inherits the promise and may not keep it, and LLVM would trust it: what a
// body does is what it shows, and function-attrs infers that again. The IR
// does not tell a header's attribute from the program's own (tempnam's from
// that of a function my_alloc), so the promises go from every definition and
// its calls. nonnull binds the caller and is checked; a body that returns
// despite noreturn ends in an unreachable, checked too.
static void dropBodyPromises(Module &m) {
  AttributeMask fn, ret, param;
  for (auto k : {Attribute::Memory, Attribute::WillReturn, Attribute::AllocSize,
                 Attribute::AllocKind, Attribute::NoFree, Attribute::NoSync,
                 Attribute::NoCallback, Attribute::Speculatable})
    fn.addAttribute(k);
  for (auto k : {Attribute::NoAlias, Attribute::Alignment})
    ret.addAttribute(k);
  for (auto k : {Attribute::Returned, Attribute::Captures, Attribute::ReadNone,
                 Attribute::ReadOnly, Attribute::WriteOnly, Attribute::NoFree,
                 Attribute::AllocAlign, Attribute::AllocatedPointer, Attribute::Initializes})
    param.addAttribute(k);
  // Clang writes alloc_align, when the alignment is no constant, as an assume
  // of the call's result.
  SmallSetVector<User *, 4> alignments;
  auto drop = [&](auto &on, unsigned args) {
    on.removeFnAttrs(fn);
    on.removeRetAttrs(ret);
    for (unsigned i = 0; i < args; ++i)
      on.removeParamAttrs(i, param);
  };
  for (Function &f : m) {
    if (f.isDeclaration())
      continue;
    drop(f, f.arg_size());
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallBase>(&i))
        if (auto *callee = dyn_cast<Function>(c->getCalledOperand()->stripPointerCastsAndAliases());
            callee && !callee->isDeclaration()) {
          drop(*c, c->arg_size());
          if (c->getType()->isPointerTy())
            for (User *u : c->users())
              if (isa<AssumeInst>(u))
                alignments.insert(u);
        }
  }
  for (User *u : alignments)
    cast<Instruction>(u)->eraseFromParent();
}

Expected<std::unique_ptr<Module>> load(StringRef path, LLVMContext &ctx, StringRef models,
                                       StringRef entry, bool divByZeroCheck, bool countZeroCheck,
                                       bool floatCastOverflowCheck, bool alignmentCheck,
                                       bool uninitCheck, bool derefCheck, StringRef errorLabel,
                                       const std::set<std::string> &uncheckedSanitizers,
                                       bool memtrack, bool pointerRelationCheck,
                                       bool multiProperty, bool recurrentStates, bool endOverflows,
                                       WitnessBits *bits, bool witnessLocals,
                                       std::function<void(Module &)> beforeCombine, LassoSearch search,
                                       bool *inputHasOverflowChecks) {
  auto parsed = readModule(path, ctx);
  if (!parsed)
    return parsed.takeError();
  auto module = std::move(*parsed);
  if (inputHasOverflowChecks)
    *inputHasOverflowChecks = hasOverflowChecks(*module);
  if (Error e = mapC11Threads(*module, models))
    return std::move(e);
  keepOwnLibraryNames(*module);
  modelSignals(*module, entry);
  sourceNonnull(*module, derefCheck);
  if (compiledByClang(*module))
    lowerArrayGuards(*module, derefCheck);
  // Ordinary shared accesses belong to the SC dialect. Preserve observations
  // across combining passes, which otherwise forward/coalesce adjacent reads
  // and writes using single-thread C assumptions. Only private stack accesses may
  // be combined. A captured alloca can be accessed by another thread.
  if (needsThreadModel(*module)) {
    for (Function &f : *module)
      for (Instruction &i : make_early_inc_range(instructions(f)))
        splitThreadAggregate(i);
    lowerThreadTransfers(*module);
    // Preserve atomic function boundaries through inlining and optimization.
    auto begin = module->getOrInsertFunction("__VERIFIER_atomic_begin", Type::getVoidTy(ctx));
    auto end = module->getOrInsertFunction("__VERIFIER_atomic_end", Type::getVoidTy(ctx));
    SmallVector<Instruction *, 16> unsupported;
    // Marker names are builtins even when an input supplies empty native
    // stubs or pure attributes. Optimizers must see opaque side effects.
    for (StringRef name : {"__VERIFIER_atomic_begin", "__VERIFIER_atomic_end"}) {
      Function *marker = module->getFunction(name);
      if (!marker)
        return createStringError(inconvertibleErrorCode(), "invalid verifier atomic marker declaration");
      bool noReturn = marker->hasFnAttribute(Attribute::NoReturn) ||
                      marker->hasFnAttribute(Attribute::ReturnsTwice);
      for (User *user : marker->users())
        if (auto *call = dyn_cast<CallBase>(user);
            call && call->getFunction()->getName() != "__VERIFIER_atomic_begin" &&
            call->getFunction()->getName() != "__VERIFIER_atomic_end") {
          if (noReturn || call->hasFnAttr(Attribute::NoReturn) ||
              call->hasFnAttr(Attribute::ReturnsTwice)) unsupported.push_back(call);
          call->setAttributes(AttributeList());
        }
      marker->deleteBody();
      marker->setAttributes(AttributeList());
      marker->setMemoryEffects(MemoryEffects::unknown());
    }
    for (Function &f : *module) {
      if (f.isDeclaration() || !f.getName().starts_with("__VERIFIER_atomic_") ||
          f.getName() == "__VERIFIER_atomic_begin" || f.getName() == "__VERIFIER_atomic_end")
        continue;
      f.setMemoryEffects(MemoryEffects::unknown());
      for (Attribute::AttrKind attr : {Attribute::NoSync, Attribute::Speculatable, Attribute::WillReturn})
        f.removeFnAttr(attr);
      for (User *user : f.users())
        if (auto *call = dyn_cast<CallBase>(user)) {
          call->setMemoryEffects(MemoryEffects::unknown());
          for (Attribute::AttrKind attr : {Attribute::NoSync, Attribute::Speculatable, Attribute::WillReturn})
            call->removeFnAttr(attr);
        }
      CallInst::Create(begin, "", f.getEntryBlock().getFirstInsertionPt());
      for (BasicBlock &bb : f)
        if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
          CallInst::Create(end, "", ret->getIterator());
    }
    // This pass preserves type definitions and debug types. Cache both
    // layouts, including unknown or conflicting module-wide evidence.
    struct SyncLayout {
      bool scanned = false;
      StructType *fallback = nullptr;
      uint64_t size = 0, align = 0;
    } mutexLayout, condLayout;
    // A pure unsupported operation (e.g. an unused pthread_getcpuclockid or relaxed
    // atomic load) can disappear in InstCombine. Retain its execution point
    // before optimization, so removing its result cannot turn UNKNOWN to TRUE.
    for (Function &f : *module) {
      if (f.isDeclaration())
        continue;
      DenseMap<const AllocaInst *, bool> captured;
      auto shared = [&](const Value *ptr) {
        auto *a = dyn_cast<AllocaInst>(getUnderlyingObject(ptr));
        if (!a) return true;
        auto [it, inserted] = captured.try_emplace(a);
        if (inserted)
          it->second = !isAllocaPromotable(a) && PointerMayBeCaptured(a, true);
        return it->second;
      };
      for (Instruction &i : instructions(f)) {
        if (auto *l = dyn_cast<LoadInst>(&i); l && shared(l->getPointerOperand()))
          l->setVolatile(true);
        if (auto *s = dyn_cast<StoreInst>(&i); s && shared(s->getPointerOperand()))
          s->setVolatile(true);
        bool atomic = isa<FenceInst>(i);
        if (auto *a = dyn_cast<AtomicRMWInst>(&i))
          atomic |= a->getOrdering() != AtomicOrdering::SequentiallyConsistent ||
                    a->getSyncScopeID() != SyncScope::System;
        if (auto *a = dyn_cast<AtomicCmpXchgInst>(&i))
          atomic |= a->getSuccessOrdering() != AtomicOrdering::SequentiallyConsistent ||
                    a->getFailureOrdering() != AtomicOrdering::SequentiallyConsistent ||
                    a->getSyncScopeID() != SyncScope::System;
        if (auto *a = dyn_cast<LoadInst>(&i); a && a->isAtomic())
          atomic |= a->getOrdering() != AtomicOrdering::SequentiallyConsistent ||
                    a->getSyncScopeID() != SyncScope::System;
        if (auto *a = dyn_cast<StoreInst>(&i); a && a->isAtomic())
          atomic |= a->getOrdering() != AtomicOrdering::SequentiallyConsistent ||
                    a->getSyncScopeID() != SyncScope::System;
        auto *call = dyn_cast<CallBase>(&i);
        auto *callee = call ? dyn_cast<Function>(call->getCalledOperand()->stripPointerCasts())
                            : nullptr;
        StringRef name = callee ? callee->getName() : StringRef();
        // Keep the byte loops visible to the SC walker. InstCombine
        // could otherwise replace a call with one indivisible wide store.
        if (callee && callee->isDeclaration() && threadByteModel(name))
          call->addFnAttr(Attribute::NoBuiltin);
        // Preserve the declared pthread storage extent before InstCombine
        // lowers field GEPs to byte offsets. The same extent also lets a
        // pre-spawn query skip an unused default initialization.
        if (call && callee && hasLibrarySemantics(*callee) && call->arg_size() >= 1 &&
            (name.starts_with("pthread_mutex_") || name.starts_with("pthread_cond_"))) {
          auto *type = dyn_cast_or_null<StructType>(pointee(call->getArgOperand(0)));
          StringRef expected = name.starts_with("pthread_mutex_") ? "pthread_mutex_t" : "pthread_cond_t";
          auto libraryType = [&](StructType *candidate) { return namedSyncType(candidate, expected); };
          // Opaque pointers to malloc storage need not retain a typed GEP.
          // Recover the ABI type from the module instead of guessing a host
          // size. Reject ambiguous layouts rather than choosing one.
          auto &layout = expected == "pthread_mutex_t" ? mutexLayout : condLayout;
          if (!layout.scanned) {
            layout.scanned = true;
            StructType *fallback = nullptr;
            for (StructType *candidate : module->getIdentifiedStructTypes()) {
              if (!libraryType(candidate) ||
                  !candidate->isSized()) continue;
              if (fallback && (module->getDataLayout().getTypeAllocSize(fallback) !=
                               module->getDataLayout().getTypeAllocSize(candidate) ||
                               module->getDataLayout().getABITypeAlign(fallback) !=
                               module->getDataLayout().getABITypeAlign(candidate))) {
                fallback = nullptr;
                break;
              }
              fallback = candidate;
            }
            layout.fallback = fallback;
            auto &size = layout.size;
            auto &align = layout.align;
            // A declaration using opaque pointers may leave no LLVM struct.
            // Its source typedef still records sizeof in debug information.
            DebugInfoFinder finder;
            finder.processModule(*module);
            for (DIType *dt : finder.types()) {
              if (dt->getName() != expected && dt->getName() != c11SyncName(expected)) continue;
              while (auto *derived = dyn_cast_or_null<DIDerivedType>(dt)) dt = derived->getBaseType();
              if (!dt || !dt->getSizeInBits() || dt->getSizeInBits() % 8) continue;
              uint64_t bytes = dt->getSizeInBits() / 8;
              // An omitted composite alignment can be conservatively
              // reconstructed from its members. Packed records may be
              // over-aligned here, which only restricts admission.
              SmallPtrSet<DIType *, 16> visiting;
              std::function<uint64_t(DIType *)> alignment = [&](DIType *part) -> uint64_t {
                if (!part || !visiting.insert(part).second) return 1;
                if (part->getAlignInBits()) return part->getAlignInBits() / 8;
                if (auto *d = dyn_cast<DIDerivedType>(part)) return alignment(d->getBaseType());
                if (auto *c = dyn_cast<DICompositeType>(part)) {
                  uint64_t result = alignment(c->getBaseType());
                  for (DINode *element : c->getElements())
                    if (auto *member = dyn_cast<DIType>(element))
                      result = std::max(result, alignment(member));
                  return result;
                }
                unsigned bits = part->getSizeInBits();
                return bits ? module->getDataLayout().getABITypeAlign(
                    IntegerType::get(ctx, bits)).value() : 1;
              };
              uint64_t required = alignment(dt);
              if (size && size != bytes) { size = 0; break; }
              size = bytes;
              align = required;
            }
          }
          if (!libraryType(type))
            type = layout.fallback;
          uint64_t size = layout.size, align = layout.align;
          if (type && type->isSized()) {
            uint64_t moduleSize = module->getDataLayout().getTypeAllocSize(type).getFixedValue();
            if (size && size != moduleSize)
              throw Unsupported("conflicting pthread type extents");
            size = moduleSize;
            align = module->getDataLayout().getABITypeAlign(type).value();
          }
          if (size && align) {
            call->setMetadata("vereda.pthread-init-align", MDNode::get(ctx,
                ConstantAsMetadata::get(ConstantInt::get(Type::getInt64Ty(ctx), align))));
            call->setMetadata("vereda.pthread-init-size", MDNode::get(ctx,
                ConstantAsMetadata::get(ConstantInt::get(Type::getInt64Ty(ctx), size))));
          }
        }
        // An empty compiler barrier has no machine-level effect. Keep it
        // until lowerInlineAsm so the optimizer still sees its clobbers.
        bool assembly = call && call->isInlineAsm() &&
            !(isa<CallInst>(call) && call->arg_empty() && call->getType()->isVoidTy() &&
              cast<InlineAsm>(call->getCalledOperand())->getAsmString().empty());
        // Known bit idioms, BUG()'s trap and per-thread interrupt flag code
        // are lowered later, after optimization. Anything left as assembly
        // that may touch memory is still refused by the threaded walker.
        if (assembly && isa<CallInst>(call)) {
          unsigned bits;
          std::string code = inlineInstructions(
              cast<InlineAsm>(call->getCalledOperand())->getAsmString(), bits, f);
          auto *asm_ = cast<InlineAsm>(call->getCalledOperand());
          bool bitop = StringRef(code).starts_with("bts ") || StringRef(code).starts_with("btr ") ||
                       StringRef(code).starts_with("btc ");
          // A bit operation must name its word as a memory operand. BUG()'s
          // trap must end the path; a resumable trap (WARN) stays refused.
          if ((bitop && StringRef(asm_->getConstraintString()).contains("*m")) ||
              (code == "bt $2,$1 ; sbb $0,$0" &&
               StringRef(asm_->getConstraintString()).contains(",*m,")) ||
              (code == "ud2" && isa_and_nonnull<UnreachableInst>(call->getNextNode())) ||
              flagsOnly(code) || irqFlagsCall(cast<CallInst>(call), code) ||
              kernelIO(cast<CallInst>(call)) != KernelIO::None)
            assembly = false;
        }
        if (atomic || assembly ||
            name.starts_with("llvm.mem") ||
            (callee && hasLibrarySemantics(*callee) && name.starts_with("pthread_") &&
             !is_contained<StringRef>({"pthread_create", "pthread_join", "pthread_detach", "pthread_exit",
                                      "pthread_self", "pthread_attr_init", "pthread_attr_destroy",
                                      "pthread_attr_setdetachstate", "pthread_attr_setscope",
                                      "pthread_attr_setinheritsched", "pthread_attr_getstacksize",
                                      "pthread_attr_setstacksize",
                                      "pthread_key_create", "pthread_key_delete",
                                      "pthread_getspecific", "pthread_setspecific",
                                      "pthread_mutexattr_init", "pthread_mutexattr_settype", "pthread_mutexattr_gettype",
                                      "pthread_mutexattr_destroy", "pthread_mutex_init", "pthread_mutex_lock",
                                      "pthread_mutex_unlock", "pthread_mutex_trylock",
                                      "pthread_mutex_destroy", "pthread_cond_init",
                                      "pthread_cond_wait", "pthread_cond_timedwait",
                                      "pthread_cond_signal", "pthread_cond_broadcast", "pthread_cond_destroy",
                                      "pthread_barrier_init", "pthread_barrier_wait",
                                      "pthread_barrier_destroy", "pthread_once",
                                      "pthread_rwlock_rdlock", "pthread_rwlock_wrlock",
                                      "pthread_rwlock_unlock"}, name)) ||
            (callee && hasLibrarySemantics(*callee) &&
             is_contained<StringRef>({"realloc", "alloca",
                                     "__VERIFIER_nondet_memory"}, name)))
          unsupported.push_back(&i);
      }
    }
    if (!unsupported.empty()) {
      auto marker = module->getOrInsertFunction("__vereda_unsupported_concurrency",
                                                Type::getVoidTy(ctx));
      for (Instruction *i : unsupported)
        CallInst::Create(marker, "", i->getIterator())->setDebugLoc(i->getDebugLoc());
    }
  }
  for (GlobalVariable &g : module->globals())
    g.setMetadata("vereda.linked.model", nullptr);
  markInsideGlobals(*module, entry);
  for (Function &f : *module) {
    f.setMetadata("vereda.linked.model", nullptr);
    f.setMetadata("vereda.closed.formatter", nullptr);
    // InstCombine would fold a call to the program's own memcmp or strlen
    // as the library's (memcmp(p, q, 1) to a byte subtraction) before the
    // walker runs its body.
    if (!f.isDeclaration() && stringOperation(f.getName()) != StringOperation::None)
      for (User *u : f.users())
        if (auto *c = dyn_cast<CallBase>(u); c && calledFunction(*c) == &f)
          c->addFnAttr(Attribute::NoBuiltin);
    for (Instruction &i : instructions(f)) {
      i.setMetadata("vereda.closed.targets", nullptr);
      i.setMetadata("vereda.write.roots", nullptr);
      i.setMetadata("vereda.indirect", nullptr);
    }
  }
  if (hasMustProgress(*module))
    return createStringError(inconvertibleErrorCode(),
                             path + " carries mustprogress; compile with -fno-finite-loops");
  dropBodyPromises(*module);

  for (Function &f : *module)
    f.removeFnAttr("vereda.diagnostic");
  lowerErrorExits(*module);
  CallInst *runtimeMain = lowerGlobalInitializers(*module, entry);
  resolveWeakDeclarations(*module, models, entry, derefCheck);

  if (endOverflows && recurrentStates && !runtimeMain)
    restrictLassoPaths(*module, entry, search);
  if (endOverflows && search == LassoSearch::Dispatch && !runtimeMain && recurrentStates)
    if (Function *f = module->getFunction(entry))
      restrictLassoCalls(*f);
  if (endOverflows)
    endOverflowPaths(*module);

  // Never trust an input-supplied admission marker.
  for (Function &f : *module) {
    f.removeFnAttr("vereda.recurrent.registers");
    f.removeFnAttr("vereda.recurrent.checked");
    f.removeFnAttr("vereda.recurrent.restricted");
    f.removeFnAttr("vereda.recurrent.dispatch");
    f.removeFnAttr("vereda.recurrent.heap");
    f.removeFnAttr("vereda.recurrent.no-cycle");
  }
  if (recurrentStates)
    if (Function *f = module->getFunction(entry)) {
      DenseMap<Function *, bool> audited;
      RecurrentMemory plan;
      const Instruction *site = nullptr;
      const CallInst *nestedAllocation = nullptr;
      auto admit = [&](bool checked, bool places = false) {
        const Instruction *first = site;
        audited.clear();
        nestedAllocation = nullptr;
        bool registers =
            recurrentRegisterInput(*f, audited, site, nestedAllocation, checked, places);
        if (registers && recurrentMemory(*f, audited, false, plan, places))
          return true;
        if (places) {
          site = first; // for the search on a restricted path
          reportRecurrentRefusal("input with locals in memory");
          return false;
        }
        if (endOverflows || (checked && nestedAllocation)) {
          auto &os = util::info() << "Recurrent " << (registers ? "memory" : "register")
                                  << " audit refused";
          if (!registers && site)
            os << " " << site->getOpcodeName() << " at " << location(*site).display();
          os << "\n";
          if (nestedAllocation) {
            auto &out = util::info() << "Allocation outside the entry function: "
                                     << nestedAllocation->getCalledFunction()->getName()
                                     << " in " << nestedAllocation->getFunction()->getName();
            if (any_of(nestedAllocation->args(), [](Value *v) { return !isa<ConstantInt>(v); }))
              out << " with nonconstant size";
            out << "\n";
          }
        }
        // The last attempt on the input: no other audit can admit it.
        if (checked)
          reportRecurrentRefusal("input");
        return false;
      };
      // Locals judged in memory are admitted to the lasso search's own copy
      // only, so the program every other part sees does not change.
      bool places = false;
      if (admit(false) || (places = endOverflows && admit(false, true))) {
        for (auto [function, admitted] : audited)
          if (admitted)
            function->addFnAttr("vereda.recurrent.registers");
        if (places)
          joinJudgedFunctions(*module, audited);
      } else if (!endOverflows && (admit(true) || admit(true, true)))
        f->addFnAttr("vereda.recurrent.checked");
      else if (!endOverflows && !runtimeMain) {
        // The same program may need the original path restriction,
        // heap promotion or a dispatch that avoids calls. Keep every
        // applicable search independent of the other two.
        if (hasHeapArray(*f))
          f->addFnAttr("vereda.recurrent.heap");
        if (hasInputDispatch(*f))
          f->addFnAttr("vereda.recurrent.dispatch");
        auto *a = dyn_cast_or_null<AllocaInst>(site);
        auto *ii = dyn_cast_or_null<IntrinsicInst>(site);
        bool stack = ii && ii->getIntrinsicID() == Intrinsic::stacksave;
        if (a || stack || isa_and_nonnull<UnreachableInst>(site)) {
          bool dynamic = stack || (a && !isa<Constant>(a->getArraySize()));
          f->addFnAttr("vereda.recurrent.restricted", dynamic ? "array" : "");
        }
      }
    }
  dropPanicBodies(*module);
  pruneUnreachable(*module, entry);
  checkNonnullArguments(*module, derefCheck);
  if (derefCheck && compiledByClang(*module))
    checkIndexWraps(*module);
  stripUBAssumptions(*module, /*input=*/true);
  if (runtimeMain) {
    InlineFunctionInfo info;
    InlineFunction(*runtimeMain, info);
  }
  dropSanitizerChecks(*module, uncheckedSanitizers);
  recordSanitizers(*module);
  nameSanitizerChecks(*module);
  lowerRustMain(*module);
  renameRustShims(*module);
  dropThreadLocalAddresses(*module);
  if (!errorLabel.empty())
    markErrorLabels(*module, errorLabel);
  if (alignmentCheck)
    checkAlignments(*module, compiledByClang(*module));
  auto nondetValues = nondetLocals(*module, uninitCheck);
  lowerLongjmp(*module, derefCheck, entry);
  if (divByZeroCheck)
    checkDivisors(*module);
  if (countZeroCheck)
    checkCountZeros(*module);
  if (floatCastOverflowCheck)
    checkFloatCasts(*module);
  if (derefCheck)
    checkDereferences(*module);
  if (pointerRelationCheck && compiledByClang(*module))
    checkPointerRelations(*module);
  tagDeclaredAllocas(*module);
  auto transfers = memtrack ? keepMemoryTransfers(*module)
                           : SmallVector<std::pair<Function *, std::string>, 4>();
  auto observations = witnessLocals ? keepWitnessLocals(*module) : SmallVector<Function *, 4>();
  // lower-expect: clang's -O1 front end (vereda) emits __builtin_expect
  // as llvm.expect, which the walker does not know.
  if (Error e = runPipeline(*module, "function(lower-expect,mem2reg)"))
    return std::move(e);
  dropProvenIndexChecks(*module);
  settleDerefChecks(*module);
  keepOverrunLocals(*module);
  if (bool queried = queriesPointers(*module); derefCheck || queried)
    keepExpiredLocals(*module, queried);
  if (memtrack)
    holdLeakRoots(*module, /*promoted=*/false);
  if (derefCheck)
    checkUnusedLoads(*module, false);
  if (Error e = runPipeline(*module, "function(sroa)"))
    return std::move(e);
  if (memtrack)
    holdLeakRoots(*module, /*promoted=*/true);
  if (derefCheck)
    checkUnusedLoads(*module, true);
  lowerCalls(*module, derefCheck, entry, recurrentStates); // before InstCombine, which folds tests of constants
  auto missingArguments = keepMissingArguments(*module);
  libmToIntrinsics(*module);
  roundInCurrentMode(*module);
  AsmDefiners definers = asmDefiners(*module); // lowerInlineAsm drops an asm of labels only
  SmallPtrSet<Instruction *, 8> lowered = lowerInlineAsm(*module);
  if (derefCheck && !lowered.empty())
    checkDereferences(*module, nullptr, &lowered);
  refuseAsmTransfers(*module, definers);
  // Plain instcombine; the plan wants a "careful" one that folds
  // nothing on undefined behaviour. Revisit when a folded check shows up.
  // no-verify-fixpoint, as LLVM's own pipelines run it: a textual pipeline
  // otherwise aborts when InstCombine needs more than one iteration.
  SmallVector<GlobalVariable *, 4> written = unconstantWritten(*module);
  StringSet<> modelledNames = modelled(models, module->getDataLayout());
  // LLVM may only synthesize library calls the verifier can resolve. In
  // particular exp2 has no model, whereas pow does. Preserve simplification
  // for supported intrinsics, modelled strings, byte-transfer primitives,
  // fwrite (a walker builtin that printf and fputs fold into),
  // and for functions the program already declares: those calls exist
  // anyway, and LLVM folds them on constant arguments (exp(0.3)).
  TargetLibraryInfoImpl library(module->getTargetTriple());
  TargetLibraryInfo runtimeLibrary(library);
  for (unsigned i = 1; i < NumLibFuncs; ++i) {
    auto fn = static_cast<LibFunc>(i);
    StringRef name = runtimeLibrary.getName(fn);
    bool intrinsic = any_of(libmIntrinsics, [&](const auto &entry) {
      StringRef suffix = name;
      return suffix.consume_front(entry.first) &&
             (suffix.empty() || suffix == "f" || suffix == "l");
    });
    if (!modelledNames.contains(name) && !intrinsic && !module->getFunction(name) &&
        !is_contained<StringRef>({"memcpy", "memmove", "memset", "fmod", "fmodf", "fmodl", "fwrite",
                                 "printf", "fprintf", "dprintf"}, name))
      library.setUnavailable(fn);
  }
  keepModelledCalls(*module, modelledNames);
  if (derefCheck)
    keepLibraryReads(*module, modelledNames);
  keepNullChoices(*module, modelledNames);
  keepAddressCompares(*module, true);
  Function *sanitizerCondition = multiProperty ? keepSanitizerContinuations(*module) : nullptr;
  if (beforeCombine)
    beforeCombine(*module);
  // Keep this witness-only anchoring next to the pre-combine preparation,
  // after beforeCombine has observed the unanchored IR, before the first
  // InstCombine.
  auto witnessAnchors = bits ? keepWitnessState(*module) : SmallVector<WeakTrackingVH, 4>();
  auto compared = holdComparedLocals(*module);
  if (Error e = runPipeline(*module, "function(instcombine<no-verify-fixpoint>)", &library))
    return std::move(e);
  releaseComparedLocals(*module, compared);
  restoreMissingArguments(missingArguments);
  // Each combining pass can infer poison-generating flags again. Do not let
  // the next pass use them to discard behaviour the walker must check.
  stripUBAssumptions(*module);
  if (bits)
    witnessBits(*module, *bits);
  if (Error e = runPipeline(*module, "function(bdce)"))
    return std::move(e);
  stripUBAssumptions(*module);
  if (Error e = runPipeline(*module,
                            "function(scalarizer<load-store;variable-insert-extract>)"))
    return std::move(e);
  dropLoadChecks(*module);
  if (sanitizerCondition) {
    for (User *u : make_early_inc_range(sanitizerCondition->users())) {
      auto *c = cast<CallInst>(u);
      c->replaceAllUsesWith(c->getArgOperand(0));
      c->eraseFromParent();
    }
    sanitizerCondition->eraseFromParent();
  }
  for (auto &[f, name] : transfers)
    f->setName(name);
  keepNullChoices(*module, {});
  keepAddressCompares(*module, false);
  // InstCombine can introduce new libm calls after the initial lowering.
  libmToIntrinsics(*module);
  roundInCurrentMode(*module);
  intrinsicsToLibm(*module, modelledNames);
  dropSafeChecks(*module, "__vereda_check_divisor");
  dropSafeChecks(*module, "__vereda_check_count_zero");
  dropSafeChecks(*module, "__vereda_check_float_cast_overflow");
  dropSafeChecks(*module, "__vereda_check_memory_extent"); // checkIndexWraps'; the models' come later
  settleDerefChecks(*module);
  for (GlobalVariable *g : written)
    g->setConstant(true);
  // InstCombine drops safe sanitizer calls; discard their diagnostic globals
  // too, before their pointer initialisers add irrelevant layout constraints.
  pruneUnreachable(*module, entry);
  // After InstCombine, which sets fixIrreducible's guard on a way in from a
  // block it finds dead, or reached only by undefined behaviour, to poison,
  // where the walker may still walk; before loop-simplify and lcssa, which
  // shape its loops too. inferattrs, last, gives C library declarations the
  // attributes that tell the walker which arguments a bodyless call only
  // reads.
  // InstCombine can prove an overflow branch false and erase its abort,
  // leaving a dead bare unreachable. Remove these dead edges before the
  // walker audits every block, without admitting reachable unreachable.
  if (endOverflows)
    for (Function &f : *module) {
      if (f.isDeclaration() || !f.hasFnAttribute("vereda.recurrent.registers"))
        continue;
      for (BasicBlock &bb : f)
        ConstantFoldTerminator(&bb, true);
      removeUnreachableBlocks(f);
    }
  eliminateTailRecursion(*module, memtrack, modelledNames);
  threadBoolPhis(*module);
  fixIrreducible(*module);
  for (Function &f : *module)
    if (f.hasFnAttribute("vereda.recurrent.registers"))
      joinLatches(f);
  if (Error e = runPipeline(*module, "function(loop-simplify,lcssa),inferattrs"))
    return std::move(e);
  stripUBAssumptions(*module);
  dropUninitialisedRecords(*module);
  lowerErrorExits(*module);
  runExitHandlers(*module, entry);
  markLibraryCallbacks(*module);
  defineSignalSend(*module);
  if (Function *dtors = module->getFunction("__vereda_global_dtors")) {
    SmallVector<CallInst *, 4> calls;
    for (User *u : dtors->users())
      if (auto *call = dyn_cast<CallInst>(u))
        calls.push_back(call);
    for (CallInst *call : calls) {
      InlineFunctionInfo info;
      InlineFunction(*call, info);
    }
  }
  redirectIoctl(*module);
  if (needsThreadModel(*module))
    lowerThreadTransfers(*module);
  if (Error e = linkModels(*module, models, divByZeroCheck, countZeroCheck, floatCastOverflowCheck,
                           alignmentCheck, derefCheck, entry))
    return std::move(e);
  // The models are now present, so entry-global promotion can audit every
  // real use. Remove its temporary address observations, then anchor the new
  // named phis before the late combining passes. No combining pass runs in
  // the gap; mem2reg and loop shaping preserve the full scalar values.
  dropWitnessState(witnessAnchors);
  witnessAnchors.clear();
  if (promoteEntryGlobals(*module, entry, memtrack, bits != nullptr)) {
    if (witnessLocals) {
      auto globals = keepWitnessLocals(*module, true);
      observations.append(globals.begin(), globals.end());
    }
    if (Error e = runLatePromotion(*module, "function(mem2reg,loop-simplify,lcssa)"))
      return std::move(e);
  }
  if (bits)
    witnessAnchors = keepWitnessState(*module);
  // These intercepted helpers retain no pointer provenance or absolute
  // address. Annotate them before function-attrs so callers do not appear
  // to expose their objects. Non-capture implies no memory-purity claim:
  // havoc and byte input write bytes, free checks inspect lifetime, and
  // library-held marks allocation metadata.
  for (Function &af : *module) {
    if (!af.isDeclaration() ||
        !(isAssertFail(af.getName(), af.arg_size()) ||
          isPointerQuery(af.getName()) ||
          ((af.getName() == "__vereda_object_size" || af.getName() == "__vereda_library_held" ||
            af.getName() == "__vereda_havoc" || af.getName() == "__vereda_check_free") &&
           af.arg_size() == 1) ||
          (af.getName() == "__vereda_input_memory" && af.arg_size() == 2)))
      continue;
    Attribute noCap = Attribute::getWithCaptureInfo(module->getContext(), CaptureInfo::none());
    for (Argument &arg : af.args())
      if (arg.getType()->isPointerTy())
        arg.addAttr(noCap);
  }
  // A bodyless call only reads its string arguments, and keeps none but
  // putenv's, which joins the environment, and openlog's, which glibc keeps
  // as the tag. The same holds for the variadic pointers of printf, syslog,
  // err and warn with a constant format where no %n writes and no %p prints
  // an address. Without this, the call would write the string, and so, with
  // the pointer kept, would every later bodyless call, so that a later read
  // of the string may find no end.
  Attribute noCap = Attribute::getWithCaptureInfo(module->getContext(), CaptureInfo::none());
  for (Function &af : *module) {
    if (!af.isDeclaration())
      continue;
    StringRef name = libraryName(af), f;
    unsigned params = af.getFunctionType()->getNumParams();
    bool print = af.isVarArg() && params && printsFormat(name);
    for (User *u : af.users()) {
      auto *call = dyn_cast<CallBase>(u);
      if (!call || calledFunction(*call) != &af)
        continue;
      for (unsigned i : stringOperands(*call)) {
        call->addParamAttr(i, Attribute::ReadOnly);
        if (name != "putenv" && name != "openlog")
          call->addParamAttr(i, noCap);
      }
      // Formatted input stores values, never destination addresses. A
      // printf %n also keeps its destination private, even though it writes.
      SmallPtrSet<Value *, 8> activeFormats;
      StringRef plain = ir::stripIsocPrefix(name);
      bool scanArgs =
          is_contained<StringRef>({"scanf", "fscanf", "sscanf"}, plain);
      bool printArgs =
          is_contained<StringRef>({"printf", "fprintf", "dprintf", "syslog",
                                   "err", "errx", "warn", "warnx"},
                                  name);
      bool libraryReturn =
          af.getReturnType()->isIntegerTy(32) ||
          (af.getReturnType()->isVoidTy() &&
           is_contained<StringRef>({"syslog", "err", "errx", "warn", "warnx"},
                                   name));
      bool librarySignature = libraryReturn &&
                              af.getCallingConv() == CallingConv::C &&
                              call->getCallingConv() == CallingConv::C &&
                              call->getFunctionType() == af.getFunctionType();
      if ((librarySignature && (scanArgs || printArgs)) ||
          name == "__vereda_format_unsupported")
        call->addFnAttr(
            Attribute::get(module->getContext(), "vereda.preserves_locale"));

      // The call can write through its pointer operands, the listed
      // globals and the ordinary external state (including errno). Leave
      // this contract absent when input may allocate a new object (%m).
      // The stream global itself is a root, so its pointee is included
      // even when the program supplies its own definition.
      if (librarySignature && af.isVarArg() && params &&
          (scanArgs || is_contained<StringRef>({"printf", "fprintf", "dprintf"}, name)) &&
          call->getArgOperand(params - 1)->getType()->isPointerTy() &&
          getConstantStringInfo(call->getArgOperand(params - 1), f) &&
          !(scanArgs && f.contains('m'))) {
        SmallVector<Metadata *, 1> roots;
        if (plain == "printf" || plain == "scanf")
          if (auto *stream = module->getNamedGlobal(plain == "printf" ? "stdout" : "stdin"))
            roots.push_back(ValueAsMetadata::get(stream));
        call->setMetadata("vereda.write.roots", MDNode::get(module->getContext(), roots));
      }

      bool privateArgs =
          librarySignature &&
          (scanArgs || (printArgs && print &&
                        privatePrintFormat(call->getArgOperand(params - 1),
                                           activeFormats)));
      if (privateArgs)
        for (unsigned i = params; i < call->arg_size(); ++i)
          if (call->getArgOperand(i)->getType()->isPointerTy())
            call->addParamAttr(i, noCap);
      if (print && !takesWideFormat(name) && params < call->arg_size() &&
          getConstantStringInfo(call->getArgOperand(params - 1), f) && !pointsOrCounts(f))
        for (unsigned i = params; i < call->arg_size(); ++i)
          if (call->getArgOperand(i)->getType()->isPointerTy()) {
            call->addParamAttr(i, Attribute::ReadOnly);
            call->addParamAttr(i, noCap);
          }
      // An exec or posix_spawn call only reads its arrays of strings and
      // what they point to, and writes nothing of the program's but errno
      // and posix_spawn's pid: an exec that returns has failed.
      SmallVector<unsigned, 2> arrays = stringArrayOperands(*call);
      for (unsigned i : arrays) {
        call->addParamAttr(i, Attribute::ReadOnly);
        call->addParamAttr(i, noCap);
      }
      if (!arrays.empty())
        call->setMemoryEffects(MemoryEffects::readOnly() |
                               MemoryEffects::argMemOnly(ModRefInfo::Mod) |
                               MemoryEffects::errnoMemOnly(ModRefInfo::Mod));
    }
  }
  // The buffered formatting models consume and update ap but never retain
  // the va_list object's address. LLVM cannot infer that across the pointer
  // loads and stores which implement va_arg on both supported ABIs.
  for (Function &f : *module) {
    if (f.isDeclaration() || !f.getMetadata("vereda.linked.model"))
      continue;
    int ap = StringSwitch<int>(f.getName())
                 .Case("vsnprintf", 3)
                 .Cases({"vsprintf", "vasprintf"}, 2)
                 .Case("__vsnprintf_chk", 5)
                 .Case("__vsprintf_chk", 4)
                 .Case("__vasprintf_chk", 3)
                 .Default(-1);
    if (ap >= 0 && unsigned(ap) < f.arg_size())
      f.getArg(ap)->addAttr(noCap);
  }
  // va_start/end initialise and retire the caller's va_list; they do not
  // retain its address beyond the call. LLVM's conservative intrinsic
  // contract otherwise makes a private variadic frame look captured.
  for (Function &f : *module)
    if (f.getIntrinsicID() == Intrinsic::vastart ||
        f.getIntrinsicID() == Intrinsic::vaend)
      for (User *u : f.users())
        if (auto *c = dyn_cast<CallBase>(u))
          c->addParamAttr(0, noCap);
  dropLeakRootHolds(*module);
  // Infer captures(none) on defined functions and linked models (e.g. strcmp)
  // so globals passed only to non-capturing calls are not marked exposed.
  if (Error e = runPipeline(*module, "cgscc(function-attrs)"))
    return std::move(e);
  stripUBAssumptions(*module);
  // Not under --multi-property, where a run goes on past a failed check and
  // the branch into its trap bounds nothing. The auxiliary checked graph's
  // overflow intrinsics enforce input no-wrap promises, not sanitizer checks.
  // Keep them out of late CVP/InstCombine: it can erase their aborts and leave
  // bare unreachable blocks after the checked CFG cleanup, failing its audit.
  // The primary graph keeps the ordinary settling for every property.
  if (!multiProperty && !endOverflows) {
    auto held = holdExpiredLocals(*module);
    auto compared = holdComparedLocals(*module);
    if (memtrack)
      holdLeakRoots(*module, /*promoted=*/true);
    // Settling runs InstCombine too, on code where promoting globals may have
    // brought two conversions together. Without the flag no address is reused.
    bool addresses = module->getModuleFlag("vereda.address-compares");
    if (addresses)
      keepAddressCompares(*module, true);
    settleOverflowChecks(*module, library);
    if (addresses)
      keepAddressCompares(*module, false);
    dropLeakRootHolds(*module);
    releaseComparedLocals(*module, compared);
    releaseExpiredLocals(*module, held);
    // InstCombine can remove dedicated exits and LCSSA
    // phis. Arrivals save phi operands, not every register from a loop:
    // restore exit snapshots before the walker can rebind those registers.
    if (Error e = runPipeline(*module, "function(loop-simplify,lcssa)"))
      return std::move(e);
    // Newly proved no-wrap flags are useful within the settling passes,
    // but must not become UB assumptions in SCEV's loop summaries. The
    // walker also ignores llvm.assume; do not let analysis consume it.
    stripUBAssumptions(*module);
    for (Function &f : *module)
      for (Instruction &i : make_early_inc_range(instructions(f)))
        if (isa<AssumeInst>(i))
          i.eraseFromParent();
  }
  // Overflow settling also runs InstCombine, after the first model link.
  // Resolve its new calls before handing the module to the walker. Models
  // are already prepared when built; linkModels instruments only new bodies.
  libmToIntrinsics(*module);
  roundInCurrentMode(*module);
  intrinsicsToLibm(*module, modelledNames);
  if (any_of(*module, [&](const Function &f) {
        return f.isDeclaration() && !f.use_empty() && modelledNames.contains(f.getName());
      }))
    if (Error e = linkModels(*module, models, divByZeroCheck, countZeroCheck,
                             floatCastOverflowCheck, alignmentCheck, derefCheck, entry))
      return std::move(e);
  restoreWitnessLocals(*module, observations);
  dropUnusedNondetLocals(nondetValues);
  dropWitnessState(witnessAnchors);
  for (Function &f : *module) {
    pruneUnusedPointerInputs(f);
    inferDisjoint(f);
  }
  if (endOverflows)
    for (Function &f : *module)
      if (f.hasFnAttribute("vereda.recurrent.registers"))
        for (Instruction &i : make_early_inc_range(instructions(f)))
          if (auto *fr = dyn_cast<FreezeInst>(&i); fr && definedLassoInteger(fr->getOperand(0))) {
            fr->replaceAllUsesWith(fr->getOperand(0));
            fr->eraseFromParent();
          }
  if (endOverflows)
    if (Function *f = module->getFunction(entry);
        f && f->hasFnAttribute("vereda.recurrent.registers") && !checkedCycleCandidate(*module))
      f->addFnAttr("vereda.recurrent.no-cycle");
  return module;
}

} // namespace vereda::ir
