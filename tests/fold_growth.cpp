// Constant values are free in the logical meter, but occupy retained storage.
#undef NDEBUG
#include "encode/terms.h"
#include "analysis/candidates.h"
#include "solver/solver.h"
#include <cassert>
int main() {
  // Compact observations must preserve endpoints, widths and visit order,
  // including wrapped, empty and full ranges. Wider observations use APInts.
  for (unsigned w : {1u, 8u, 32u, 65u}) {
    vereda::analysis::HeaderDifference difference{nullptr, nullptr, {}};
    llvm::SmallVector<llvm::ConstantRange, 4> expected{
        llvm::ConstantRange::getFull(w), llvm::ConstantRange::getEmpty(w),
        llvm::ConstantRange(llvm::APInt(w, 1)),
        llvm::ConstantRange(llvm::APInt::getAllOnes(w), llvm::APInt(w, 1))};
    for (const auto &range : expected) difference.append(range);
    unsigned i = 0;
    difference.forEach([&](const llvm::ConstantRange &range) { assert(range == expected[i++]); });
    assert(i == expected.size());
  }
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  vereda::encode::Terms t(s);
  auto width = s.mkBVSort(32);
  llvm::DenseSet<uint64_t> seen;
  const auto storageBefore = t.retainedCount();
  auto value = t.bv(0, 32);
  for (unsigned i = 0; i < 2000; ++i) {
    value = t.add(value, t.bv(i, 32));
    assert(t.chargeGrowth(value, seen, 1024) == 0);
  }
  assert(t.retainedCount() > storageBefore);
  assert(t.isLiteral(t.fromSolver(s.mkBool(true))));
  auto raw = t.fromSolver(s.mkBVFromDec(123456, 32));
  assert(t.isLiteral(raw));
  assert(t.chargeGrowth(raw, seen, 1024) == 0);
  assert(t.chargeGrowth(raw, seen, 1024, true) == 0);
  assert(seen.empty());
  auto x = t.symbol("input", width);
  assert(!t.isLiteral(x));
  assert(t.chargeGrowth(x, seen, 0) == 0);
  assert(t.chargeGrowth(x, seen, 1024) == 1);
  assert(t.chargeGrowth(x, seen, 1024) == 0);
  assert(t.chargeGrowth(x, seen, 1024, true) == 1);
  llvm::DenseSet<uint64_t> separatelyCharged;
  assert(t.chargeGrowth(x, separatelyCharged, 1024, false, true) == 0);
  assert(t.chargeGrowth(x, separatelyCharged, 1024, true, true) == 1);
  auto symbolic = t.mul(x, x);
  assert(t.chargeGrowth(symbolic, seen, 1024) > 0);
  assert(t.chargeGrowth(symbolic, seen, 1024) == 0);
  for (unsigned i = 0; i < 2000; ++i)
    symbolic = t.mul(symbolic, x);
  assert(t.chargeGrowth(symbolic, seen, 17) == 17);
}
