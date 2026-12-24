#include "analysis/reachability.h"
#include "analysis/writes.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::analysis {

// A defined object's address is private to the memory model until exposed.
// Only direct, whole-object accesses are allowed. Exclude model state,
// whose implicit uses need not be LLVM operands.
static ConstantInt *invariantValue(GlobalVariable *g, GlobalVariable *&candidate) {
  if (!g->hasDefinitiveInitializer() || g->getAddressSpace() || g->isThreadLocal() ||
      g->getName().starts_with("__vereda_") || !g->getValueType()->isIntegerTy() ||
      g->getValueType()->getIntegerBitWidth() % 8)
    return nullptr;
  bool written = false;
  for (User *user : g->users()) {
    if (auto *store = dyn_cast<StoreInst>(user)) {
      if (!store->isSimple() || store->getPointerOperand() != g ||
          store->getValueOperand()->getType() != g->getValueType())
        return nullptr;
      // A summarized model can also update its own globals directly.
      if (store->getFunction()->getMetadata("vereda.linked.model"))
        return nullptr;
      written = true;
      continue;
    }
    auto *read = dyn_cast<LoadInst>(user);
    if (!read || !read->isSimple() || read->getType() != g->getValueType())
      return nullptr;
  }
  if (written) {
    if (!candidate)
      candidate = g;
    return nullptr;
  }
  return dyn_cast<ConstantInt>(g->getInitializer());
}

// Absence means unreachable, nullptr means unknown. A reachable point
// can lose its constant only once, including at loop and recursive joins.
template <typename T>
static bool merge(DenseMap<T *, ConstantInt *> &facts, T *point, ConstantInt *value) {
  auto [it, inserted] = facts.try_emplace(point, value);
  if (inserted)
    return true;
  if (!it->second || it->second == value)
    return false;
  it->second = nullptr;
  return true;
}

// Only skip the conversion dispatch for a terminated literal and matching
// promoted arguments. Other formats, including %n, need the ordinary walk.
static bool simpleLiteral(CallBase &call, Function &f, Value *literal) {
  unsigned arg = f.arg_size();
  StringRef bytes;
  if (!literal || !getConstantStringInfo(literal, bytes, false) || !bytes.contains('\0'))
    return false;
  StringRef fmt = bytes.take_front(bytes.find('\0'));
  while (fmt.contains('%')) {
    fmt = fmt.drop_front(fmt.find('%') + 1);
    if (fmt.empty())
      return false;
    char conv = fmt.front();
    fmt = fmt.drop_front();
    if (conv == '%')
      continue;
    if (arg == call.arg_size())
      return false;
    Type *type = call.getArgOperand(arg++)->getType();
    if (conv == 's' ? !type->isPointerTy()
                    : !StringRef("cdiouxX").contains(conv) || !type->isIntegerTy(32))
      return false;
  }
  return true;
}

// Read an exact initializer field. In particular, never fold padding or
// partly undefined bytes to a convenient tag or pointer.
static Constant *field(GlobalVariable &global, uint64_t offset, Type *type) {
  const DataLayout &dl = global.getDataLayout();
  Constant *value = global.getInitializer();
  while (value && value->getType() != type) {
    Type *t = value->getType();
    if (auto *s = dyn_cast<StructType>(t)) {
      const StructLayout *layout = dl.getStructLayout(s);
      if (offset >= layout->getSizeInBytes())
        return nullptr;
      unsigned i = layout->getElementContainingOffset(offset);
      offset -= layout->getElementOffset(i);
      value = value->getAggregateElement(i);
    } else if (auto *a = dyn_cast<ArrayType>(t)) {
      uint64_t bytes = dl.getTypeAllocSize(a->getElementType());
      if (!bytes || offset / bytes >= a->getNumElements())
        return nullptr;
      value = value->getAggregateElement(unsigned(offset / bytes));
      offset %= bytes;
    } else
      return nullptr;
  }
  return offset ? nullptr : value;
}

