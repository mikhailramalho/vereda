#include "analysis/candidates.h"
#include "analysis/differences.h"
#include "analysis/intervals.h"
#include "analysis/path_equalities.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>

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
    for (auto &c : pathEqualityCandidates(*f))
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
