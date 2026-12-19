// Stage analysis: inclusion-based pointer targets in the prepared IR.
#pragma once

#include <cstdint>
#include <llvm/ADT/ArrayRef.h>
#include <memory>
#include <utility>

namespace llvm {
class Function;
class Value;
} // namespace llvm

namespace vereda::analysis {

class Andersen {
public:
  // Storage site and byte offset. A null site denotes the null pointer.
  using Target = std::pair<const llvm::Value *, uint64_t>;

  // Flow- and context-insensitive suggestions for checked invariants.
  // The module must outlive this analysis and remain unchanged. Empty
  // means no proposal. Never use hints to exclude a possible alias.
  explicit Andersen(const llvm::Function &entry);
  ~Andersen();
  llvm::ArrayRef<Target> hints(const llvm::Value *pointer);

private:
  const llvm::Function &entry;
  struct Graph;
  std::unique_ptr<Graph> graph;
};

// Sound whole-program field-insensitive inclusion-based may-points-to analysis.
// Every non-null target a pointer can hold at runtime is either in objects
// (when complete is true) or unknown (when complete is false, meaning the
// pointer may also alias any escaped object or external memory).
class PointsTo {
public:
  struct Result {
    llvm::ArrayRef<const llvm::Value *> objects;
    bool complete = false;
  };

  explicit PointsTo(const llvm::Function &entry);
  ~PointsTo();

  bool valid() const;
  Result targets(const llvm::Value *pointer) const;
  Result stored(const llvm::Value *object) const;
  bool escaped(const llvm::Value *object) const;

private:
  struct Graph;
  std::unique_ptr<Graph> graph;
};

} // namespace vereda::analysis
