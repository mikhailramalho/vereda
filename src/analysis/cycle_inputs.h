// Stage analysis: propose concrete input cycles for the checked lasso walk.
#pragma once
#include <llvm/IR/Function.h>
#include <vector>

namespace vereda::analysis {
// A hint only. The reachable walk must check the entire sequence again.
std::vector<uint64_t> cycleInputs(llvm::Function &entry, unsigned bound);
} // namespace vereda::analysis
