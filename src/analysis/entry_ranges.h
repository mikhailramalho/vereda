// Stage analysis: sign and range facts at a loop header.
#pragma once
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/IR/ConstantRange.h>
#include <memory>
#include <optional>
#include <vector>

namespace llvm {
class DominatorTree;
class Instruction;
class Loop;
class LoopInfo;
class Type;
class Value;
}

namespace vereda::analysis {
class EntrySigns;

// Keep the function-wide fixed point only while the immutable CFG and its
// dominator tree are alive. The callback is used only during construction.
std::shared_ptr<const EntrySigns>
entrySigns(llvm::DominatorTree &dt, llvm::LoopInfo &li,
           llvm::function_ref<bool(llvm::Instruction &)> total);

struct EntryFacts {
  struct Signs {
    bool negative, zero, positive;
  };
  struct Cell {
    llvm::Value *root;
    int64_t offset;
    llvm::Type *type;
    Signs signs;
  };
  llvm::SmallVector<Cell> cells;
  llvm::SmallVector<std::pair<unsigned, Signs>> phis;
  llvm::SmallVector<std::pair<llvm::Value *, Signs>> inputs;
  // A missing disjunction means no proof. An empty one proves that the
  // header cannot be reached. Each alternative holds simultaneously.
  using Clause = llvm::SmallVector<std::pair<llvm::Value *, llvm::ConstantRange>, 2>;
  std::optional<std::vector<Clause>> ranges;
};

EntryFacts entryFacts(const EntrySigns &signs, llvm::Loop &loop, bool prefix,
                      llvm::function_ref<bool(llvm::Instruction &)> total);
} // namespace vereda::analysis
