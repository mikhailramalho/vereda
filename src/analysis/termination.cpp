#include "analysis/termination.h"
#include "ir/callee.h"
#include "analysis/loops.h"
#include "ir/debug.h"
#include "ir/load.h"
#include "util/assert.h"

#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/Hashing.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/PatternMatch.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Transforms/InstCombine/InstCombine.h>
#include <llvm/Transforms/Scalar/SimplifyCFG.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/Local.h>
#include <llvm/Transforms/Utils/PromoteMemToReg.h>

using namespace llvm;

namespace vereda::analysis {

namespace {
struct Prover {
  TargetLibraryInfoImpl tlii;
  // Some defined function's address is taken: a bodyless function given it
  // (qsort, atexit, pthread_create, signal) may call it.
  bool callbacks;
  DenseMap<const Function *, bool> visited{}; // false while on the call stack
  Termination result{};
  bool countLoops = true;
  MDNode *verifierOrigin = nullptr;
  function_ref<bool(Loop &, DominatorTree &, LoopInfo &, Loops &, bool)> proveLoop = {};

  void visit(Function &entry);
  void call(CallBase &c, SmallVectorImpl<Function *> &callees);
  static void note(std::string &why, const Twine &reason) {
    if (why.empty())
      why = reason.str();
  }
};
} // namespace

// Bodyless functions that call no function of the program: the verifier
// builtins, Vereda's checks and helpers, the C library's ends of a run and
// the allocator, which the walker models. Not __vereda_unknown_target, the
// target of an indirect call ir could not match, which may be a function of
// the program.
static bool callsNothing(StringRef name) {
  return name.starts_with("__VERIFIER_") || name.starts_with("__ubsan_handle_") ||
         is_contained<StringRef>({"__vereda_check_access", "__vereda_check_alignment",
                                  "__vereda_check_call",
                                  "__vereda_check_count_zero",
                                  "__vereda_check_memory_extent",
                                  "__vereda_check_nonnull", "__vereda_check_deref", "__vereda_check_divisor",
                                  "__vereda_check_float_cast_overflow",
                                  "__vereda_havoc", "__vereda_object_size", "__vereda_library_held",
                                  "__vereda_c_locale",
                                  "__vereda_uninitialised", "__vereda_longjmp_unmatched",
                                  "__vereda_error_label", "__vereda_pclose_not_popen", "abort",
                                  "exit", "_Exit", "__assert_fail", "reach_error", "malloc",
                                  "calloc", "realloc", "free"},
                                 name);
}

// A jump the CFG does not show: a setjmp or longjmp ir did not lower, one it
// gave up on, a ucontext switch (setcontext resumes after getcontext), or the
// builtin and coroutine intrinsics.
static bool jumps(StringRef name) {
  return name.starts_with("llvm.eh.") || name.starts_with("llvm.coro.") ||
         is_contained<StringRef>({"setjmp", "_setjmp", "__sigsetjmp", "sigsetjmp", "longjmp",
                                  "_longjmp", "siglongjmp", "__longjmp_chk",
                                  "__vereda_longjmp_unsupported", "getcontext", "setcontext",
                                  "swapcontext"},
                                 name);
}

// Some defined function's address is taken in the IR, or in an inline asm's
// text (mov f@GOTPCREL(%rip), %rdi), which ir keeps the named function for.
static bool addressTaken(Module &m) {
  return any_of(m, [&m](Function &f) {
    if (!f.isDeclaration() && f.hasAddressTaken())
      return true;
    return any_of(instructions(f), [&m](Instruction &inst) {
      auto *c = dyn_cast<CallBase>(&inst);
      auto *ia = c ? dyn_cast<InlineAsm>(c->getCalledOperand()) : nullptr;
      if (!ia)
        return false;
      SmallVector<StringRef, 8> names;
      SplitString(ia->getAsmString(), names, " \t\n\r;,()*$%+-:{}@");
      return any_of(names, [&m](StringRef name) {
        const Function *named = m.getFunction(name);
        return named && !named->isDeclaration();
      });
    });
  });
}

// Only this verifier builtin has blocking, rather than C undefined, failure.
static bool verifierAssume(const CallBase &call) {
  const Function *callee = ir::calledFunction(call);
  return isa<CallInst>(call) && callee && callee->isDeclaration() &&
         callee->getName() == "__VERIFIER_assume" &&
         call.getType()->isVoidTy() && call.arg_size() == 1 &&
         call.getArgOperand(0)->getType()->isIntegerTy(32) &&
         !callee->isVarArg() && callee->arg_size() == 1 &&
         callee->getFunctionType() == call.getFunctionType() &&
         call.getCallingConv() == CallingConv::C &&
         callee->getCallingConv() == CallingConv::C &&
         !call.hasOperandBundles();
}

// Clang can encode an i32 Boolean as (V & 1) ^ 1. Its nonzero test is
// exactly (V & 1) == 0. Keep V opaque and require both constants to be one;
// verifierAssume already requires a consistently typed i32 argument.
static Value *verifierCondition(Value *argument, IRBuilder<> &builder) {
  using namespace PatternMatch;
  Value *masked, *opaque;
  if (match(argument, m_c_Xor(m_Value(masked), m_One())) &&
      match(masked, m_c_And(m_Value(opaque), m_One())))
    return builder.CreateICmpEQ(masked, builder.getInt32(0));
  return builder.CreateICmpNE(argument, builder.getInt32(0));
}

// How the paths from a block go on: some end the run, some return from the
// function, and some may loop or do what the proof cannot follow.
enum Paths : unsigned { Ends = 1, Returns = 2, Unknown = 4 };

// The paths from b, through the calls they make (#361). A path ends at abort,
// exit, _Exit or a failed assert; it may also call bodyless functions and
// defined functions whose own paths are known. A cycle, recursion, a bare
// unreachable, a non-local jump or an indirect call makes it Unknown, and so
// does a path longer than the recursion allows.
static unsigned paths(const BasicBlock &b, DenseMap<const BasicBlock *, unsigned> &memo,
                      unsigned depth = 0) {
  if (depth > 1000)
    return Unknown;
  if (auto [it, fresh] = memo.try_emplace(&b, Unknown); !fresh)
    return it->second; // Unknown while on the stack: a cycle
  unsigned r = 0;
  for (const Instruction &inst : b) {
    auto *call = dyn_cast<CallInst>(&inst);
    if (!call)
      continue;
    const Function *callee = ir::calledFunction(*call);
    if (!callee || call->hasOperandBundles() ||
        (!callee->isDeclaration() && call->getFunctionType() != callee->getFunctionType()))
      return memo[&b] = Unknown;
    StringRef name = callee->getName();
    if (callee->isDeclaration() && (is_contained({"abort", "exit", "_Exit"}, name) ||
                                    isAssertFail(name, call->arg_size())))
      return memo[&b] = Ends;
    // A bodyless function returns or blocks, either of which ends this path
    // (see call() below), as long as no handler of the program can run. A
    // jump may resume the loop; a false assume would be UB.
    if (callee->isDeclaration()) {
      if (jumps(name) || callee->getIntrinsicID() == Intrinsic::assume)
        return memo[&b] = Unknown;
      continue;
    }
    unsigned inner = paths(callee->getEntryBlock(), memo, depth + 1);
    if (inner & Unknown || !inner)
      return memo[&b] = Unknown;
    if (inner == Ends)
      return memo[&b] = Ends;
  }
  const Instruction *term = b.getTerminator();
  if (isa<ReturnInst>(term))
    r = Returns;
  else if (isa<CondBrInst, UncondBrInst, SwitchInst>(term))
    for (const BasicBlock *next : successors(&b))
      r |= paths(*next, memo, depth + 1);
  else
    r = Unknown;
  return memo[&b] = r;
}

// Every run that takes the edge into exit ends after finitely many steps, so
// for termination the branch may assume the other edge's condition. Returning
// from the entry function ends the run too; atexit or signal handlers could
// then run program code, but registering one takes a function's address,
// which the caller rules out.
static bool ends(const BasicBlock &exit, bool entry,
                 DenseMap<const BasicBlock *, unsigned> &memo) {
  unsigned r = paths(exit, memo);
  return r && !(r & Unknown) && (entry || r == Ends);
}

// Replace each branch with one side that ends the run by an assumption of the
// other side's condition, tagged as trusted, then drop the blocks only those
// sides reached. Branches in loops stay, as their ending side may be the exit
// that bounds the loop (a loop in main followed by return). Every branch is
// decided before any changes, as the memo holds blocks of all the functions.
static void assumeExits(ArrayRef<Function *> functions, const Function &entry, MDNode *origin) {
  DenseMap<const BasicBlock *, unsigned> memo;
  SmallVector<std::pair<CondBrInst *, unsigned>, 8> rewrites; // branch, kept successor
  for (Function *f : functions) {
    DominatorTree dt(*f);
    LoopInfo li(dt);
    for (BasicBlock &b : *f)
      if (auto *br = dyn_cast<CondBrInst>(b.getTerminator()); br && !li.getLoopFor(&b)) {
        bool first = ends(*br->getSuccessor(0), f == &entry, memo);
        if (first != ends(*br->getSuccessor(1), f == &entry, memo))
          rewrites.push_back({br, first ? 1u : 0u});
      }
  }
  for (auto [br, kept] : rewrites) {
    IRBuilder<> builder(br);
    Value *cond = br->getCondition();
    builder.CreateAssumption(kept ? builder.CreateNot(cond) : cond)
        ->setMetadata("vereda.verifier.assume", origin);
    builder.CreateBr(br->getSuccessor(kept))->setDebugLoc(br->getDebugLoc());
    br->getSuccessor(!kept)->removePredecessor(br->getParent());
    br->eraseFromParent();
  }
  for (Function *f : functions)
    removeUnreachableBlocks(*f);
}

// The proof copy may optimize only total integer operations. LLVM's UB
// reasoning about a load/store, division or poison could otherwise remove an
// infinite path, even if an inferred assume no longer survives the passes.
static bool totalIntegerSSA(const Function &f, const MDNode *origin,
                            const SmallPtrSetImpl<Function *> *recursive = nullptr) {
  if (!f.getReturnType()->isVoidTy() && !f.getReturnType()->isIntegerTy())
    return false;
  for (const Argument &arg : f.args())
    if (!arg.getType()->isIntegerTy())
      return false;
  for (const Instruction &inst : instructions(f)) {
    if (!inst.getType()->isVoidTy() && !inst.getType()->isIntegerTy())
      return false;
    for (const Value *operand : inst.operands())
      if (!isa<Instruction, Argument, ConstantInt, BasicBlock, Function>(operand))
        return false;
    switch (inst.getOpcode()) {
    case Instruction::PHI: case Instruction::Add: case Instruction::Sub:
    case Instruction::Mul: case Instruction::And: case Instruction::Or:
    case Instruction::Xor: case Instruction::Select:
    case Instruction::Trunc: case Instruction::ZExt: case Instruction::SExt:
    case Instruction::CondBr: case Instruction::UncondBr: case Instruction::Ret:
      break;
    case Instruction::ICmp:
      if (!inst.getOperand(0)->getType()->isIntegerTy())
        return false;
      break;
    case Instruction::Shl: case Instruction::LShr: case Instruction::AShr: {
      auto *count = dyn_cast<ConstantInt>(inst.getOperand(1));
      if (!count || count->getValue().uge(inst.getOperand(0)->getType()->getIntegerBitWidth()))
        return false;
      break;
    }
    case Instruction::Call: {
      auto &call = cast<CallInst>(inst);
      const Function *callee = ir::calledFunction(call);
      bool nondet = callee && callee->isDeclaration() &&
                    callee->getName().starts_with("__VERIFIER_nondet_") &&
                    call.arg_empty() && call.getType()->isIntegerTy() &&
                    !callee->isVarArg() && callee->arg_empty() &&
                    callee->getFunctionType() == call.getFunctionType() &&
                    call.getCallingConv() == CallingConv::C &&
                    callee->getCallingConv() == CallingConv::C &&
                    !call.hasOperandBundles();
      bool trusted = origin && call.getIntrinsicID() == Intrinsic::assume &&
                     call.getMetadata("vereda.verifier.assume") == origin;
      bool descent = recursive && callee && recursive->contains(callee) &&
                     call.getFunctionType() == callee->getFunctionType() &&
                     call.getCallingConv() == CallingConv::C &&
                     callee->getCallingConv() == CallingConv::C &&
                     !call.hasOperandBundles();
      bool blocks = recursive && verifierAssume(call);
      if (call.isTailCall() || (!trusted && !nondet && !descent && !blocks))
        return false;
      break;
    }
    default:
      return false;
    }
  }
  return true;
}

// Share the expression for a helper's result before the next inlining
// round copies it. In a chain calling the previous level at a and a+1,
// the two copies overlap at every interior offset. Normalize the constant
// offsets modulo the integer width so (a+1)+k and a+(k+1) share a node.
// The proof copy has already dropped poison flags. Only merge identical
// pure operations dominated by the earlier occurrence in the same block.
// In particular two nondet calls must still make independent choices.
static void shareHelperExpressions(Function &f) {
  struct Expression {
    static unsigned getHashValue(const Instruction *i) {
      return hash_combine(i->getOpcode(), i->getType(),
                          hash_combine_range(i->value_op_begin(), i->value_op_end()));
    }
    static bool isEqual(const Instruction *a, const Instruction *b) {
      return a->isIdenticalTo(b);
    }
  };
  auto normalize = [](Instruction &i) -> Value * {
    using namespace PatternMatch;
    Value *base, *x;
    ConstantInt *offset, *inner;
    if (!match(&i, m_c_Add(m_Value(base), m_ConstantInt(offset))) &&
        !match(&i, m_Sub(m_Value(base), m_ConstantInt(offset))))
      return &i;
    APInt delta = offset->getValue();
    if (i.getOpcode() == Instruction::Sub)
      delta.negate();
    if (match(base, m_c_Add(m_Value(x), m_ConstantInt(inner)))) {
      base = x;
      delta += inner->getValue();
    }
    if (delta.isZero())
      return base;
    if (base == i.getOperand(0) && i.getOpcode() == Instruction::Add)
      return &i;
    return BinaryOperator::CreateAdd(base, ConstantInt::get(i.getContext(), delta),
                                     "", i.getIterator());
  };
  for (BasicBlock &block : f) {
    for (Instruction &i : make_early_inc_range(block)) {
      if (Value *v = normalize(i); v != &i) {
        i.replaceAllUsesWith(v);
        i.eraseFromParent();
      }
    }
    DenseSet<Instruction *, Expression> seen;
    for (Instruction &i : make_early_inc_range(block)) {
      if (!isa<BinaryOperator, CastInst, ICmpInst, SelectInst>(i))
        continue;
      auto [it, fresh] = seen.insert(&i);
      if (!fresh) {
        i.replaceAllUsesWith(*it);
        i.eraseFromParent();
      }
    }
  }
}

// A private array can hold both the counter and its limit. Account for every
// use, including variable GEPs. A variable address is a constant plus multiples
// of 2^k, modulo the pointer index width. Equal-width aligned integer accesses
// with different residues cannot overlap, even when an index wraps or is out
// of bounds. This uses neither LLVM alias promises nor UB-based elimination.
static bool promoteFixedCells(Function &f) {
  const DataLayout &dl = f.getDataLayout();
  // The walker advances offsets at pointer width. Do not mix that arithmetic
  // with a different GEP index width in this proof.
  if (dl.getIndexSizeInBits(0) != dl.getPointerSizeInBits(0))
    return false;
  DominatorTree dt(f);
  SmallVector<AllocaInst *, 8> slots;
  SmallVector<AllocaInst *, 8> objects;
  for (Instruction &inst : f.getEntryBlock())
    if (auto *a = dyn_cast<AllocaInst>(&inst); a && a->isStaticAlloca() && !a->getAddressSpace())
      objects.push_back(a);

  for (AllocaInst *a : objects) {
    auto size = a->getAllocationSize(dl);
    if (!size || size->isScalable())
      continue;
    struct Cell {
      SmallVector<LoadInst *, 4> loads;
      SmallVector<StoreInst *, 4> stores;
    };
    SmallDenseMap<uint64_t, Cell, 4> cells;
    unsigned bits = dl.getIndexSizeInBits(0);
    struct Address {
      Value *ptr;
      APInt offset;
      // bits means a constant address; otherwise the variable part is a
      // multiple of 2^variableBits. Losing correlations only rejects proofs.
      unsigned variableBits;
    };
    SmallVector<Address, 8> variableAccesses;
    SmallVector<Instruction *, 2> starts, ends;
    Type *type = nullptr;
    SmallVector<Address, 8> addresses{{a, APInt(bits, 0), bits}};
    auto collect = [&](const Address &address) {
      auto [ptr, offset, variableBits] = address;
      for (User *user : ptr->users()) {
        if (auto *gep = dyn_cast<GetElementPtrInst>(user)) {
          APInt delta(bits, 0);
          SmallMapVector<Value *, APInt, 4> variables;
          if (gep->getPointerOperand() != ptr ||
              !gep->collectOffset(dl, bits, variables, delta))
            return false;
          unsigned nextBits = variableBits;
          for (const auto &[index, stride] : variables)
            nextBits = std::min(nextBits, stride.countr_zero());
          APInt nextOffset = offset + delta;
          if (nextBits == bits &&
              (nextOffset.isNegative() || nextOffset.getLimitedValue() > size->getFixedValue()))
            return false;
          addresses.push_back({gep, nextOffset, nextBits});
          continue;
        }
        if (auto *call = dyn_cast<CallInst>(user); call && ptr == a &&
            call->arg_size() == 1 && call->getArgOperand(0) == a &&
            call->getType()->isVoidTy() && !call->hasOperandBundles()) {
          if (call->getIntrinsicID() == Intrinsic::lifetime_start)
            starts.push_back(call);
          else if (call->getIntrinsicID() == Intrinsic::lifetime_end)
            ends.push_back(call);
          else if (!call->getCalledFunction() || !call->getCalledFunction()->isDeclaration() ||
                   call->getCalledFunction()->getName() != "__vereda_uninitialised")
            return false;
          continue;
        }
        Type *access;
        if (auto *load = dyn_cast<LoadInst>(user); load && load->isSimple()) {
          access = load->getType();
          if (variableBits == bits)
            cells[offset.getZExtValue()].loads.push_back(load);
          else
            variableAccesses.push_back(address);
        } else if (auto *store = dyn_cast<StoreInst>(user);
                   store && store->getPointerOperand() == ptr && store->isSimple()) {
          access = store->getValueOperand()->getType();
          if (variableBits == bits)
            cells[offset.getZExtValue()].stores.push_back(store);
          else
            variableAccesses.push_back(address);
        } else {
          return false;
        }
        if ((type && type != access) || !access->isIntegerTy() ||
            access->getIntegerBitWidth() % 8)
          return false;
        type = access;
        uint64_t bytes = type->getIntegerBitWidth() / 8;
        if (offset.urem(bytes))
          return false;
        if (variableBits == bits ? bytes > size->getFixedValue() - offset.getZExtValue()
                                 : !isPowerOf2_64(bytes) || Log2_64(bytes) > variableBits)
          return false;
      }
      return true;
    };
    bool valid = true;
    while (valid && !addresses.empty()) {
      Address address = addresses.pop_back_val();
      valid = collect(address);
    }
    if (!valid)
      continue;
    for (auto &[offset, cell] : cells) {
      // All accesses have the same width and alignment. A matching residue
      // may alias: retain that cell in memory. Include reads, since they must
      // still observe writes to the cell. A different residue proves
      // disjointness for every value of every variable index.
      if (any_of(variableAccesses, [&](const Address &access) {
            return (access.offset - APInt(bits, offset)).countr_zero() >= access.variableBits;
          }))
        continue;
      // Every read must follow a write in the same lifetime. Reject a
      // possible path from an end to a read, even across a loop backedge.
      if (cell.loads.empty() || !any_of(cell.stores, [&](StoreInst *store) {
            return all_of(starts, [&](Instruction *s) { return dt.dominates(s, store); }) &&
                   all_of(cell.loads, [&](LoadInst *load) { return dt.dominates(store, load); });
          }) || any_of(ends, [&](Instruction *end) {
            return any_of(cell.loads, [&](LoadInst *load) {
              return isPotentiallyReachable(end, load);
            });
          }))
        continue;
      IRBuilder<> builder(&*f.getEntryBlock().getFirstInsertionPt());
      auto *slot = builder.CreateAlloca(type, nullptr, "termination.cell");
      slots.push_back(slot);
      for (LoadInst *load : cell.loads)
        load->setOperand(LoadInst::getPointerOperandIndex(), slot);
      for (StoreInst *store : cell.stores)
        store->setOperand(StoreInst::getPointerOperandIndex(), slot);
    }
  }
  if (slots.empty())
    return false;
  PromoteMemToReg(slots, dt);
  return true;
}

// The walker uses bitvectors rather than LLVM poison promises. Weaken only
// the copy, preserving debug locations and our unforgeable origin token.
static void weakenCopy(Function &f, MDNode *origin = nullptr) {
  f.setAttributes(AttributeList{});
  for (Instruction &inst : instructions(f)) {
    inst.dropPoisonGeneratingFlags();
    if (auto *call = dyn_cast<CallBase>(&inst)) {
      call->setAttributes(AttributeList{});
      if (Function *callee = ir::calledFunction(*call))
        callee->setAttributes(callee->isIntrinsic()
                                 ? Intrinsic::getAttributes(f.getContext(), callee->getIntrinsicID(),
                                                            callee->getFunctionType())
                                 : AttributeList{});
    }
    SmallVector<std::pair<unsigned, MDNode *>, 4> metadata;
    inst.getAllMetadataOtherThanDebugLoc(metadata);
    for (auto [kind, node] : metadata)
      if (!origin || kind != f.getContext().getMDKindID("vereda.verifier.assume") ||
          node != origin)
        inst.setMetadata(kind, nullptr);
  }
}

// Replace an integer or void call by a fresh nondet value of its type.
static void replaceByNondet(CallInst *call) {
  if (!call->getType()->isVoidTy()) {
    std::string name = "__VERIFIER_nondet_termination_i" +
                       std::to_string(call->getType()->getIntegerBitWidth());
    // Function::Create gives a fresh declaration even if the source used
    // this name, so no existing definition or signature supplies behaviour.
    auto *nondet = Function::Create(FunctionType::get(call->getType(), false),
                                    GlobalValue::ExternalLinkage, name, call->getModule());
    IRBuilder<> builder(call);
    call->replaceAllUsesWith(builder.CreateCall(nondet));
  }
  call->eraseFromParent();
}

// Why an inline asm ir left in place may hide a loop from the proof and the
// walk, or nothing when it runs to its end and goes on at the next
// instruction: x86 AT&T code whose every statement is one of these.
// A move, a port read or write, a bit test or a subtract with borrow: none of
// them jumps, calls, loops or waits, and one that faults ends the run.
// A string instruction, alone or under a repeat prefix: each step takes one
// from the count register and the repeat ends at zero, so it ends after at
// most 2^64 steps. The walker gives an asm's register outputs unknown values
// and keeps memory as it is, so one that writes memory (ins, movs, stos)
// passes only where the asm says it writes memory, which the walker then
// makes unknown, or refuses under memory-safety checking.
// A call to a symbol the module does not define, as a call to a bodyless
// function: it returns or blocks, unless it may call back into the program.
// It may also write through what it is given, so it too passes only where
// the asm says it writes memory, but for the kernel's __get_user_N, which
// read user memory into registers and call nothing. No call passes while
// any asm of the module, reached or not, may define a symbol, nor with
// module-level asm, nor to a linker's __start_ or __stop_ symbol. A label, a directive, any other prefix (lock) or
// mnemonic and a control character are refused, so jumps and code in
// another section stay refused.
// This proof takes no fact about memory or a result across the asm.
static std::string refusedAsm(const CallBase &c, bool callbacks) {
  const std::string refused = "inline assembly";
  auto *ia = dyn_cast<InlineAsm>(c.getCalledOperand());
  if (!ia || !isa<CallInst>(c) || c.doesNotReturn() || c.hasOperandBundles() || ia->canThrow() ||
      ia->getDialect() != InlineAsm::AD_ATT || !c.getModule()->getTargetTriple().isX86() ||
      // The assembler ends a statement at a carriage return too.
      any_of(ia->getAsmString(), [](char ch) { return !isPrint(ch) && ch != '\t' && ch != '\n'; }))
    return refused;
  // As the walker has it (ir::registerOnlyAsm); an asm goto is refused above.
  bool writesMemory = any_of(ia->ParseConstraints(), [](const InlineAsm::ConstraintInfo &ci) {
    return (ci.Type == InlineAsm::isOutput && ci.isIndirect) ||
           (ci.Type == InlineAsm::isClobber && ci.Codes[0] == "{memory}");
  });
  bool repeat = false; // a repeat prefix waits for its string instruction
  SmallVector<StringRef, 8> statements;
  SplitString(ia->getAsmString(), statements, "\n;");
  for (StringRef statement : statements) {
    SmallVector<StringRef, 4> words;
    SplitString(statement, words, " \t");
    ArrayRef<StringRef> w(words);
    if (w.empty())
      continue;
    if (is_contained<StringRef>({"rep", "repe", "repz", "repne", "repnz"}, w[0])) {
      if (repeat)
        return refused;
      repeat = true;
      w = w.drop_front();
      if (w.empty())
        continue;
    }
    StringRef mnemonic = w[0];
    bool reads = is_contained<StringRef>({"outsb", "outsw", "outsl", "lodsb", "lodsw", "lodsl",
                                          "lodsq", "cmpsb", "cmpsw", "cmpsl", "cmpsq", "scasb",
                                          "scasw", "scasl", "scasq"},
                                         mnemonic);
    bool writes = is_contained<StringRef>({"insb", "insw", "insl", "movsb", "movsw", "movsl",
                                           "movsq", "stosb", "stosw", "stosl", "stosq"},
                                          mnemonic);
    if (reads || writes) {
      if (w.size() != 1 || (writes && !writesMemory))
        return refused;
      repeat = false;
      continue;
    }
    if (repeat)
      return refused;
    if (mnemonic == "call") {
      StringRef symbol = w.size() == 2 ? w[1] : "";
      const GlobalValue *defined = ir::asmSymbol(*c.getModule(), symbol);
      if (symbol.empty() || isDigit(symbol[0]) ||
          !all_of(symbol, [](char ch) { return isAlnum(ch) || ch == '_'; }) ||
          (defined && !defined->isDeclaration()) || jumps(symbol) ||
          // The linker points these at a section, which an asm may fill
          // with code.
          symbol.starts_with("__start_") || symbol.starts_with("__stop_") ||
          // ir keeps every asm that may define a symbol, reached or not.
          any_of(*c.getModule(), [](const Function &f) {
            return any_of(instructions(f), [](const Instruction &inst) {
              auto *other = dyn_cast<CallBase>(&inst);
              auto *text = other ? dyn_cast<InlineAsm>(other->getCalledOperand()) : nullptr;
              return text && ir::asmMayDefineSymbol(*text);
            });
          }))
        return refused;
      if (is_contained<StringRef>({"__get_user_1", "__get_user_2", "__get_user_4",
                                   "__get_user_8", "__get_user_X"},
                                  symbol))
        continue;
      if (!writesMemory)
        return refused;
      if (callbacks && !callsNothing(symbol))
        return "call to " + symbol.str() + " from inline assembly";
      continue;
    }
    if (!is_contained<StringRef>({"mov", "movb", "movw", "movl", "movq", "inb", "inw", "inl",
                                  "outb", "outw", "outl", "bt", "btw", "btl", "btq", "sbb",
                                  "sbbb", "sbbw", "sbbl", "sbbq"},
                                 mnemonic))
      return refused;
  }
  return repeat ? refused : "";
}

void Prover::call(CallBase &c, SmallVectorImpl<Function *> &callees) {
  auto *callee = ir::calledFunction(c);
  std::string at = " at " + ir::location(c).display();
  // The loader certifies the original pointer's possible functions, but
  // leaves the walker's full dispatch chain intact. Other direct branches
  // are unreachable; its unknown fallthrough can only be null, which has
  // a safety property but cannot call back into a program function.
  if (ir::terminationExcludes(c))
    return;
  // ir lowers the inline assembly it knows; the walker gives the outputs of
  // the rest unknown values, or refuses one that may write memory.
  if (c.isInlineAsm()) {
    if (std::string why = refusedAsm(c, callbacks); !why.empty())
      note(result.unseen, why + at +
                              (why.starts_with("call to ")
                                   ? ", which may call a function whose address is taken"
                                   : ""));
    return;
  }
  // ir lowers indirect calls to direct ones.
  if (!callee)
    return note(result.unseen, "indirect call" + at);
  // This certificate needs an ordinary call with a matching signature.
  // The walker also models absent formals, but this proof does not bind them.
  if (isa<InvokeInst>(c) || (c.getFunctionType() != callee->getFunctionType() && !callee->isDeclaration()))
    return note(result.unseen, "invoke or call with a mismatched signature" + at);
  if (jumps(callee->getName()))
    return note(result.unseen, "non-local jump" + at);
  // ir's mark for an asm that may call or jump into the program, which it
  // sets from the asms it has before it lowers any (a bare label goes).
  if (callee->getName() == "__vereda_unsupported_asm_transfer")
    return note(result.unseen, "inline assembly" + at);
  // SCEV would take the condition as known, which C leaves undefined when false.
  if (callee->getIntrinsicID() == Intrinsic::assume &&
      (!verifierOrigin || c.getMetadata("vereda.verifier.assume") != verifierOrigin))
    return note(result.unbounded, "__builtin_assume" + at);
  if (!callee->isDeclaration()) {
    callees.push_back(callee);
    return;
  }
  // A bodyless function that does not return blocks, which does not violate
  // termination (sv-benchmarks' properties/termination.md); one that calls
  // back into the program might run a loop of it.
  if (callbacks && !callee->isIntrinsic() && !callsNothing(callee->getName()))
    note(result.unseen, "call to " + demangle(callee->getName()) + at +
                            ", which may call a function whose address is taken");
}

// Whether l terminates without a ranking: SCEV counts it.
static bool boundedAlone(Loop &l, Loops &loops) {
  return !isa<SCEVCouldNotCompute>(loops.scev().getSymbolicMaxBackedgeTakenCount(&l));
}

void Prover::visit(Function &entry) {
  SmallVector<std::pair<Function *, bool>, 16> work{{&entry, false}};
  while (!work.empty()) {
    auto [f, leaving] = work.pop_back_val();
    if (leaving) {
      visited[f] = true;
      continue;
    }
    if (auto it = visited.find(f); it != visited.end()) {
      if (!it->second)
        note(result.unbounded, "recursion through " + demangle(f->getName()));
      continue;
    }
    visited[f] = false;
    work.push_back({f, true});
    DominatorTree dt(*f);
    LoopInfo li(dt);
    // ir makes every cycle a natural loop; one that is not would escape LoopInfo.
    ReversePostOrderTraversal<Function *> rpot(f);
    if (containsIrreducibleCFG<BasicBlock *>(rpot, li))
      note(result.unseen, "irreducible control flow in " + demangle(f->getName()));
    if (countLoops) {
      Loops loops(*f, dt, li, tlii, {}, false);
      bool freshProof = true;
      for (Loop *l : li.getLoopsInPreorder())
        if (!boundedAlone(*l, loops) &&
            !(proveLoop && proveLoop(*l, dt, li, loops, std::exchange(freshProof, false))))
          note(result.unbounded, "SCEV cannot bound the loop at " +
                                     ir::location(l->getStartLoc(), f->getName()).display());
    }
    SmallVector<Function *, 8> callees;
    for (Instruction &inst : instructions(*f))
      if (auto *c = dyn_cast<CallBase>(&inst))
        call(*c, callees);
    for (Function *callee : reverse(callees))
      work.push_back({callee, false});
  }
}

Termination termination(Function &entry, function_ref<bool(Loop &, DominatorTree &, LoopInfo &, Loops &, bool)> proveLoop) {
  Module &m = *entry.getParent();
  Prover p{TargetLibraryInfoImpl(m.getTargetTriple()), addressTaken(m)};
  // ir keeps them all, used or not.
  if (any_of(m.global_values(), [](GlobalValue &g) { return ir::runsAtLoad(g); }))
    Prover::note(p.result.unseen, "constructors, destructors or ifuncs");
  // Module-level assembly can list functions in those sections too
  // (.pushsection .init_array), where no global shows them.
  if (!m.getModuleInlineAsm().empty())
    Prover::note(p.result.unseen, "module-level assembly");
  // Audit the original reachable program before optimizing a proof copy. In
  // particular an unreachable builtin assume, callback or recursive call must
  // not disappear and turn a refusal into a proof.
  p.countLoops = false;
  p.visit(entry);
  Prover::note(p.result.unbounded, p.result.unseen);
  if (!p.result.unbounded.empty())
    return p.result;

  // Count loops on the original.
  auto counted = [&] {
    p.proveLoop = proveLoop;
    p.visited.clear();
    p.countLoops = true;
    p.visit(entry);
    Prover::note(p.result.unbounded, p.result.unseen);
    return p.result;
  };
  bool hasAssumptions = any_of(p.visited, [](const auto &item) {
    return any_of(instructions(*item.first), [](const Instruction &inst) {
      auto *call = dyn_cast<CallBase>(&inst);
      return call && verifierAssume(*call);
    });
  });
  // A branch into a run's end gives an assumption too, unless exit or a
  // signal may run a handler of the program.
  if (!hasAssumptions && p.callbacks)
    return counted();
  auto copy = CloneModule(m);
  // Existing declarations must not lend caller-written UB promises to an
  // intrinsic inserted by our builder or by the optimization passes.
  for (Function &f : *copy)
    if (f.isIntrinsic())
      f.setAttributes(Intrinsic::getAttributes(f.getContext(), f.getIntrinsicID(), f.getFunctionType()));
  MDNode *origin = MDNode::getDistinct(copy->getContext(), {});
  Function *main = copy->getFunction(entry.getName());
  SmallVector<Function *, 16> functions;
  for (const auto &item : p.visited) {
    Function *f = copy->getFunction(item.first->getName());
    functions.push_back(f);
    weakenCopy(*f);
    for (auto it = inst_begin(f), end = inst_end(f); it != end;) {
      Instruction &inst = *it++;
      auto *call = dyn_cast<CallInst>(&inst);
      if (!call || !verifierAssume(*call))
        continue;
      IRBuilder<> builder(call);
      auto *assumption = builder.CreateAssumption(
          verifierCondition(call->getArgOperand(0), builder));
      assumption->setMetadata("vereda.verifier.assume", origin);
      call->eraseFromParent();
    }
  }
  if (!p.callbacks)
    assumeExits(functions, *main, origin);
  // A helper is loop-free total integer code without an assumption once its
  // own helper calls are inlined (totalIntegerSSA checks those calls as it
  // checks a recursive component's). Inlining a call to one gives SCEV only
  // its result. Where no branch, assumption, memory access, other call or
  // return to a caller depends on that result, a fresh nondet value stands
  // for it with the same counts, where inlining a chain of helpers each
  // calling the next twice copies the last one exponentially often (#1314).
  SmallPtrSet<Function *, 16> helpers;
  {
    SmallVector<Function *, 16> loopFree;
    for (Function *f : functions)
      if (LoopInfo(DominatorTree(*f)).empty())
        loopFree.push_back(f);
    for (bool grown = true; grown;) {
      grown = false;
      for (Function *f : loopFree)
        if (!helpers.contains(f) && totalIntegerSSA(*f, nullptr, &helpers)) {
          helpers.insert(f);
          grown = true;
        }
    }
  }
  // Debug variable records survive merging their instructions and would
  // still double at every level. Keep source locations for diagnostics.
  for (Function *f : helpers)
    for (Instruction &inst : instructions(*f))
      inst.dropDbgRecords();
  for (Function *f : functions) {
    auto helperCall = [&](Instruction &inst) {
      auto *call = dyn_cast<CallInst>(&inst);
      Function *callee = call ? ir::calledFunction(*call) : nullptr;
      return callee && helpers.contains(callee) &&
             call->getFunctionType() == callee->getFunctionType() &&
             !call->hasOperandBundles() && !call->isMustTailCall();
    };
    SmallPtrSet<Instruction *, 32> used;
    SmallVector<Instruction *, 64> work;
    for (Instruction &inst : instructions(*f))
      if (!helperCall(inst) && !(isa<ReturnInst>(inst) && f == main) &&
          !is_contained<unsigned>({Instruction::PHI, Instruction::Add, Instruction::Sub,
                                   Instruction::Mul, Instruction::And, Instruction::Or,
                                   Instruction::Xor, Instruction::Select, Instruction::Trunc,
                                   Instruction::ZExt, Instruction::SExt, Instruction::ICmp,
                                   Instruction::Shl, Instruction::LShr, Instruction::AShr},
                                  inst.getOpcode()) &&
          used.insert(&inst).second)
        work.push_back(&inst);
    while (!work.empty())
      for (Value *operand : work.pop_back_val()->operands())
        if (auto *inst = dyn_cast<Instruction>(operand); inst && used.insert(inst).second)
          work.push_back(inst);
    SmallVector<CallInst *, 8> unused;
    for (Instruction &inst : instructions(*f))
      if (helperCall(inst) && !used.contains(&inst))
        unused.push_back(cast<CallInst>(&inst));
    for (CallInst *call : unused)
      replaceByNondet(call);
  }
  // The functions the copy's entry still reaches.
  auto reach = [&] {
    SmallVector<Function *, 16> reached{main};
    SmallPtrSet<Function *, 16> seen{main};
    for (size_t i = 0; i < reached.size(); ++i)
      for (Instruction &inst : instructions(*reached[i]))
        if (auto *call = dyn_cast<CallInst>(&inst))
          if (Function *callee = ir::calledFunction(*call);
              callee && !callee->isDeclaration() && seen.insert(callee).second)
            reached.push_back(callee);
    return reached;
  };
  SmallVector<Function *, 16> reached = reach();
  // Inline loop-free callees left with only total integer operations, such
  // as assume_abort_if_not, so their assumptions reach the caller's loops.
  // The audit above rules out recursion.
  bool summarized = false;
  for (bool inlined = true; inlined;) {
    inlined = false;
    SmallVector<CallInst *, 8> calls; // inlining splits blocks: collect first
    for (Function *f : reached)
      for (Instruction &inst : instructions(*f))
        if (auto *call = dyn_cast<CallInst>(&inst))
          if (Function *callee = ir::calledFunction(*call);
              callee && !callee->isDeclaration() && totalIntegerSSA(*callee, origin) &&
              LoopInfo(DominatorTree(*callee)).empty())
            calls.push_back(call);
    SmallPtrSet<Function *, 16> changed;
    for (CallInst *call : calls) {
      Function *caller = call->getFunction();
      InlineFunctionInfo info;
      if (InlineFunction(*call, info).isSuccess()) {
        inlined = true;
        if (helpers.contains(caller))
          changed.insert(caller);
      }
    }
    for (Function *f : changed) {
      if (totalIntegerSSA(*f, nullptr)) {
        shareHelperExpressions(*f);
        summarized = true;
      }
    }
  }
  reached = reach();
  bool trusted = any_of(reached, [&](Function *f) {
    return any_of(instructions(*f), [&](const Instruction &inst) {
      return inst.getMetadata("vereda.verifier.assume") == origin;
    });
  });
  // Mem2reg may collapse a phi of undef writes to one invariant undef.
  // The walker instead chooses a fresh value per use. Promoting one function
  // must not unlock a count using such a constant in another function. Check
  // the entire reached copy before changing any cell; retain the old routes
  // when this additional proof is unavailable.
  auto definedOperands = [](Function *f) {
    return all_of(instructions(*f), [](const Instruction &inst) {
      return all_of(inst.operands(), [](const Value *operand) {
        return !isa<Constant>(operand) || isGuaranteedNotToBeUndefOrPoison(operand);
      });
    });
  };
  if (all_of(reached, definedOperands)) {
    // Promote disjoint fixed stack cells on an independent copy.
    ValueToValueMapTy map;
    auto loopCopy = CloneModule(*copy, map);
    MDNode *loopOrigin = MDNode::getDistinct(copy->getContext(), {});
    bool loopPromoted = false, copyValid = true;
    for (Function *f : reached) {
      Function *g = cast<Function>(map.lookup(f));
      for (Instruction &inst : instructions(*f))
        if (inst.getMetadata("vereda.verifier.assume") == origin)
          cast<Instruction>(map.lookup(&inst))->setMetadata("vereda.verifier.assume", loopOrigin);
      copyValid = definedOperands(g);
      if (copyValid) {
        loopPromoted |= promoteFixedCells(*g);
        copyValid = definedOperands(g);
      }
      if (!copyValid)
        break;
      weakenCopy(*g, loopOrigin);
    }
    if (loopPromoted && copyValid && all_of(reached, [&](Function *f) {
          return !verifyFunction(*cast<Function>(map.lookup(f)));
        })) {
      Prover raw{TargetLibraryInfoImpl(loopCopy->getTargetTriple()), p.callbacks};
      raw.result = p.result;
      raw.verifierOrigin = loopOrigin;
      raw.visit(*cast<Function>(map.lookup(main)));
      Prover::note(raw.result.unbounded, raw.result.unseen);
      if (raw.result.unbounded.empty())
        return raw.result;
    }
  }
  // Even without assumptions the copy now exposes the chain's recurrence
  // to SCEV. Keep the original counting fallback if it cannot prove a bound.
  if (!trusted && !summarized)
    return counted();
  if (any_of(reached, [&](Function *f) { return !totalIntegerSSA(*f, origin); })) {
    // Ask SCEV without the optimization passes, retaining memory operations
    // and using only the verified assumptions on this proof copy.
    bool memory = any_of(reached, [](Function *f) {
      return any_of(instructions(*f), [](const Instruction &inst) {
        return isa<AllocaInst, GetElementPtrInst, LoadInst, StoreInst, MemIntrinsic>(inst);
      });
    });
    if (trusted && memory) {
      Prover raw{TargetLibraryInfoImpl(copy->getTargetTriple()), p.callbacks};
      raw.result = p.result;
      raw.verifierOrigin = origin;
      raw.visit(*main);
      Prover::note(raw.result.unbounded, raw.result.unseen);
      if (raw.result.unbounded.empty())
        return raw.result;
    }
    return counted();
  }
  {
    // Simplify the short-circuit condition before SCEV reads assumptions. All
    // analyses below are constructed afresh on this copy, never on walked IR.
    LoopAnalysisManager lam;
    FunctionAnalysisManager fam;
    CGSCCAnalysisManager cgam;
    ModuleAnalysisManager mam;
    PassBuilder pb;
    pb.registerModuleAnalyses(mam);
    pb.registerCGSCCAnalyses(cgam);
    pb.registerFunctionAnalyses(fam);
    pb.registerLoopAnalyses(lam);
    pb.crossRegisterProxies(lam, fam, cgam, mam);
    FunctionPassManager passes;
    passes.addPass(SimplifyCFGPass());
    passes.addPass(InstCombinePass());
    for (Function *f : reached) {
      passes.run(*f, fam);
      weakenCopy(*f, origin);
    }
  }
  Termination audited = p.result;
  p.visited.clear();
  p.countLoops = true;
  p.verifierOrigin = origin;
  p.visit(*main);
  if (!p.result.unbounded.empty()) {
    // Keep the existing fallback's inclusive-bound rewrites and diagnostics.
    p.result = audited;
    p.verifierOrigin = nullptr;
    return counted();
  }
  Prover::note(p.result.unbounded, p.result.unseen);
  return p.result;
}

} // namespace vereda::analysis
