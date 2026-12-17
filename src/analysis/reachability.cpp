#include "analysis/reachability.h"
#include "analysis/writes.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SCCIterator.h>
#include <llvm/Analysis/CallGraph.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/IntrinsicInst.h>

using namespace llvm;

namespace vereda::analysis {

// A defined object's address is private to the memory model until exposed.
// Only direct, whole-object accesses are allowed. Exclude model state,
// whose implicit uses need not be LLVM operands.
static ConstantInt *invariantValue(Value *v, GlobalVariable *&candidate) {
  if (auto *c = dyn_cast<ConstantInt>(v))
    return c;
  auto *load = dyn_cast<LoadInst>(v);
  auto *g = load ? dyn_cast<GlobalVariable>(load->getPointerOperand()) : nullptr;
  if (!g || !g->hasDefinitiveInitializer() || g->getAddressSpace() || g->isThreadLocal() ||
      g->getName().starts_with("__vereda_") || !g->getValueType()->isIntegerTy() ||
      g->getValueType()->getIntegerBitWidth() % 8)
    return nullptr;
  bool written = false;
  for (User *user : g->users()) {
    if (auto *store = dyn_cast<StoreInst>(user)) {
      if (!store->isSimple() || store->getPointerOperand() != g ||
          store->getValueOperand()->getType() != g->getValueType())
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

static ErrorExclusion excludes(Function &entry, bool pragmaBounds, GlobalVariable *&candidate) {
  GlobalVariable *tracked = candidate;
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
          return ErrorExclusion::None;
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
        return ErrorExclusion::None;
      if (ir::registerOnlyAsm(*call))
        continue;
      Function *f = ir::calledFunction(*call);
      if (!f)
        return ErrorExclusion::None;
      StringRef name = ir::libraryName(*f);
      if (name == "reach_error" || name == "__vereda_error_label" || name == "pthread_create")
        return ErrorExclusion::None;
      if (!f->isDeclaration()) {
        enqueue(&f->getEntryBlock().front(), value);
        if (!tracked)
          continue;
        // Join all returns into every reachable caller. The walker can
        // bypass library bodies without debug info, so include the input
        // there too. A missing return alone cannot resume a normal call.
        Instruction *next = call->getNextNode();
        continuations[f].insert(next);
        if (returns.contains(f))
          enqueue(next, returns.lookup(f));
        if (!f->getSubprogram() || name.starts_with("__vereda_"))
          enqueue(next, value);
        suspended = true;
        break;
      }
      if (!writesNothing(name, call->arg_size()) && !isa<MemIntrinsic>(call) &&
          !name.starts_with("__vereda_unknown_target") &&
          !(f->isIntrinsic() && call->onlyReadsMemory()) &&
          !isa<LifetimeIntrinsic>(call))
        return ErrorExclusion::None;
    }
    if (suspended)
      continue;
    auto known = [&](Value *operand) {
      if (auto *c = loads.lookup(operand))
        return c;
      return invariantValue(operand, candidate);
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
  if (pruned)
    return ErrorExclusion::Invariant;
  // The worklist has excluded every target without pruning a branch.
  // Use this certificate to cover recursion of unbounded depth. Keep
  // acyclic calls on the ordinary induction and witness paths.
  CallGraph graph(*entry.getParent());
  for (auto it = scc_begin(graph[&entry]); !it.isAtEnd(); ++it)
    if (it.hasCycle())
      return ErrorExclusion::Recursive;
  return ErrorExclusion::None;
}

ErrorExclusion excludesErrorCalls(Function &entry, bool pragmaBounds) {
  // Try the read-only proof first. Limit the retry to one compared
  // scalar to bound the additional work.
  GlobalVariable *candidate = nullptr;
  auto result = excludes(entry, pragmaBounds, candidate);
  if (result == ErrorExclusion::None && candidate)
    return excludes(entry, pragmaBounds, candidate);
  return result;
}

} // namespace vereda::analysis
