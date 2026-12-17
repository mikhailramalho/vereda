// Stage analysis: excludes calls to the unreach-call targets by forward
// reachability with invariant loads and constant propagation for one scalar.
#pragma once

#include <vector>

namespace llvm {
class BasicBlock;
class ConstantInt;
class GlobalVariable;
class Function;
class Instruction;
}

namespace vereda::analysis {

struct ScalarFact {
  const llvm::BasicBlock *header;
  const llvm::GlobalVariable *global;
  const llvm::ConstantInt *value;
};

enum class Exclusion { None, NoTarget, Invariant };
Exclusion excludesErrorCalls(llvm::Function &entry, bool pragmaBounds,
                             std::vector<const llvm::Instruction *> &unknownTargets,
                             std::vector<ScalarFact> *facts);

} // namespace vereda::analysis
