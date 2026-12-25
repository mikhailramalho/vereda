// Stage ir: splits a loop by the way one branch of its body went in the last
// iteration, one copy of the body per way, leaving out proved-missing pairs.
#pragma once
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>
#include <set>
#include <utility>
#include <vector>

namespace vereda::ir {

// Ways an iteration can go at a branch: 1, 2, ... for its successors inside
// the loop, in order, and 0 when the iteration passes the branch by. Phis of
// the loop's header hold the ways of the last two iterations. An iteration
// counts when it comes back to the header.
struct BranchHistory {
  llvm::Instruction *branch;
  llvm::PHINode *last, *previous;
  unsigned ways;
};

// The history of each branch of a loop that has several ways back to the
// header, kept in the program while this object lives. It changes no path.
// Branches of inner loops, and those a split already used, are left out.
class BranchHistories {
public:
  explicit BranchHistories(const llvm::Loop &loop);
  BranchHistories(const BranchHistories &) = delete;
  ~BranchHistories();
  std::vector<BranchHistory> branches;

private:
  std::vector<llvm::Instruction *> added;
};

// Splits the loop of branch: a copy of the body for each way of the last
// iteration, and one for the first iteration. No iteration of the result
// completes a pair (last way, this way) in missing, so the caller must have
// proved that none can. Returns the number of copies of the header, 1 with
// nothing changed for a loop that cannot be copied.
llvm::Expected<unsigned> splitLoop(llvm::Instruction &branch,
                                   const std::set<std::pair<unsigned, unsigned>> &missing);

// Folds what the split decided and shapes the loops for the walker again.
llvm::Error settleSplit(llvm::Module &module);

} // namespace vereda::ir