// Accept constant GEPs and full-width pointer arithmetic. Keep the base
// explicit so that a guard on another row cannot justify this load.
static Value *address(Value *v, uint64_t &offset, const DataLayout &dl) {
  int64_t n;
  Value *base = GetPointerBaseWithConstantOffset(v, n, dl);
  offset = n;
  auto *cast = dyn_cast<Operator>(base);
  if (!cast || cast->getOpcode() != Instruction::IntToPtr || n)
    return base;
  auto *add = dyn_cast<Operator>(cast->getOperand(0));
  if (!add || add->getOpcode() != Instruction::Add ||
      !add->getType()->isIntegerTy(dl.getPointerSizeInBits()))
    return base;
  auto *ptr = dyn_cast<Operator>(add->getOperand(0));
  auto *delta = dyn_cast<ConstantInt>(add->getOperand(1));
  if (!ptr || ptr->getOpcode() != Instruction::PtrToInt || !delta)
    return base;
  offset = delta->getZExtValue();
  return ptr->getOperand(0);
}

// Retention in llvm.compiler.used alone does not expose a pointer.
static bool unusedConstant(User *user) {
  SmallVector<User *> pending{user};
  SmallPtrSet<User *, 8> seen;
  while (!pending.empty()) {
    User *u = pending.pop_back_val();
    if (!seen.insert(u).second)
      continue;
    if (auto *g = dyn_cast<GlobalVariable>(u)) {
      if (g->getName() == "llvm.compiler.used" && g->use_empty())
        continue;
      if (!g->hasInitializer() || g->isExternallyInitialized() || !g->isConstant())
        return false;
    } else if (!isa<ConstantAggregate>(u))
      return false;
    pending.append(u->user_begin(), u->user_end());
  }
  return true;
}

// Audit the complete address-use graph. The table can be referenced by
// a single initializer slot in a descriptor. Audit that descriptor too,
// allowing disjoint updates but no other reader of the table pointer.
static bool privateTable(GlobalVariable &table, PHINode &row, LoadInst *seed,
                         GlobalVariable *descriptor, uint64_t slot) {
  const DataLayout &dl = table.getDataLayout();
  SmallVector<Value *> pending{&table};
  SmallPtrSet<Value *, 16> seen;
  if (descriptor)
    pending.push_back(descriptor);
  auto disjoint = [&](uint64_t off, Type *type) {
    TypeSize bytes = dl.getTypeStoreSize(type);
    uint64_t size = dl.getTypeAllocSize(descriptor->getValueType());
    return !bytes.isScalable() && off <= size && bytes <= size - off &&
           (off >= slot + dl.getPointerSize() || off + bytes <= slot);
  };
  while (!pending.empty()) {
    Value *v = pending.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    for (Use &use : v->uses()) {
      User *u = use.getUser();
      if (u == &row || u == seed) {
        pending.push_back(u);
        continue;
      }
      if (auto *load = dyn_cast<LoadInst>(u)) {
        if (!load->isSimple())
          return false;
        if (descriptor) {
          uint64_t off;
          Value *base = address(v, off, dl);
          if (base != &row && base != &table &&
              (base != descriptor || !disjoint(off, load->getType())))
            return false;
        }
        continue;
      }
      if (auto *store = dyn_cast<StoreInst>(u)) {
        uint64_t off;
        if (!descriptor || use.getOperandNo() != 1 || !store->isSimple() ||
            address(v, off, dl) != descriptor ||
            !disjoint(off, store->getValueOperand()->getType()))
          return false;
        continue;
      }
      if (auto *call = dyn_cast<CallInst>(u)) {
        Function *f = call->getCalledFunction();
        if (!f || f->isDeclaration() || f->getMetadata("vereda.linked.model") ||
            !call->isArgOperand(&use) || call->getArgOperandNo(&use) >= f->arg_size() ||
            !f->getArg(call->getArgOperandNo(&use))->use_empty())
          return false;
        continue;
      }
      if (descriptor && v == &table && table.hasOneUse()) {
        while (isa<ConstantAggregate>(u) && u->hasOneUse())
          u = *u->user_begin();
        if (u == descriptor)
          continue;
        return false;
      }
      if (isa<ConstantAggregate>(u) && unusedConstant(u))
        continue;
      auto *op = dyn_cast<Operator>(u);
      if (!op || use.getOperandNo() ||
          !(isa<GEPOperator>(op) || op->getOpcode() == Instruction::PtrToInt ||
            op->getOpcode() == Instruction::IntToPtr ||
            (op->getOpcode() == Instruction::Add && isa<ConstantInt>(op->getOperand(1)))))
        return false;
      pending.push_back(u);
    }
  }
  return true;
}

