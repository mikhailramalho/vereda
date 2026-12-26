// Stage analysis: excludes calls to the unreach-call targets by forward
// reachability with a range for each private scalar global at each point.
#pragma once

#include <llvm/ADT/DenseSet.h>
#include <vector>

namespace llvm {
class BasicBlock;
class ConstantInt;
class GlobalVariable;
class Function;
class Instruction;
}

namespace vereda::analysis {

class ModuleAnalyses;
struct ScalarFact {
  const llvm::BasicBlock *header;
  const llvm::GlobalVariable *global;
  const llvm::ConstantInt *value;
};

enum class Exclusion { None, NoTarget, Invariant };
Exclusion excludesErrorCalls(llvm::Function &entry, bool pragmaBounds,
                             std::vector<const llvm::Instruction *> &unknownTargets,
                             std::vector<ScalarFact> *facts, ModuleAnalyses *shared = nullptr);

// Blocks that every execution reaches unless an earlier loop runs forever or
// undefined behaviour ends it: those on the only path from entry, through calls
// that must return. Other reached blocks may be missing.
llvm::DenseSet<const llvm::BasicBlock *> certainBlocks(const llvm::Function &entry);

} // namespace vereda::analysis
