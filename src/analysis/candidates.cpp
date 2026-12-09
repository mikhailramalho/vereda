#include "analysis/candidates.h"
#include "analysis/differences.h"
#include "analysis/intervals.h"
#include "analysis/recurrences.h"
#include "util/log.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/ValueSymbolTable.h>
#include <llvm/Analysis/LoopInfo.h>

using namespace llvm;

namespace vereda::analysis {

std::vector<Candidate> reachableCandidates(Function &entry) {
  std::vector<Candidate> out = intervalCandidates(entry);
  SmallPtrSet<Function *, 16> seen;
  SmallVector<Function *, 16> work{&entry};
  while (!work.empty()) {
    Function *f = work.pop_back_val();
    if (f->isDeclaration() || !seen.insert(f).second)
      continue;
    for (auto &c : differenceCandidates(*f))
      out.push_back(std::move(c));
    for (auto &c : recurrenceCandidates(*f))
      out.push_back(std::move(c));
    DominatorTree dt(*f);
    LoopInfo li(dt);
    for (BasicBlock &block : *f) {
      MDNode *claims = block.getTerminator()->getMetadata("vereda.loop.invariants");
      if (!claims)
        continue;
      Loop *loop = li.getLoopFor(&block);
      if (!loop || loop->getHeader() != &block) {
        util::info() << "Skipped witness invariant: marker is not at a loop header\n";
        continue;
      }
      for (const MDOperand &operand : claims->operands()) {
        const Value *value = nullptr;
        if (auto *name = dyn_cast_or_null<MDString>(operand.get()))
          value = f->getValueSymbolTable()->lookup(name->getString());
        else if (auto *constant = dyn_cast_or_null<ConstantAsMetadata>(operand.get()))
          value = constant->getValue();
        if (value && value->getType()->isIntegerTy(1))
          out.push_back({&block, {}, {}, value});
      }
    }
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i))
        if (Function *callee = call->getCalledFunction())
          work.push_back(callee);
  }
  return out;
}

} // namespace vereda::analysis
