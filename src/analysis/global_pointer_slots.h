// Stage analysis: enumerate the global pointer slots a load may read.
#pragma once
#include <cstdint>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <utility>

namespace llvm {
class BasicBlock;
class Function;
class PHINode;
class CallBase;
class GEPOperator;
class DataLayout;
class LoadInst;
class Value;
} // namespace llvm

namespace vereda::analysis {

// Enumerate possible GEP byte offsets in pointer-width arithmetic.
// An empty result means the range could not be enumerated.
llvm::SmallVector<uint64_t, 4> pointerOffsets(const llvm::GEPOperator &gep,
                                              const llvm::DataLayout &dl,
                                              const llvm::CallBase *site = nullptr);

// Share only CFG facts across loads in one scan of unchanged IR.
class SlotMerges {
  llvm::SmallPtrSet<const llvm::Function *, 2> checked;
  llvm::SmallPtrSet<const llvm::BasicBlock *, 8> blocks;

public:
  bool contains(const llvm::PHINode &phi);
};

// Each pair names a global and a byte offset. An empty result means
// coverage is unknown. The caller must still prove the contents stable.
// Bound intermediate (value, offset) pairs per traversal and distinct
// terminal slots across calls separately. Exceeding either budget returns
// an empty result, never a partial set.
// For a callee, pass every direct call in the transition after excluding
// recursion. An unplaceable actual cancels the whole set.
llvm::SmallVector<std::pair<const llvm::Value *, uint64_t>, 4>
globalPointerSlots(SlotMerges &merges, const llvm::LoadInst &load,
                   llvm::ArrayRef<const llvm::CallBase *> calls = {});

} // namespace vereda::analysis
