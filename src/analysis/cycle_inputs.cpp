#include "analysis/cycle_inputs.h"

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <map>
#include <set>

using namespace llvm;

namespace vereda::analysis {
namespace {
// Input-driven machines often validate an integer against a small alphabet
// and call a transition function. Trying those inputs concretely avoids
// building every possible path before the first cycle. This search ignores
// caller state, so its guesses must never establish a verdict on their own.
struct Search {
  using State = std::map<GlobalVariable *, ConstantInt *>;
  Function &step;
  SmallVector<ConstantInt *, 8> alphabet;
  unsigned depth;
  unsigned budget = 2'000'000;
  std::set<State> active, visited;
  std::vector<uint64_t> path;

  bool advance(State &state, ConstantInt *input) {
    DenseMap<Value *, Constant *> env;
    env[step.getArg(0)] = input;
    auto get = [&](Value *v) {
      return isa<Constant>(v) ? cast<Constant>(v) : env.lookup(v);
    };
    BasicBlock *bb = &step.getEntryBlock();
    BasicBlock *pred = nullptr;
    SmallPtrSet<BasicBlock *, 16> seen;
    while (seen.insert(bb).second) {
      // Decline loops inside the proposed transition. Each phi then
      // reads a predecessor value from a different block.
      for (PHINode &phi : bb->phis()) {
        if (!pred)
          return false;
        Constant *value = get(phi.getIncomingValueForBlock(pred));
        if (!value)
          return false;
        env[&phi] = value;
      }
      pred = bb;
      for (Instruction &i : *bb) {
        if (!budget)
          return false;
        --budget;
        if (isa<PHINode>(i))
          continue;
        if (isa<ReturnInst>(i))
          return true;
        if (auto *br = dyn_cast<UncondBrInst>(&i)) {
          bb = br->getSuccessor(0);
          break;
        }
        if (auto *br = dyn_cast<CondBrInst>(&i)) {
          auto *cond = dyn_cast_or_null<ConstantInt>(get(br->getCondition()));
          if (!cond)
            return false;
          bb = br->getSuccessor(cond->isZero());
          break;
        }
        if (auto *ld = dyn_cast<LoadInst>(&i)) {
          auto *g = dyn_cast<GlobalVariable>(ld->getPointerOperand());
          if (!g || !state.contains(g) ||
              state.at(g)->getType() != ld->getType())
            return false;
          env[ld] = state.at(g);
          continue;
        }
        if (auto *st = dyn_cast<StoreInst>(&i)) {
          auto *g = dyn_cast<GlobalVariable>(st->getPointerOperand());
          auto *value =
              dyn_cast_or_null<ConstantInt>(get(st->getValueOperand()));
          if (!g || !state.contains(g) || !value ||
              g->getValueType() != value->getType())
            return false;
          state[g] = value;
          continue;
        }
        auto *call = dyn_cast<IntrinsicInst>(&i);
        if (!(call || isa<BinaryOperator, ICmpInst, CastInst, ExtractValueInst,
                          SelectInst>(i)))
          return false;
        SmallVector<Constant *, 4> args;
        for (Value *v : i.operands()) {
          if (call && v == call->getCalledOperand())
            continue;
          Constant *value = get(v);
          if (!value)
            return false;
          args.push_back(value);
        }
        auto *result =
            call ? ConstantFoldCall(call, call->getCalledFunction(), args)
                 : ConstantFoldInstOperands(&i, args, step.getDataLayout());
        if (!result)
          return false;
        env[&i] = result;
      }
    }
    return false;
  }

  bool visit(const State &s) {
    if (active.contains(s))
      return true;
    if (!budget || visited.size() >= 2048 || path.size() >= depth ||
        !visited.insert(s).second)
      return false;
    active.insert(s);
    for (ConstantInt *input : alphabet) {
      State next = s;
      if (!advance(next, input))
        continue;
      path.push_back(input->getZExtValue());
      if (visit(next))
        return true;
      path.pop_back();
    }
    active.erase(s);
    return false;
  }
};
} // namespace

std::vector<uint64_t> cycleInputs(Function &entry, unsigned bound) {
  for (Instruction &i : instructions(entry)) {
    auto *c = dyn_cast<CallInst>(&i);
    Function *step = c ? c->getCalledFunction() : nullptr;
    if (!step || step->isDeclaration() || step->arg_size() != 1 ||
        c->arg_size() != 1)
      continue;
    auto *input = dyn_cast<CallInst>(c->getArgOperand(0));
    if (!input || !input->getCalledFunction() ||
        !input->getCalledFunction()->getName().starts_with(
            "__VERIFIER_nondet_") ||
        !input->getType()->isIntegerTy(32) ||
        step->getArg(0)->getType() != input->getType())
      continue;
    Search search{*step, {}, std::min(64u, bound)};
    for (User *u : input->users())
      if (auto *cmp = dyn_cast<ICmpInst>(u); cmp && cmp->isEquality())
        if (auto *v = dyn_cast<ConstantInt>(cmp->getOperand(1)))
          search.alphabet.push_back(v);
    if (search.alphabet.size() < 2 || search.alphabet.size() > 16)
      continue;
    Search::State initial;
    for (GlobalVariable &g : entry.getParent()->globals())
      if (g.hasInitializer())
        if (auto *value = dyn_cast<ConstantInt>(g.getInitializer())) {
          if (initial.size() == 64)
            return {};
          initial[&g] = value;
        }
    if (search.visit(initial))
      return search.path;
    break;
  }
  return {};
}
} // namespace vereda::analysis
