// Trailing zero bits through deep chains of sums, past any fixed depth of
// 32: d(k+1) = d(k) + (d(k) - 8) from x * 8 keeps three low zero bits at
// each of 40 levels, so its low three bits fold to 0 while its fourth bit
// (1 from the first level on) does not; e(k+1) = e(k) + e(k) from y * 8,
// 40 levels, folds the same way in linear time although each level reads
// e(k) twice (2^40 paths).
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto word = (*solver)->mkBVSort(64);
  Term d = t.mul(t.symbol("x", word), t.bv(8, 64));
  for (int i = 0; i < 40; ++i)
    d = t.add(d, t.sub(d, t.bv(8, 64)));
  assert(t.extract(d, 2, 0) == t.bv(0, 3));
  assert(t.extract(d, 3, 0) != t.bv(0, 4));

  Term e = t.mul(t.symbol("y", word), t.bv(8, 64));
  for (int i = 0; i < 40; ++i)
    e = t.add(e, e);
  assert(t.extract(e, 2, 0) == t.bv(0, 3));

  // Constant left shifts contribute trailing zero bits (#705).
  Term z = t.symbol("z", word), k = t.symbol("k", word);
  Term s3 = t.shl(z, t.bv(3, 64));
  assert(t.extract(s3, 2, 0) == t.bv(0, 3));
  assert(t.extract(s3, 3, 0) != t.bv(0, 4));
  Term s5 = t.shl(t.mul(z, t.bv(4, 64)), t.bv(3, 64));
  assert(t.extract(s5, 4, 0) == t.bv(0, 5));
  assert(t.extract(s5, 5, 0) != t.bv(0, 6));
  Term sOver = t.shl(z, t.bv(64, 64));
  assert(t.extract(sOver, 62, 0) == t.bv(0, 63));
  assert(t.extract(sOver, 63, 63) == t.bv(0, 1));
  assert(t.extract(t.shl(z, k), 0, 0) != t.bv(0, 1));

  // Bitwise ops, extensions, and choices propagate trailing zeros.
  Term masked = t.bvand(z, t.bv(~int64_t(7), 64));
  assert(t.extract(masked, 2, 0) == t.bv(0, 3));
  assert(t.extract(masked, 3, 0) != t.bv(0, 4));
  Term ored = t.bvor(s3, t.bv(16, 64));
  assert(t.extract(ored, 2, 0) == t.bv(0, 3));
  assert(t.extract(ored, 3, 0) != t.bv(0, 4));
  Term xored = t.bvxor(s3, t.bv(16, 64));
  assert(t.extract(xored, 2, 0) == t.bv(0, 3));
  assert(t.extract(xored, 3, 0) != t.bv(0, 4));
  Term narrow = t.shl(t.symbol("n32", (*solver)->mkBVSort(32)), t.bv(2, 32));
  assert(t.extract(t.zext(narrow, 32), 1, 0) == t.bv(0, 2));
  assert(t.extract(t.sext(narrow, 32), 1, 0) == t.bv(0, 2));
  Term cond = t.symbol("aligned_c", (*solver)->mkBoolSort());
  Term chosen = t.ite(cond, s3, masked);
  assert(t.extract(chosen, 2, 0) == t.bv(0, 3));
  assert(t.extract(chosen, 3, 0) != t.bv(0, 4));

  // Solver soundness check: for every trailing-zero rule and spread of
  // constants (including 0, 1, -1/all-ones, INT64_MIN, width-1, width),
  // Bitwuzla must not find any input with fewer trailing zero bits than
  // Terms::zeros inferred.
  auto checkZerosSound = [&](Term expr) {
    unsigned w = expr.width();
    unsigned inferred = 0;
    for (unsigned k = 1; k < w; ++k)
      if (t.extract(expr, k - 1, 0) == t.bv(0, k))
        inferred = k;
    if (inferred == w - 1 && t.extract(expr, w - 1, w - 1) == t.bv(0, 1))
      inferred = w;
    if (inferred == 0)
      return;
    auto low = (*solver)->mkBVExtract(inferred - 1, 0, t.solverTerm(expr));
    auto zero = (*solver)->mkBVFromDec(0, (*solver)->mkBVSort(inferred));
    assert((*solver)->checkSatAssuming({(*solver)->mkNot((*solver)->mkEqual(low, zero))}) ==
           camada::CheckResult::UNSAT);
  };

  for (unsigned w : {8u, 32u, 64u}) {
    auto sort = (*solver)->mkBVSort(w);
    Term a = t.symbol("za_" + std::to_string(w), sort);
    Term b = t.symbol("zb_" + std::to_string(w), sort);
    llvm::APInt minS = llvm::APInt::getSignedMinValue(w);
    llvm::APInt allOnes = llvm::APInt::getAllOnes(w);
    llvm::APInt mask8 = ~llvm::APInt(w, 7);
    std::vector<llvm::APInt> consts{
        llvm::APInt(w, 0), llvm::APInt(w, 1), llvm::APInt(w, 2), llvm::APInt(w, 3),
        llvm::APInt(w, w - 1), llvm::APInt(w, w), llvm::APInt(w, w + 5),
        minS, allOnes, mask8};
    for (const llvm::APInt &c : consts) {
      Term kc = t.bv(c);
      checkZerosSound(t.shl(a, kc));
      checkZerosSound(t.bvand(a, kc));
      checkZerosSound(t.bvand(kc, a));
      checkZerosSound(t.bvor(t.shl(a, t.bv(3, w)), kc));
      checkZerosSound(t.bvxor(t.shl(a, t.bv(3, w)), kc));
      checkZerosSound(t.ite(cond, t.shl(a, kc), t.bvand(b, kc)));
      if (w < 64) {
        checkZerosSound(t.zext(t.shl(a, kc), 64 - w));
        checkZerosSound(t.sext(t.shl(a, kc), 64 - w));
      }
    }
  }
  // Local constant folding on (x +/- c1) +/- c2 preserves x verbatim and
  // exposes combined trailing zero bits (#704).
  Term x = t.symbol("p", word), y = t.symbol("q", word);
  Term sum = t.add(x, y);
  assert(t.sub(t.add(sum, t.bv(4, 64)), t.bv(4, 64)) == sum);
  assert(t.add(t.sub(sum, t.bv(4, 64)), t.bv(4, 64)) == sum);
  assert(t.add(t.add(sum, t.bv(4, 64)), t.bv(6, 64)) == t.add(sum, t.bv(10, 64)));
  assert(t.sub(t.sub(sum, t.bv(4, 64)), t.bv(6, 64)) == t.sub(sum, t.bv(10, 64)));
  assert(t.add(t.sub(t.bv(4, 64), x), t.bv(6, 64)) == t.sub(t.bv(10, 64), x));
  assert(t.sub(t.sub(t.bv(10, 64), x), t.bv(4, 64)) == t.sub(t.bv(6, 64), x));
  // Cancelling c - (c - y) returns y verbatim without breaking sharing on
  // c2 - (y +/- c1) (#726).
  assert(t.sub(t.bv(4, 64), t.sub(t.bv(4, 64), sum)) == sum);
  Term sharedOff = t.add(x, t.bv(2, 64));
  assert(t.sub(t.bv(10, 64), sharedOff) != t.sub(t.bv(8, 64), x));
  Term aligned = t.sub(t.add(t.mul(x, t.bv(8, 64)), t.bv(20, 64)), t.bv(4, 64));
  assert(t.extract(aligned, 2, 0) == t.bv(0, 3));

  // Verify all eight local constant-chain rewrites modulo 2^64 with wrapping
  // constants (c1 = 2^63, c2 = 2^63 + 4).
  Term c1 = t.bv(llvm::APInt(64, uint64_t(1) << 63));
  Term c2 = t.bv(llvm::APInt(64, (uint64_t(1) << 63) + 4));
  auto sx = t.solverTerm(x), sc1 = t.solverTerm(c1), sc2 = t.solverTerm(c2);
  auto checkWrap = [&](Term folded, camada::SMTExprRef raw) {
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(folded), raw))}) ==
           camada::CheckResult::UNSAT);
  };
  checkWrap(t.add(t.add(x, c1), c2), (*solver)->mkBVAdd((*solver)->mkBVAdd(sx, sc1), sc2));
  checkWrap(t.add(t.sub(x, c1), c2), (*solver)->mkBVAdd((*solver)->mkBVSub(sx, sc1), sc2));
  checkWrap(t.add(t.add(c1, x), c2), (*solver)->mkBVAdd((*solver)->mkBVAdd(sc1, sx), sc2));
  checkWrap(t.add(t.sub(c1, x), c2), (*solver)->mkBVAdd((*solver)->mkBVSub(sc1, sx), sc2));
  checkWrap(t.sub(t.add(x, c1), c2), (*solver)->mkBVSub((*solver)->mkBVAdd(sx, sc1), sc2));
  checkWrap(t.sub(t.sub(x, c1), c2), (*solver)->mkBVSub((*solver)->mkBVSub(sx, sc1), sc2));
  checkWrap(t.sub(t.add(c1, x), c2), (*solver)->mkBVSub((*solver)->mkBVAdd(sc1, sx), sc2));
  checkWrap(t.sub(t.sub(c1, x), c2), (*solver)->mkBVSub((*solver)->mkBVSub(sc1, sx), sc2));
  checkWrap(t.sub(c1, t.sub(c1, x)), (*solver)->mkBVSub(sc1, (*solver)->mkBVSub(sc1, sx)));
  return 0;
}
