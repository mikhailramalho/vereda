#include "analysis/candidates.h"
#include "analysis/differences.h"
#include "analysis/intervals.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>

using namespace llvm;

namespace vereda::analysis {

std::vector<Candidate> reachableCandidates(Function &entry) {
  std::vector<Candidate> out;
  SmallPtrSet<Function *, 16> seen;
  SmallVector<Function *, 16> work{&entry};
  while (!work.empty()) {
    Function *f = work.pop_back_val();
    if (f->isDeclaration() || !seen.insert(f).second)
      continue;
    for (auto &c : intervalCandidates(*f))
      out.push_back(std::move(c));
    for (auto &c : differenceCandidates(*f))
      out.push_back(std::move(c));
    for (auto &c : recurrenceCandidates(*f))
      out.push_back(std::move(c));
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i))
        if (Function *callee = call->getCalledFunction())
          work.push_back(callee);
  }
  return out;
}

} // namespace vereda::analysis
