// Stage analysis: how far from zero an address index can be at its use, from
// branches, loop trip counts and calls that return only if a condition holds.
// Nothing assumes that arithmetic does not wrap.
#pragma once
#include <llvm/IR/Dominators.h>
#include <map>
#include <memory>

namespace vereda::analysis {

class IndexRanges {
public:
  IndexRanges();
  ~IndexRanges();
  // The largest magnitude of index, read as a signed value, when use runs.
  uint64_t magnitude(llvm::Value *index, llvm::Instruction *use);

private:
  struct Facts;
  std::map<llvm::Function *, std::unique_ptr<Facts>> facts;
};

} // namespace vereda::analysis