// Enumerate a constant-stride pointer recurrence up to a proven exit.
// A dominating edge can rule out the call, the backedge, or both. Without
// a proven stop the next load could be beyond the initializer.
static bool tableFormat(CallBase &call, Function &f, LoadInst &format) {
  const DataLayout &dl = call.getDataLayout();
  if (!format.isSimple() || format.getPointerAddressSpace() || !format.getType()->isPointerTy() ||
      dl.getPointerSizeInBits() > 64)
    return false;
  uint64_t offset;
  auto *row = dyn_cast<PHINode>(address(format.getPointerOperand(), offset, dl));
  if (!row || row->getNumIncomingValues() != 2 || !row->getType()->isPointerTy() ||
      row->getType()->getPointerAddressSpace())
    return false;
  DominatorTree dt(*call.getFunction());
  LoopInfo loops(dt);
  Loop *loop = loops.getLoopFor(row->getParent());
  if (!loop || loop->getHeader() != row->getParent() || !loop->getLoopLatch() ||
      !loop->getLoopPredecessor() || !loop->contains(call.getParent()))
    return false;
  BasicBlock *latch = loop->getLoopLatch();
  uint64_t stride;
  Value *next = row->getIncomingValueForBlock(latch);
  if (!isa<GEPOperator>(next) || address(next, stride, dl) != row || !stride || offset >= stride)
    return false;
  Value *first = row->getIncomingValueForBlock(loop->getLoopPredecessor());
  auto *seed = dyn_cast<LoadInst>(first);
  GlobalVariable *descriptor = nullptr;
  uint64_t slot = 0;
  auto valid = [](GlobalVariable *g) {
    return g && g->hasInitializer() && !g->isExternallyInitialized() && !g->isThreadLocal() &&
           !g->getAddressSpace() && !g->getName().starts_with("__vereda_");
  };
  if (seed) {
    descriptor = dyn_cast<GlobalVariable>(address(seed->getPointerOperand(), slot, dl));
    if (!valid(descriptor) || !seed->isSimple() || seed->getPointerAddressSpace())
      return false;
    first = field(*descriptor, slot, seed->getType());
  }
  auto *table = dyn_cast_or_null<GlobalVariable>(first);
  if (!valid(table) || table == descriptor || !privateTable(*table, *row, seed, descriptor, slot))
    return false;
  uint64_t size = dl.getTypeAllocSize(table->getValueType());
  for (uint64_t pos = 0; stride <= size - pos; pos += stride) {
    bool skip = false, stop = false;
    for (auto *block : loop->blocks()) {
      auto *br = dyn_cast<CondBrInst>(block->getTerminator());
      auto *cmp = br ? dyn_cast<ICmpInst>(br->getCondition()) : nullptr;
      if (!cmp)
        continue;
      auto *tag = dyn_cast<LoadInst>(cmp->getOperand(0));
      auto *rhs = dyn_cast<ConstantInt>(cmp->getOperand(1));
      uint64_t at;
      if (!tag || !tag->isSimple() || tag->getPointerAddressSpace() || !rhs ||
          rhs->getBitWidth() % 8 || address(tag->getPointerOperand(), at, dl) != row ||
          at >= stride)
        continue;
      auto *lhs = dyn_cast_or_null<ConstantInt>(field(*table, pos + at, tag->getType()));
      if (!lhs)
        continue;
      bool taken = ICmpInst::compare(lhs->getValue(), rhs->getValue(), cmp->getPredicate());
      BasicBlockEdge excluded(block, br->getSuccessor(taken ? 1 : 0));
      skip |= dt.dominates(excluded, call.getParent());
      stop |= dt.dominates(excluded, latch);
    }
    if (!skip && !simpleLiteral(call, f, field(*table, pos + offset, format.getType())))
      return false;
    if (stop)
      return true;
  }
  return false;
}

static bool simpleFormat(CallBase &call, Function &f) {
  if (!f.isVarArg() || !f.arg_size() || call.arg_size() < f.arg_size())
    return false;
  Value *format = call.getArgOperand(f.arg_size() - 1);
  if (auto *load = dyn_cast<LoadInst>(format))
    return tableFormat(call, f, *load);
  return simpleLiteral(call, f, format);
}

