// Stage analysis: excludes calls to the unreach-call targets by forward
// reachability with invariant loads and constant propagation for one scalar.
#pragma once

#include <vector>

namespace llvm {
class Function;
class Instruction;
}

namespace vereda::analysis {

enum class Exclusion { None, NoTarget, Invariant };
Exclusion excludesErrorCalls(llvm::Function &entry, bool pragmaBounds,
                             std::vector<const llvm::Instruction *> &unknownTargets);

} // namespace vereda::analysis
