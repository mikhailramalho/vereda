// Stage analysis: enumerate the global pointer slots a load may read.
#pragma once
#include <cstdint>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/ConstantRange.h>
#include <map>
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

struct IndexNode;

// Collect every value an integer expression can take: evaluate it over the
// values of its operands, and over their ranges when those are too many to
// list. Leaves are unrestricted, and no control flow, nowrap flag or poison
// is relied on. The phis of a cycle are unrestricted for the rest of it.
// Each value is evaluated once, so share an object between queries on
// unchanged IR. With a call site, the callee's parameters are its actuals.
class IndexValues {
  struct Possible {
    llvm::ConstantRange range;
    llvm::SmallSetVector<llvm::APInt, 4> values; // empty: too many to list
  };
  const llvm::CallBase *site;
  llvm::DenseMap<const llvm::Value *, Possible> seen;

  // The values that apply() reads.
  llvm::SmallVector<const llvm::Value *, 2> inputs(const llvm::Value *v) const;
  Possible apply(const llvm::Value *v) const;
  // Fill the values from the range when they are few enough.
  Possible enumerate(Possible out) const;
  Possible evaluate(const llvm::Value *v) const { return enumerate(apply(v)); }
  void close(llvm::ArrayRef<IndexNode *> cycle);

public:
  const unsigned limit;
  explicit IndexValues(unsigned limit, const llvm::CallBase *site = nullptr)
      : site(site), limit(limit) {}

  // An empty result means the values could not be listed. The next call
  // may invalidate it.
  llvm::ArrayRef<llvm::APInt> list(const llvm::Value *index);
};

// Enumerate possible GEP byte offsets in pointer-width arithmetic.
// An empty result means the range could not be enumerated.
llvm::SmallVector<uint64_t, 4> pointerOffsets(const llvm::GEPOperator &gep,
                                              const llvm::DataLayout &dl,
                                              IndexValues &indices);

// Share CFG facts and index values across loads in one scan of unchanged IR.
class SlotMerges {
  llvm::SmallPtrSet<const llvm::Function *, 2> checked;
  llvm::SmallPtrSet<const llvm::BasicBlock *, 8> blocks;
  std::map<const llvm::CallBase *, IndexValues> values;

public:
  bool contains(const llvm::PHINode &phi);
  IndexValues &indices(const llvm::CallBase *site);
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