static Exclusion excludes(Function &entry, bool pragmaBounds, GlobalVariable *&candidate,
                          std::vector<const Instruction *> &unknownTargets,
                          std::vector<ScalarFact> *facts) {
  unknownTargets.clear();
  SmallPtrSet<const Instruction *, 4> warned;
  GlobalVariable *tracked = candidate;
  SmallSetVector<GlobalVariable *, 4> immutable;
  // Auditing the uses of a global is independent of the load and path.
  // Cache negative answers too: a widely tested mutable global would
  // otherwise make the scan quadratic. The first eligible write still
  // selects the same candidate for the tracked pass.
  DenseMap<GlobalVariable *, ConstantInt *> invariants;
  DenseMap<Instruction *, ConstantInt *> inputs;
  DenseMap<Function *, ConstantInt *> returns;
  DenseMap<Function *, SmallPtrSet<Instruction *, 4>> continuations;
  SmallVector<Instruction *, 32> pending;
  auto enqueue = [&](Instruction *point, ConstantInt *value) {
    if (merge(inputs, point, value))
      pending.push_back(point);
  };
  enqueue(&entry.getEntryBlock().front(),
          tracked ? dyn_cast<ConstantInt>(tracked->getInitializer()) : nullptr);
  bool pruned = false;
  while (!pending.empty()) {
    Instruction *start = pending.pop_back_val();
    BasicBlock *block = start->getParent();
    ConstantInt *value = inputs.lookup(start);
    if (pragmaBounds) {
      if (auto *id = block->getTerminator()->getMetadata(LLVMContext::MD_loop))
        if (findOptionMDForLoopID(id, "llvm.loop.unroll.count"))
          return Exclusion::None;
    }
    // Snapshot the value at the load, never at a later comparison. Loads
    // outside this straight-line segment remain unknown for mutable state.
    DenseMap<Value *, ConstantInt *> loads;
    bool suspended = false;
    for (Instruction &i : make_range(start->getIterator(), block->end())) {
      if (tracked) {
        if (auto *store = dyn_cast<StoreInst>(&i); store && store->getPointerOperand() == tracked)
          value = dyn_cast<ConstantInt>(store->getValueOperand());
        if (auto *load = dyn_cast<LoadInst>(&i); load && load->getPointerOperand() == tracked)
          loads[load] = value;
        if (isa<ReturnInst>(i) && merge(returns, i.getFunction(), value))
          for (Instruction *next : continuations[i.getFunction()])
            enqueue(next, returns.lookup(i.getFunction()));
      }
      auto *call = dyn_cast<CallBase>(&i);
      if (!call)
        continue;
      if (!isa<CallInst>(call) || call->hasOperandBundles())
        return Exclusion::None;
      if (ir::registerOnlyAsm(*call))
        continue;
      Function *f = ir::calledFunction(*call);
      if (!f)
        return Exclusion::None;
      StringRef name = ir::libraryName(*f);
      if (name == "reach_error" || name == "__vereda_error_label" || name == "pthread_create")
        return Exclusion::None;
      if (!f->isDeclaration()) {
        if (f->getMetadata("vereda.closed.formatter") && simpleFormat(*call, *f))
          continue;
        enqueue(&f->getEntryBlock().front(), value);
        if (!tracked)
          continue;
        // Join all returns into every reachable caller. The walker can
        // bypass linked library bodies, so include the input there too.
        // A missing return alone cannot resume a normal call.
        Instruction *next = call->getNextNode();
        continuations[f].insert(next);
        if (returns.contains(f))
          enqueue(next, returns.lookup(f));
        if (f->getMetadata("vereda.linked.model") || name.starts_with("__vereda_"))
          enqueue(next, value);
        suspended = true;
        break;
      }
      if (name.starts_with("__vereda_unknown_target")) {
        if (warned.insert(call).second)
          unknownTargets.push_back(call);
        continue;
      }
      // va_start and va_copy write the va_list they are given, and nothing
      // else; va_end and a prefetch write nothing. A list is not a global
      // whose uses are all direct loads and stores, so every tracked value
      // survives them. Values read from the list stay unknown.
      if (is_contained({Intrinsic::vastart, Intrinsic::vacopy, Intrinsic::vaend,
                        Intrinsic::prefetch}, f->getIntrinsicID()))
        continue;
      // The walker stops the path at a trap. Following its continuation
      // as well only adds possible targets.
      if (!writesNothing(name, call->arg_size()) && !isa<MemIntrinsic>(call) &&
          f->getIntrinsicID() != Intrinsic::trap &&
          !(f->isIntrinsic() && call->onlyReadsMemory()) &&
          !isa<LifetimeIntrinsic>(call))
        return Exclusion::None;
    }
    if (suspended)
      continue;
    auto known = [&](Value *operand) -> ConstantInt * {
      if (auto *c = dyn_cast<ConstantInt>(operand))
        return c;
      if (auto *c = loads.lookup(operand))
        return c;
      auto *load = dyn_cast<LoadInst>(operand);
      auto *g = load ? dyn_cast<GlobalVariable>(load->getPointerOperand()) : nullptr;
      if (!g)
        return nullptr;
      auto [it, fresh] = invariants.try_emplace(g, nullptr);
      if (fresh) {
        it->second = invariantValue(g, candidate);
        if (facts && it->second)
          immutable.insert(g);
      }
      return it->second;
    };
    if (auto *branch = dyn_cast<CondBrInst>(block->getTerminator())) {
      if (auto *cmp = dyn_cast<ICmpInst>(branch->getCondition())) {
        auto *a = known(cmp->getOperand(0));
        auto *b = known(cmp->getOperand(1));
        if (a && b) {
          bool taken = ICmpInst::compare(a->getValue(), b->getValue(), cmp->getPredicate());
          enqueue(&branch->getSuccessor(taken ? 0 : 1)->front(), value);
          pruned = true;
          continue;
        }
      }
    }
    for (BasicBlock *succ : successors(block))
      enqueue(&succ->front(), value);
  }
  // A back edge or another caller can take away a constant. Publish only
  // the final input at the header, never a load or a call continuation.
  if (facts && pruned && (tracked || !immutable.empty())) {
    for (Function &f : *entry.getParent()) {
      if (f.isDeclaration() || !inputs.contains(&f.getEntryBlock().front()))
        continue;
      DominatorTree dt(f);
      LoopInfo loops(dt);
      for (Loop *loop : loops.getLoopsInPreorder()) {
        auto *header = loop->getHeader();
        auto input = inputs.find(&header->front());
        if (input == inputs.end())
          continue;
        if (tracked && input->second)
          facts->push_back({header, tracked, input->second});
        for (auto *global : immutable)
          facts->push_back({header, global, cast<ConstantInt>(global->getInitializer())});
      }
    }
  }
  return pruned ? Exclusion::Invariant : Exclusion::NoTarget;
}

