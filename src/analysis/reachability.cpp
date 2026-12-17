#include "analysis/reachability.h"
#include "analysis/writes.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/IntrinsicInst.h>

using namespace llvm;

namespace vereda::analysis {

// A batch of floating inputs often has a common domain checked after
// storing the values. Try a comparison boundary even when the comparisons
// use reloads. The walk still executes every guard on those inputs.
const ConstantFP *inputEndpoint(Function &entry) {
  DenseMap<Type *, unsigned> inputs;
  for (auto &block : entry)
    for (auto &inst : block) {
      if (auto *call = dyn_cast<CallBase>(&inst)) {
        auto *fn = ir::calledFunction(*call);
        if (fn && fn->isDeclaration() && fn->getName().starts_with("__VERIFIER_nondet_") &&
            call->getType()->isFloatingPointTy())
          ++inputs[call->getType()];
      }
      if (auto *cmp = dyn_cast<FCmpInst>(&inst))
        for (auto &operand : cmp->operands())
          if (auto *c = dyn_cast<ConstantFP>(operand))
            if (c->getValueAPF().isFinite() && inputs.lookup(c->getType()) > 1)
              return c;
    }
  return nullptr;
}

// A defined object's address is private to the memory model until exposed.
// A global used exclusively by direct, ordinary loads cannot be reached
// through an argument, a stored pointer or a decoded integer address.
// Exclude model state, whose implicit uses need not be LLVM operands.
static ConstantInt *invariantValue(Value *v) {
  if (auto *c = dyn_cast<ConstantInt>(v))
    return c;
  auto *load = dyn_cast<LoadInst>(v);
  auto *g = load ? dyn_cast<GlobalVariable>(load->getPointerOperand()) : nullptr;
  if (!g || !g->hasDefinitiveInitializer() || g->getAddressSpace() || g->isThreadLocal() ||
      g->getName().starts_with("__vereda_") || !g->getValueType()->isIntegerTy() ||
      g->getValueType()->getIntegerBitWidth() % 8)
    return nullptr;
  for (User *user : g->users()) {
    auto *read = dyn_cast<LoadInst>(user);
    if (!read || !read->isSimple() || read->getType() != g->getValueType())
      return nullptr;
  }
  return dyn_cast<ConstantInt>(g->getInitializer());
}

// Follow every call and every continuation, including returns that may
// never happen. No information from one iteration is needed on the next.
// Unknown conditions add both edges. A reachable target or a call outside
// the audited closure leaves the ordinary walk in charge.
bool excludesErrorCalls(Function &entry, bool pragmaBounds) {
  SmallVector<BasicBlock *, 32> pending{&entry.getEntryBlock()};
  SmallPtrSet<BasicBlock *, 32> seen;
  bool pruned = false;
  while (!pending.empty()) {
    BasicBlock *block = pending.pop_back_val();
    if (!seen.insert(block).second)
      continue;
    if (pragmaBounds) {
      if (auto *id = block->getTerminator()->getMetadata(LLVMContext::MD_loop))
        if (findOptionMDForLoopID(id, "llvm.loop.unroll.count"))
          return false;
    }
    for (Instruction &i : *block) {
      auto *call = dyn_cast<CallBase>(&i);
      if (!call)
        continue;
      Function *f = ir::calledFunction(*call);
      if (!f || !isa<CallInst>(call) || call->hasOperandBundles())
        return false;
      StringRef name = f->getName();
      if (name == "reach_error" || name == "__vereda_error_label" || name == "pthread_create")
        return false;
      if (!f->isDeclaration())
        pending.push_back(&f->getEntryBlock());
      else if (!writesNothing(name, call->arg_size()) && !isa<MemIntrinsic>(call) &&
               !name.starts_with("__vereda_unknown_target") &&
               !(f->isIntrinsic() && call->onlyReadsMemory()) &&
               !isa<LifetimeIntrinsic>(call))
        return false;
    }
    if (auto *branch = dyn_cast<CondBrInst>(block->getTerminator())) {
      if (auto *cmp = dyn_cast<ICmpInst>(branch->getCondition())) {
        auto *a = invariantValue(cmp->getOperand(0));
        auto *b = invariantValue(cmp->getOperand(1));
        if (a && b) {
          bool taken = ICmpInst::compare(a->getValue(), b->getValue(), cmp->getPredicate());
          pending.push_back(branch->getSuccessor(taken ? 0 : 1));
          pruned = true;
          continue;
        }
      }
    }
    for (BasicBlock *succ : successors(block))
      pending.push_back(succ);
  }
  return pruned;
}

} // namespace vereda::analysis
