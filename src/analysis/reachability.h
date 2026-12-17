// Stage analysis: excludes calls to the unreach-call targets by forward
// reachability with invariant scalar loads.
#pragma once

namespace llvm { class ConstantFP; class Function; }

namespace vereda::analysis {

// A trial value only. Loads, branch polarity and aliases may make it infeasible.
const llvm::ConstantFP *inputEndpoint(llvm::Function &entry);

bool excludesErrorCalls(llvm::Function &entry, bool pragmaBounds);

} // namespace vereda::analysis