Exclusion excludesErrorCalls(Function &entry, bool pragmaBounds,
                             std::vector<const Instruction *> &unknownTargets,
                             std::vector<ScalarFact> *facts) {
  // Try the read-only proof first. Limit the retry to one compared
  // scalar to bound the additional work.
  GlobalVariable *candidate = nullptr;
  auto result = excludes(entry, pragmaBounds, candidate, unknownTargets, facts);
  if (result == Exclusion::None && candidate)
    return excludes(entry, pragmaBounds, candidate, unknownTargets, facts);
  return result;
}

// Whether f returns after a single path; adds the blocks met until then.
static bool onlyPath(const Function &f, DenseSet<const BasicBlock *> &blocks,
                     DenseMap<const Function *, bool> &done) {
  auto [it, fresh] = done.try_emplace(&f, false); // recursion need not return
  if (!fresh)
    return it->second;
  SmallPtrSet<const BasicBlock *, 8> seen;
  bool returns = false;
  for (const BasicBlock *block = &f.getEntryBlock(); block && seen.insert(block).second;
       block = block->getUniqueSuccessor()) {
    blocks.insert(block);
    for (const Instruction &i : *block) {
      auto *call = dyn_cast<CallBase>(&i);
      if (!call || ir::registerOnlyAsm(*call))
        continue;
      const Function *callee = ir::calledFunction(*call);
      if (!callee)
        return false;
      if (callee->isDeclaration()
              ? !callee->getName().starts_with("__VERIFIER_nondet_") &&
                    !callee->hasFnAttribute(Attribute::WillReturn)
              : !onlyPath(*callee, blocks, done))
        return false;
    }
    returns = isa<ReturnInst>(block->getTerminator());
  }
  return done[&f] = returns;
}

DenseSet<const BasicBlock *> certainBlocks(const Function &entry) {
  DenseSet<const BasicBlock *> blocks;
  DenseMap<const Function *, bool> done;
  onlyPath(entry, blocks, done);
  return blocks;
}

} // namespace vereda::analysis
