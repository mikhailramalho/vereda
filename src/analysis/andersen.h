// Stage analysis: inclusion-based pointer targets in the prepared IR.
#pragma once

#include <cstdint>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/SmallVector.h>
#include <memory>
#include <utility>

namespace llvm {
class CallBase;
class Function;
class LoadInst;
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
  llvm::ArrayRef<Target> hints(const llvm::Value *pointer) const;

  // A separate proof for a load's ADDRESS, never its contents. A nonempty
  // answer covers every possible slot, independently of memory and incoming
  // SSA bindings. The caller still has to prove each loaded value stable.
  // For a callee, pass every direct call in the transition after
  // excluding recursion. An unplaceable actual cancels the whole set.
  static llvm::SmallVector<Target, 4>
  globalSlots(const llvm::LoadInst &load, llvm::ArrayRef<const llvm::CallBase *> calls = {});

private:
  struct Graph;
  std::unique_ptr<Graph> graph;
};

} // namespace vereda::analysis
