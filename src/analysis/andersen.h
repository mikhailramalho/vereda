// Stage analysis: inclusion-based pointer targets in the prepared IR.
#pragma once

#include <cstdint>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/SmallVector.h>
#include <memory>
#include <optional>
#include <utility>

namespace llvm {
class Function;
class Value;
} // namespace llvm

namespace vereda::analysis {

// Sound whole-program inclusion-based may-points-to analysis.
// Tracks exact (object, offset) facts where offsets are constant and aligned,
// falling back to a per-object summary cell on symbolic offsets, unaligned
// accesses, byte copies or escapes. Every non-null target a pointer can hold at
// runtime is either in objects (when complete is true) or unknown (when
// complete is false, meaning the pointer may also alias objects absent from
// the set or external memory).
class PointsTo {
public:
  // Storage site and byte offset. A null site denotes the null pointer.
  using Target = std::pair<const llvm::Value *, uint64_t>;

  struct Result {
    llvm::ArrayRef<const llvm::Value *> objects;
    bool complete = false;
  };

  // The value ir gives an uninitialised pointer counts as unknown, unless
  // the caller ignores what runs after an undefined access through one.
  // With outsideNames, escaped also counts what code outside the program may
  // read by itself: globals without ir's vereda.inside mark, and what the
  // program prints. The others ask only what the program's own calls let out.
  explicit PointsTo(const llvm::Function &entry, bool uninitialisedUnknown = true,
                    bool outsideNames = false);
  ~PointsTo();

  bool valid() const;
  Result targets(const llvm::Value *pointer) const;
  Result stored(const llvm::Value *object) const;
  // Complete exact byte targets; unknown offsets and truncated facts refuse.
  std::optional<Target> singleton(const llvm::Value *pointer) const;
  // Every exact byte target (a null site for null); nullopt as for singleton.
  std::optional<llvm::ArrayRef<Target>> exactTargets(const llvm::Value *pointer) const;
  // Complete set of zero-offset function targets (plus null), or nullopt if
  // incomplete, non-function, or shifted.
  std::optional<llvm::SmallVector<const llvm::Function *, 4>>
  functionTargets(const llvm::Value *pointer) const;
  bool escaped(const llvm::Value *object) const;
  llvm::ArrayRef<Target> hints(const llvm::Value *pointer) const;

private:
  struct Graph;
  std::unique_ptr<Graph> graph;
};

// Lazy hint adapter over PointsTo for invariant candidate discovery.
class Andersen {
public:
  using Target = PointsTo::Target;

  // Flow- and context-insensitive suggestions for checked invariants.
  // The module must outlive this analysis and remain unchanged. Empty
  // means no proposal. Never use hints to exclude a possible alias.
  explicit Andersen(const llvm::Function &entry);
  ~Andersen();
  llvm::ArrayRef<Target> hints(const llvm::Value *pointer);

private:
  const llvm::Function &entry;
  std::unique_ptr<PointsTo> pt;
};

} // namespace vereda::analysis
