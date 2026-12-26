// Stage analysis: shared numerical abstract-domain operations on LLVM ConstantRange.
#pragma once

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/ConstantRange.h"
#include "llvm/IR/Instructions.h"
#include <algorithm>
#include <map>
#include <optional>
#include <utility>

namespace vereda::analysis::numerical {

// Explicit widening policy so sequential candidate analysis and threaded
// closure proofs retain their own convergence and precision behaviour.
enum class WidenPolicy {
  JoinOnly,
  UnsignedExtrema,
  SignedThresholds,
};

struct RefinedPair {
  llvm::ConstantRange lhs;
  llvm::ConstantRange rhs;
  bool feasible = true;
};

// Wrapped arithmetic and instruction transfer on fixed-width ConstantRanges.
llvm::ConstantRange zeroRange(unsigned width);
llvm::ConstantRange negateRange(const llvm::ConstantRange &a);
// Whether LLVM gives op a non-poison value for every pair in a x b.
bool isDefinedBinary(llvm::Instruction::BinaryOps op,
                     const llvm::ConstantRange &a,
                     const llvm::ConstantRange &b);
llvm::ConstantRange evalBinary(llvm::Instruction::BinaryOps op,
                               const llvm::ConstantRange &a,
                               const llvm::ConstantRange &b);
llvm::ConstantRange evalCast(llvm::Instruction::CastOps op,
                             const llvm::ConstantRange &a, unsigned destWidth);
llvm::ConstantRange evalICmp(llvm::ICmpInst::Predicate pred,
                             const llvm::ConstantRange &a,
                             const llvm::ConstantRange &b,
                             const llvm::ConstantRange *difference = nullptr);
llvm::ConstantRange evalSelect(const llvm::ConstantRange &cond,
                               const llvm::ConstantRange &t,
                               const llvm::ConstantRange &f);
// Scalar transfers shared by the fixpoint and acyclic edge analyses.
// Callers handle PHIs, memory and side effects in their own environments.
std::optional<llvm::ConstantRange>
evalInteger(const llvm::Instruction &i,
            llvm::function_ref<llvm::ConstantRange(const llvm::Value *)> get);
std::optional<llvm::Instruction::BinaryOps> atomicRMWBinaryOp(llvm::AtomicRMWInst::BinOp op);

// Two-sided comparison refinement using LLVM's allowed ICmp regions.
RefinedPair refineICmp(llvm::ICmpInst::Predicate pred,
                       const llvm::ConstantRange &lhs,
                       const llvm::ConstantRange &rhs);

// Joins, explicit widening policies, and narrowing.
llvm::ConstantRange joinRange(const llvm::ConstantRange &a,
                              const llvm::ConstantRange &b);
// The join of both, with each end that grew moved on to the next threshold, or
// the full range where the ends meet. thresholds are sorted as unsigned numbers
// and hold 0 and the largest one. A chain of these joins ends, as the ends can
// only stop at thresholds.
llvm::ConstantRange widenToThresholds(const llvm::ConstantRange &oldRange,
                                      const llvm::ConstantRange &nowRange,
                                      llvm::ArrayRef<llvm::APInt> thresholds);
llvm::ConstantRange widenUnsignedExtrema(const llvm::ConstantRange &oldRange,
                                         const llvm::ConstantRange &nowRange);
llvm::ConstantRange widenSignedThresholds(
    const llvm::ConstantRange &oldRange, const llvm::ConstantRange &nowRange,
    llvm::ArrayRef<llvm::ArrayRef<llvm::APInt>> thresholdSets);
llvm::ConstantRange joinOrWiden(
    const llvm::ConstantRange &oldRange, const llvm::ConstantRange &nowRange,
    WidenPolicy policy,
    llvm::ArrayRef<llvm::ArrayRef<llvm::APInt>> thresholdSets = {});
llvm::ConstantRange narrowRange(const llvm::ConstantRange &oldRange,
                                const llvm::ConstantRange &nowRange);

// Modular difference helpers (all arithmetic wraps modulo the common width).
std::optional<llvm::ConstantRange> differenceFromRanges(const llvm::ConstantRange &a,
                                                        const llvm::ConstantRange &b);
llvm::ConstantRange projectDifference(const llvm::ConstantRange &known,
                                      const llvm::ConstantRange &difference,
                                      bool knownIsFirst);

// Bounded sparse map of canonicalized modular differences (min(a, b) - max(a, b)).
// Writes invalidate every pair touching the overwritten key via forget().
template <typename Key, size_t MaxPairs = 32>
class SparseDifferences {
public:
  using Pair = std::pair<Key, Key>;

  std::map<Pair, llvm::ConstantRange> pairs;

  size_t size() const { return pairs.size(); }
  bool full() const { return pairs.size() == MaxPairs; }
  bool contains(const Pair &p) const { return pairs.contains(p); }

  std::optional<llvm::ConstantRange> find(const Key &a, const Key &b) const {
    auto it = pairs.find(std::minmax(a, b));
    if (it == pairs.end())
      return std::nullopt;
    return a < b ? it->second : negateRange(it->second);
  }

  void relate(const Key &a, const Key &b, const llvm::ConstantRange &d) {
    if (a == b)
      return;
    Pair key = std::minmax(a, b);
    auto it = pairs.find(key);
    if (d.isFullSet() || d.isEmptySet()) {
      if (it != pairs.end())
        pairs.erase(it);
      return;
    }
    llvm::ConstantRange canonical = a < b ? d : negateRange(d);
    if (it != pairs.end())
      it->second = std::move(canonical);
    else if (pairs.size() < MaxPairs)
      pairs.emplace(std::move(key), std::move(canonical));
  }

  void forget(const Key &k) {
    std::erase_if(pairs, [&](const auto &entry) {
      return entry.first.first == k || entry.first.second == k;
    });
  }

  // Collects relations (z, (y - z) + offset) for transferring x := y + offset.
  llvm::SmallVector<std::pair<Key, llvm::ConstantRange>, 4>
  shiftedFrom(const Key &y, const llvm::ConstantRange &offset) const {
    llvm::SmallVector<std::pair<Key, llvm::ConstantRange>, 4> edges;
    for (const auto &[p, d] : pairs) {
      if (p.first == y)
        edges.emplace_back(p.second, d.add(offset));
      if (p.second == y)
        edges.emplace_back(p.first, negateRange(d).add(offset));
    }
    return edges;
  }

  template <typename OtherDeltaFn>
  bool joinWith(OtherDeltaFn &&otherDelta, WidenPolicy policy,
                llvm::ArrayRef<llvm::ArrayRef<llvm::APInt>> thresholdSets = {}) {
    bool changed = false;
    for (auto it = pairs.begin(); it != pairs.end();) {
      auto &[p, d] = *it;
      auto incoming = otherDelta(p.first, p.second);
      if (incoming)
        incoming = joinOrWiden(d, *incoming, policy, thresholdSets);
      if (!incoming || incoming->isFullSet()) {
        it = pairs.erase(it);
        changed = true;
      } else {
        changed |= d != *incoming;
        d = *incoming;
        ++it;
      }
    }
    return changed;
  }
};

} // namespace vereda::analysis::numerical
