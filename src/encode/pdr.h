// Stage encode: asynchronous property-directed proposals over integer registers.
// Only the ordinary induction checks can turn a proposal into a proof.
#pragma once
#include "analysis/candidates.h"
#include "encode/terms.h"

namespace vereda::encode {

class PDR {
public:
  struct Register {
    const llvm::PHINode *phi;
    llvm::APInt initial;
    Term before, after;
  };

  PDR();
  ~PDR();
  void start(Terms &terms, const llvm::BasicBlock *header,
             llvm::ArrayRef<Register> registers, Term backedge, Term failure);
  // Never wait for the worker. An empty result leaves the step unchanged.
  std::optional<analysis::Candidate> take();

private:
  struct Worker;
  std::unique_ptr<Worker> work;
};

} // namespace vereda::encode
