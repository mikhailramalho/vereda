// Stage analysis: translate a checked header candidate to a C source predicate.
#pragma once
#include "analysis/candidates.h"
#include "analysis/loop_cache.h"
#include "ir/debug.h"
#include <optional>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/ValueHandle.h>
#include <llvm/Support/JSON.h>

namespace llvm { class Loop; class DominatorTree; }

namespace vereda::analysis {
// Independent modular proofs made before optimisation. WeakVH retains only
// block identity, becomes null on deletion, and never follows replacement.
// No erased scalar Value is retained or supplied to the inductive step.
struct CheckedSourceCongruence {
  llvm::WeakVH header;
  ir::SourceLoc location;
  std::string expression;
};
std::vector<CheckedSourceCongruence> checkedSourceCongruences(llvm::Module &module);

// Parse once per export pass, retaining ownership for every candidate lookup.
class WitnessDeclarations {
  std::optional<llvm::json::Value> value;
  using Loader = const WitnessDeclarations &(*)();
  Loader load = nullptr;
public:
  WitnessDeclarations() = default;
  explicit WitnessDeclarations(llvm::StringRef text);
  explicit WitnessDeclarations(Loader loader) : load(loader) {}
  const llvm::json::Array *records() const {
    if (load)
      return load().records();
    return value ? value->getAsArray() : nullptr;
  }
};

// One immutable export pass with a single set of declaration evidence.
// The header fixes dominance, scope and the annotation location.
struct SourceInvariantCache {
  struct Variable {
    std::string name;
    bool isUnsigned;
    const llvm::DIVariable *declaration;
  };
  LoopCache loops;
  using Key = std::tuple<const llvm::BasicBlock *, const llvm::Value *, unsigned, unsigned>;
  llvm::DenseMap<Key, std::optional<Variable>> bindings;
};

// Integer predicates and exact pointer sets over named static objects.
// No expression when debug information cannot name the header state exactly.
// Optional Clang JSON evidence records CU paths, source names, linkage and types.
std::optional<std::pair<ir::SourceLoc, std::string>> sourceInvariant(
    const Candidate &candidate, const WitnessDeclarations &declarations = {},
    const ir::WitnessBits *bits = nullptr, SourceInvariantCache *cache = nullptr);

HeaderRanges witnessInputs(llvm::Loop &loop, const llvm::DominatorTree &dt);

// One replay pass over immutable functions. Keep only modular recurrences,
// in the same order as the per-function producer.
class WitnessProposals {
  LoopCache cache;
  llvm::SmallPtrSet<llvm::Function *, 4> visited;
  llvm::DenseMap<const llvm::BasicBlock *, std::vector<Candidate>> recurrences;

public:
  std::vector<Candidate> collect(const llvm::BasicBlock &header, const HeaderRanges &ranges,
                                 bool modularOnly);
};

// Consequences at a later loop of checked, reachable header predicates.
// Only for source export, never additional hypotheses for the step.
std::vector<Candidate> carriedInvariants(llvm::ArrayRef<const Candidate *> checked);
}
