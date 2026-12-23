// Signed ranges through deep add, sub and mul chains: a comparison folds as
// it is built when a sum of sign-extended bytes 20 deep stays below it, a
// chain that uses each term twice 30 deep is settled in linear time, under
// a path's bounds a sum decides without leaving those bounds behind, and
// sums 40 deep, past any fixed depth of 32, are bounded on every path when
// first queried at their top and under a path's bounds, signed and unsigned,
// and a level inside such a sum keeps its range after a query at the top.
// An ite has the hull of its arms' ranges, unsigned and signed, alone, in
// chains (100000 deep among them) and under a path's bounds, and none when
// an arm has none; under a path's bounds a comparison looks into a bounded
// number of a chain's ites.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <optional>
#include <string>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto byte = (*solver)->mkBVSort(8), word = (*solver)->mkBVSort(32);

  // 20 bytes in [-128, 127] sum to [-2560, 2540].
  Term sum = t.sext(t.symbol("b0", byte), 24);
  for (int i = 1; i < 20; ++i)
    sum = t.add(sum, t.sext(t.symbol("b" + std::to_string(i), byte), 24));
  assert(t.isTrue(t.slt(sum, t.bv(2541, 32))));
  assert(t.isTrue(t.sle(t.bv(-2560, 32), sum)));
  assert(!t.isTrue(t.slt(sum, t.bv(2540, 32))));

  // d(k+1) = d(k) + (d(k) - 1) from a byte: below 2^38 after 30 steps. Each
  // level reads d(k) twice, so without a cache this is 2^30 calls.
  Term d = t.sext(t.symbol("d", byte), 56);
  for (int i = 0; i < 30; ++i)
    d = t.add(d, t.sub(d, t.bv(1, 64)));
  assert(t.isTrue(t.slt(d, t.bv(int64_t(1) << 38, 64))));

  // Under bounds [-10, 10] for each of 20 words, their sum is below 201;
  // without them it may be anything.
  Term w = t.symbol("w0", word);
  std::vector<Term> words{w};
  for (int i = 1; i < 20; ++i) {
    words.push_back(t.symbol("w" + std::to_string(i), word));
    w = t.add(w, words.back());
  }
  auto known = [&](const Term &x) -> std::optional<Terms::Bounds> {
    for (const Term &v : words)
      if (x == v)
        return Terms::Bounds{0, 0xffffffffu, -10, 10};
    return std::nullopt;
  };
  Term below = t.slt(w, t.bv(201, 32));
  assert(!t.isTrue(below));
  assert(t.decide(below, known) == 1);
  assert(t.decide(t.slt(w, t.bv(200, 32)), known) == -1);
  assert(!t.isTrue(t.sle(w, t.bv(200, 32))));
  assert(t.decide(t.sle(w, t.bv(200, 32)), {}) == -1);

  // 40 bytes in [-128, 127], summed with no query in between, sum to
  // [-5120, 5080].
  Term deep = t.sext(t.symbol("c0", byte), 24);
  for (int i = 1; i < 40; ++i)
    deep = t.add(deep, t.sext(t.symbol("c" + std::to_string(i), byte), 24));
  assert(t.isTrue(t.slt(deep, t.bv(5081, 32))));
  assert(!t.isTrue(t.slt(deep, t.bv(5080, 32))));

  // Under bounds [-10, 10] for each of 40 words, their sum is below 401.
  Term v = t.symbol("v0", word);
  std::vector<Term> vs{v};
  for (int i = 1; i < 40; ++i) {
    vs.push_back(t.symbol("v" + std::to_string(i), word));
    v = t.add(v, vs.back());
  }
  auto knownV = [&](const Term &x) -> std::optional<Terms::Bounds> {
    for (const Term &u : vs)
      if (x == u)
        return Terms::Bounds{0, 0xffffffffu, -10, 10};
    return std::nullopt;
  };
  assert(t.decide(t.slt(v, t.bv(401, 32)), knownV) == 1);
  assert(t.decide(t.slt(v, t.bv(400, 32)), knownV) == -1);
  assert(t.decide(t.slt(v, t.bv(401, 32)), {}) == -1);

  // 40 bytes zero-extended, summed with no query in between, sum to at most
  // 10200; asked after the top, the sum of the first 20 is at most 5100.
  Term up = t.zext(t.symbol("e0", byte), 24), half;
  for (int i = 1; i < 40; ++i) {
    up = t.add(up, t.zext(t.symbol("e" + std::to_string(i), byte), 24));
    if (i == 19)
      half = up;
  }
  assert(t.isTrue(t.ult(up, t.bv(10201, 32))));
  assert(!t.isTrue(t.ult(up, t.bv(10200, 32))));
  assert(t.isTrue(t.ult(half, t.bv(5101, 32))));
  assert(!t.isTrue(t.ult(half, t.bv(5100, 32))));

  // Under bounds [0, 10] for each of 40 words, their sum is below 401.
  Term u = t.symbol("u0", word);
  std::vector<Term> us{u};
  for (int i = 1; i < 40; ++i) {
    us.push_back(t.symbol("u" + std::to_string(i), word));
    u = t.add(u, us.back());
  }
  auto knownU = [&](const Term &x) -> std::optional<Terms::Bounds> {
    for (const Term &y : us)
      if (x == y)
        return Terms::Bounds{0, 10, 0, 10};
    return std::nullopt;
  };
  assert(t.decide(t.ult(u, t.bv(401, 32)), knownU) == 1);
  assert(t.decide(t.ult(u, t.bv(400, 32)), knownU) == -1);
  assert(t.decide(t.ult(u, t.bv(401, 32)), {}) == -1);

  // ite(g, x, y) ranges from the least lo to the greatest hi, with a stride
  // dividing both arms' strides and the distance between their lows.
  auto boolean = (*solver)->mkBoolSort(), shortSort = (*solver)->mkBVSort(16);
  auto guard = [&](int i) { return t.symbol("g" + std::to_string(i), boolean); };
  auto is = [&](std::optional<Terms::Range> r, uint64_t lo, uint64_t hi, uint64_t stride) {
    return r && r->lo == lo && r->hi == hi && r->stride == stride;
  };
  auto open = [&](const Term &cmp) { return !t.isTrue(cmp) && !t.isFalse(cmp); };
  Term ia = t.zext(t.symbol("ia", byte), 24), ib = t.zext(t.symbol("ib", byte), 24);
  assert(is(t.range(t.ite(guard(0), ia, t.bv(300, 32))), 0, 300, 1));
  // Multiples of 4 from 0 and from 2 make multiples of 2.
  Term four = t.shl(ia, t.bv(2, 32)), twoMore = t.add(t.shl(ib, t.bv(2, 32)), t.bv(2, 32));
  assert(is(t.range(four), 0, 1020, 4) && is(t.range(twoMore), 2, 1022, 4));
  assert(is(t.range(t.ite(guard(1), four, twoMore)), 0, 1022, 2));
  // Two values, 3 and 7, are one stride apart.
  assert(is(t.range(t.ite(guard(2), t.bv(3, 32), t.bv(7, 32))), 3, 7, 4));
  // Three deep, every arm a multiple of 4 up to 1024.
  Term chain = t.ite(guard(5), t.bv(12, 32),
                     t.ite(guard(4), t.bv(4, 32), t.ite(guard(3), four, t.bv(1024, 32))));
  assert(is(t.range(chain), 0, 1024, 4));
  assert(t.isTrue(t.ult(chain, t.bv(1025, 32))));
  assert(open(t.ult(chain, t.bv(1024, 32))));
  // Two bytes are below 256; with a 16-bit arm the comparison stays open.
  assert(t.isTrue(t.ult(t.ite(guard(6), ia, ib), t.bv(256, 32))));
  assert(open(t.ult(t.ite(guard(7), ia, t.zext(t.symbol("ih", shortSort), 16)), t.bv(256, 32))));
  // An arm with no range, a word nothing bounds, leaves the ite none.
  Term free = t.ite(guard(8), ia, t.symbol("ix", word));
  assert(!t.range(free));
  assert(open(t.ult(free, t.bv(256, 32))));
  // A sign-extended byte and a zero-extended one: [-128, 255] signed, and
  // no unsigned range, as the first has none.
  Term both = t.ite(guard(9), t.sext(t.symbol("is", byte), 24), ib);
  assert(!t.range(both));
  assert(t.isTrue(t.slt(both, t.bv(256, 32))) && t.isTrue(t.sle(t.bv(-128, 32), both)));
  assert(open(t.slt(both, t.bv(255, 32))) && open(t.slt(t.bv(-128, 32), both)));

  // Under a path's bounds: kx in [10, 20], ky in [-10, 10] signed, kz 5.
  Term kx = t.symbol("kx", word), ky = t.symbol("ky", word), kz = t.symbol("kz", word);
  auto knownK = [&](const Term &x) -> std::optional<Terms::Bounds> {
    if (x == kx)
      return Terms::Bounds{10, 20, 10, 20};
    if (x == ky)
      return Terms::Bounds{0, 0xffffffffu, -10, 10};
    if (x == kz)
      return Terms::Bounds{5, 5, 5, 5};
    return std::nullopt;
  };
  Term narrowed = t.ite(guard(10), kx, t.bv(300, 32));
  assert(!t.range(narrowed));
  assert(is(t.range(narrowed, knownK), 10, 300, 1));
  assert(t.decide(t.ult(narrowed, t.bv(301, 32)), knownK) == 1);
  assert(t.decide(t.ult(narrowed, t.bv(300, 32)), knownK) == -1);
  assert(t.decide(t.ule(t.bv(10, 32), narrowed), knownK) == 1);
  assert(t.decide(t.ult(narrowed, t.bv(301, 32)), {}) == -1);
  Term signedK = t.ite(guard(11), ky, ia);
  assert(t.decide(t.slt(signedK, t.bv(256, 32)), knownK) == 1);
  assert(t.decide(t.sle(t.bv(-10, 32), signedK), knownK) == 1);
  assert(t.decide(t.slt(t.bv(-10, 32), signedK), knownK) == -1);
  assert(t.decide(t.slt(signedK, t.bv(256, 32)), {}) == -1);
  // Two arms of one value, 5, keep stride 0.
  Term fives = t.ite(guard(12), t.bv(5, 32), kz);
  assert(is(t.range(fives, knownK), 5, 5, 0));
  assert(t.decide(t.eq(fives, t.bv(5, 32)), knownK) == 1);

  // A phi chain 100000 deep, each level a byte or the level below: the
  // walk must not recurse through it.
  Term phis = ia;
  for (int i = 0; i < 100000; ++i)
    phis = t.ite(t.symbol("p" + std::to_string(i), boolean), ib, phis);
  assert(t.isTrue(t.ult(phis, t.bv(256, 32))));
  assert(t.isTrue(t.slt(phis, t.bv(256, 32))));

  // Under a path's bounds, one comparison looks into at most 32 ites
  // (Terms::MaxKnownItes) in each walk, range's and srange's; past them the
  // chain's range on every path stands for it (#594). known is asked of each
  // term a walk visits: without the cap, one query asks it of the whole
  // chain. The ite on top still sees kx's and ky's bounds.
  Term top = t.ite(guard(13), kx, phis);
  unsigned asked = 0;
  auto counting = [&](const Term &x) { return ++asked, knownK(x); };
  assert(t.decide(t.ult(top, t.bv(256, 32)), counting) == 1);
  assert(asked < 8 * 32);
  asked = 0;
  assert(t.decide(t.slt(top, t.bv(256, 32)), counting) == 1);
  assert(asked < 8 * 32);
  assert(t.decide(t.ult(top, t.bv(256, 32)), {}) == -1);
  // = takes the unsigned range, then the signed one, each with its budget.
  Term topY = t.ite(guard(14), ky, phis);
  assert(t.decide(t.eq(topY, t.bv(-100, 32)), knownK) == 0);
  // In one assuming walk each comparison has its own budget: after the
  // first used its own on one chain, the second's top still sees kx's.
  Term chainB = ia;
  for (int i = 0; i < 1000; ++i)
    chainB = t.ite(t.symbol("r" + std::to_string(i), boolean), ib, chainB);
  Term topB = t.ite(guard(15), kx, chainB);
  assert(t.isTrue(
      t.assuming(t.land(t.ult(top, t.bv(256, 32)), t.ult(topB, t.bv(256, 32))), knownK)));
  // A Boolean decision shares those range budgets across its comparisons.
  // Distinct chains prevent scratch-cache sharing from hiding a reset per arm.
  Term conjunction = t.boolean(true);
  for (unsigned j = 0; j < 12; ++j) {
    Term branch = ia;
    for (unsigned i = 0; i < 64; ++i)
      branch = t.ite(t.symbol("budget" + std::to_string(j) + ":" + std::to_string(i), boolean),
                     ib, branch);
    branch = t.ite(t.symbol("budget-top" + std::to_string(j), boolean), kx, branch);
    conjunction = t.land(conjunction, t.ult(branch, t.bv(256, 32)));
  }
  asked = 0;
  t.decide(conjunction, counting);
  // Known is asked more than once per choice it looks into (77 times here),
  // far fewer than a fresh budget for each of the 12 chains would ask.
  assert(asked < 4 * 32);

  // Signed ranges through constant left shifts (#705).
  {
    Term sb = t.sext(t.symbol("shl_b", byte), 24);
    Term shifted = t.shl(sb, t.bv(4, 32)); // [-2048, 2032]
    assert(t.isTrue(t.slt(shifted, t.bv(2033, 32))));
    assert(t.isTrue(t.sle(t.bv(-2048, 32), shifted)));
    assert(!t.isTrue(t.slt(shifted, t.bv(2032, 32))));

    Term v8 = t.symbol("shl_v8", byte);
    auto fit8 = [&](const Term &x) -> std::optional<Terms::Bounds> {
      if (x == v8)
        return Terms::Bounds{0, 255, -15, 15};
      return std::nullopt;
    };
    auto wrap8 = [&](const Term &x) -> std::optional<Terms::Bounds> {
      if (x == v8)
        return Terms::Bounds{0, 255, -17, 15};
      return std::nullopt;
    };
    Term s8 = t.shl(v8, t.bv(3, 8));
    assert(t.decide(t.sle(s8, t.bv(120, 8)), fit8) == 1);
    assert(t.decide(t.sle(t.bv(-120, 8), s8), fit8) == 1);
    assert(t.decide(t.sle(s8, t.bv(120, 8)), wrap8) == -1);

    auto word64 = (*solver)->mkBVSort(64);
    Term v64 = t.symbol("shl_v64", word64);
    auto negUnit = [&](const Term &x) -> std::optional<Terms::Bounds> {
      if (x == v64)
        return Terms::Bounds{0, ~uint64_t(0), -1, 0};
      return std::nullopt;
    };
    auto posUnit = [&](const Term &x) -> std::optional<Terms::Bounds> {
      if (x == v64)
        return Terms::Bounds{0, 1, 0, 1};
      return std::nullopt;
    };
    Term s63 = t.shl(v64, t.bv(63, 64));
    assert(t.decide(t.sle(s63, t.bv(0, 64)), negUnit) == 1);
    assert(t.decide(t.sle(t.bv(0, 64), s63), posUnit) == -1);

    Term sOver = t.shl(sb, t.bv(32, 32));
    assert(t.isTrue(t.sle(sOver, t.bv(0, 32))));
    assert(t.isTrue(t.sle(t.bv(0, 32), sOver)));

    // Signed ranges through constant ashr, sdiv, srem.
    Term ashr3 = t.ashr(sb, t.bv(3, 32)); // [-16, 15]
    assert(t.isTrue(t.sle(ashr3, t.bv(15, 32))));
    assert(t.isTrue(t.sle(t.bv(-16, 32), ashr3)));
    assert(!t.isTrue(t.sle(ashr3, t.bv(14, 32))));

    Term sdivPos = t.sdiv(sb, t.bv(4, 32)); // [-32, 31]
    assert(t.isTrue(t.sle(sdivPos, t.bv(31, 32))));
    assert(t.isTrue(t.sle(t.bv(-32, 32), sdivPos)));
    Term sdivNeg = t.sdiv(sb, t.bv(-4, 32)); // [-31, 32]
    assert(t.isTrue(t.sle(sdivNeg, t.bv(32, 32))));
    assert(t.isTrue(t.sle(t.bv(-31, 32), sdivNeg)));
    // INT_MIN / -1 wraps, so sdiv by -1 on full 8-bit must not fold.
    Term sdivWrap = t.sdiv(v8, t.bv(-1, 8));
    assert(!t.isTrue(t.sle(sdivWrap, t.bv(126, 8))));

    Term sym32 = t.symbol("rem_u32", word);
    Term srem5 = t.srem(sym32, t.bv(5, 32)); // [-4, 4]
    assert(t.isTrue(t.sle(srem5, t.bv(4, 32))));
    assert(t.isTrue(t.sle(t.bv(-4, 32), srem5)));
    assert(!t.isTrue(t.sle(srem5, t.bv(3, 32))));
    Term sremNonNeg = t.srem(t.zext(t.symbol("rem_b8", byte), 24), t.bv(-5, 32)); // [0, 4]
    assert(t.isTrue(t.sle(t.bv(0, 32), sremNonNeg)));
    assert(t.isTrue(t.sle(sremNonNeg, t.bv(4, 32))));

    // Unsigned ranges through constant bvand, udiv, urem (even on unbounded symbols).
    Term masked7 = t.bvand(sym32, t.bv(7, 32));
    assert(t.isTrue(t.ule(masked7, t.bv(7, 32))));
    assert(!t.isTrue(t.ule(masked7, t.bv(6, 32))));
    Term urem8 = t.urem(sym32, t.bv(8, 32));
    assert(t.isTrue(t.ule(urem8, t.bv(7, 32))));
    assert(!t.isTrue(t.ule(urem8, t.bv(6, 32))));
    Term udiv2 = t.udiv(sym32, t.bv(2, 32));
    assert(t.isTrue(t.ule(udiv2, t.bv(0x7fffffffu, 32))));
    assert(!t.isTrue(t.ule(udiv2, t.bv(0x7ffffffeu, 32))));

    // Solver soundness check for every new signed and unsigned range rule
    // across widths 8, 32, 64 and tricky constants (0, 1, 2, 3, 7, -1,
    // INT_MIN/INT64_MIN, all-ones, w-1, w, w+5).
    auto sminW = [](unsigned w) -> int64_t {
      return w == 64 ? INT64_MIN : -(int64_t(1) << (w - 1));
    };
    auto smaxW = [](unsigned w) -> int64_t {
      return w == 64 ? INT64_MAX : (int64_t(1) << (w - 1)) - 1;
    };
    auto umaxW = [](unsigned w) -> uint64_t {
      return w == 64 ? ~uint64_t(0) : (uint64_t(1) << w) - 1;
    };
    auto checkSignedSound = [&](Term expr, Term sym, Terms::Known kn,
                                int64_t symLo, int64_t symHi, unsigned w) {
      // Binary-search the exact tightest [lo, hi] that srange/decide proves.
      auto provesHi = [&](int64_t bound) {
        Term c = t.sle(expr, t.bv(bound, w));
        return t.isTrue(c) || t.decide(c, kn) == 1;
      };
      auto provesLo = [&](int64_t bound) {
        Term c = t.sle(t.bv(bound, w), expr);
        return t.isTrue(c) || t.decide(c, kn) == 1;
      };
      __int128 loL = sminW(w), loR = smaxW(w);
      while (loL < loR) {
        __int128 mid = loL + (loR - loL + 1) / 2;
        if (provesLo(int64_t(mid)))
          loL = mid;
        else
          loR = mid - 1;
      }
      __int128 hiL = sminW(w), hiR = smaxW(w);
      while (hiL < hiR) {
        __int128 mid = hiL + (hiR - hiL) / 2;
        if (provesHi(int64_t(mid)))
          hiR = mid;
        else
          hiL = mid + 1;
      }
      int64_t infLo = int64_t(loL), infHi = int64_t(hiR);
      assert(infLo <= infHi);
      auto sort = (*solver)->mkBVSort(w);
      auto sSym = t.solverTerm(sym), sExpr = t.solverTerm(expr);
      auto inDom = (*solver)->mkAnd(
          (*solver)->mkBVSle((*solver)->mkBVFromDec(symLo, sort), sSym),
          (*solver)->mkBVSle(sSym, (*solver)->mkBVFromDec(symHi, sort)));
      auto outside = (*solver)->mkOr(
          (*solver)->mkBVSlt(sExpr, (*solver)->mkBVFromDec(infLo, sort)),
          (*solver)->mkBVSlt((*solver)->mkBVFromDec(infHi, sort), sExpr));
      assert((*solver)->checkSatAssuming({inDom, outside}) == camada::CheckResult::UNSAT);
    };
    auto checkUnsignedSound = [&](Term expr, Term sym, Terms::Known kn,
                                  uint64_t symLo, uint64_t symHi, unsigned w) {
      auto r = t.range(expr, kn);
      if (!r)
        return;
      assert(r->lo <= r->hi);
      auto sort = (*solver)->mkBVSort(w);
      auto sSym = t.solverTerm(sym), sExpr = t.solverTerm(expr);
      auto inDom = (*solver)->mkAnd(
          (*solver)->mkBVUle((*solver)->mkBVFromDec(symLo, sort), sSym),
          (*solver)->mkBVUle(sSym, (*solver)->mkBVFromDec(symHi, sort)));
      auto outside = (*solver)->mkOr(
          (*solver)->mkBVUlt(sExpr, (*solver)->mkBVFromDec(r->lo, sort)),
          (*solver)->mkBVUlt((*solver)->mkBVFromDec(r->hi, sort), sExpr));
      assert((*solver)->checkSatAssuming({inDom, outside}) == camada::CheckResult::UNSAT);
    };

    for (unsigned w : {8u, 32u, 64u}) {
      auto sort = (*solver)->mkBVSort(w);
      Term sym = t.symbol("sound_" + std::to_string(w), sort);
      std::vector<std::pair<int64_t, int64_t>> sIntervals{
          {sminW(w), smaxW(w)},
          {sminW(w), sminW(w) + 5},
          {-16, 15},
          {-1, 0},
          {0, 1},
          {0, 50},
          {-50, 0},
      };
      std::vector<llvm::APInt> consts{
          llvm::APInt(w, 0), llvm::APInt(w, 1), llvm::APInt(w, 2), llvm::APInt(w, 3),
          llvm::APInt(w, 7), llvm::APInt(w, w - 1), llvm::APInt(w, w), llvm::APInt(w, w + 5),
          llvm::APInt::getSignedMinValue(w), llvm::APInt::getAllOnes(w)};
      for (auto [ilo, ihi] : sIntervals) {
        auto kn = [&](const Term &x) -> std::optional<Terms::Bounds> {
          if (x == sym)
            return Terms::Bounds{0, umaxW(w), ilo, ihi};
          return std::nullopt;
        };
        for (const llvm::APInt &c : consts) {
          Term kc = t.bv(c);
          checkSignedSound(t.shl(sym, kc), sym, kn, ilo, ihi, w);
          checkSignedSound(t.ashr(sym, kc), sym, kn, ilo, ihi, w);
          if (!c.isZero()) {
            checkSignedSound(t.sdiv(sym, kc), sym, kn, ilo, ihi, w);
            checkSignedSound(t.srem(sym, kc), sym, kn, ilo, ihi, w);
          }
        }
      }
      std::vector<std::pair<uint64_t, uint64_t>> uIntervals{
          {0, umaxW(w)},
          {0, 50},
          {10, 100},
      };
      for (auto [ulo, uhi] : uIntervals) {
        auto kn = [&](const Term &x) -> std::optional<Terms::Bounds> {
          if (x == sym)
            return Terms::Bounds{ulo, uhi, sminW(w), smaxW(w)};
          return std::nullopt;
        };
        for (const llvm::APInt &c : consts) {
          Term kc = t.bv(c);
          checkUnsignedSound(t.bvand(sym, kc), sym, kn, ulo, uhi, w);
          checkUnsignedSound(t.bvand(kc, sym), sym, kn, ulo, uhi, w);
          if (!c.isZero()) {
            checkUnsignedSound(t.udiv(sym, kc), sym, kn, ulo, uhi, w);
            checkUnsignedSound(t.urem(sym, kc), sym, kn, ulo, uhi, w);
          }
        }
      }
    }
  }
  // Invert only a wrapping signed abs whose minimum value is excluded.
  {
    auto minW = [](unsigned w) { return w == 64 ? INT64_MIN : -(int64_t(1) << (w - 1)); };
    auto maxW = [](unsigned w) { return w == 64 ? INT64_MAX : (int64_t(1) << (w - 1)) - 1; };
    auto maskW = [](unsigned w) { return w == 64 ? UINT64_MAX : (uint64_t(1) << w) - 1; };
    std::vector<std::pair<Term, Terms::Bounds>> facts;
    auto kn = [&](const Term &v) -> std::optional<Terms::Bounds> {
      for (auto &[key, bound] : facts) if (key == v) return bound;
      return std::nullopt;
    };
    auto save = [&](const Term &v, const Terms::Bounds &b) {
      for (auto &[key, bound] : facts) if (key == v) { bound = b; return; }
      facts.emplace_back(v, b);
    };
    auto learn = [&](const Term &c, bool holds = true) { t.narrow(c, holds, kn, save); };
    for (unsigned w : {1u, 2u, 4u, 8u, 32u, 64u}) {
      Term x = t.symbol("abs_bounds_" + std::to_string(w), (*solver)->mkBVSort(w));
      Term zero = t.bv(0, w), ax = t.ite(t.slt(x, zero), t.sub(zero, x), x);
      facts.clear();
      learn(t.slt(t.bv(minW(w), w), x));
      int64_t hi = std::min<int64_t>(maxW(w), 5);
      learn(t.sle(ax, t.bv(hi, w)));
      auto b = kn(x); assert(b && b->slo >= -hi && b->shi <= hi);
      // A stricter subsequent condition must intersect rather than reset facts.
      if (hi > 1) {
        learn(t.slt(ax, t.bv(hi, w)));
        b = kn(x); assert(b && b->slo >= 1 - hi && b->shi <= hi - 1);
      }
      facts.clear();
      learn(t.slt(ax, t.bv(std::max<int64_t>(1, hi), w)));
      // Without INT_MIN exclusion, abs wraps to a negative value at INT_MIN.
      b = kn(x); assert(!b || b->slo == minW(w));
    }
    for (auto [w, limit] : {std::pair(32u, int64_t(46341)),
                            std::pair(64u, int64_t(3037000500))}) {
      Term v = t.symbol("abs_square_limit_" + std::to_string(w), (*solver)->mkBVSort(w));
      Term z = t.bv(0, w), av = t.ite(t.slt(v, z), t.sub(z, v), v);
      facts.clear(); learn(t.slt(t.bv(minW(w), w), v));
      learn(t.slt(av, t.bv(limit, w)));
      assert(t.decide(t.smulo(v, v), kn) == 0);
      facts.clear(); learn(t.slt(t.bv(minW(w), w), v));
      learn(t.sle(av, t.bv(limit, w)));
      assert(t.decide(t.smulo(v, v), kn) == -1);
    }
    Term x = t.symbol("abs_square8", byte), zero = t.bv(0, 8);
    Term ax = t.ite(t.slt(x, zero), t.sub(zero, x), x);
    facts.clear(); learn(t.slt(t.bv(-128, 8), x)); learn(t.slt(ax, t.bv(12, 8)));
    assert(t.decide(t.smulo(x, x), kn) == 0);
    facts.clear(); learn(t.slt(t.bv(-128, 8), x)); learn(t.sle(ax, t.bv(12, 8)));
    assert(t.decide(t.smulo(x, x), kn) == -1);
    facts.clear(); learn(t.slt(ax, t.bv(12, 8)));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(x, t.bv(-128, 8))),
                                      t.solverTerm(t.slt(ax, t.bv(12, 8))),
                                      t.solverTerm(t.smulo(x, x))}) ==
           camada::CheckResult::SAT);
    // A lower bound on abs does not choose a sign or imply an upper bound.
    facts.clear(); learn(t.slt(t.bv(-128, 8), x)); auto before = kn(x);
    learn(t.sle(t.bv(4, 8), ax)); assert(kn(x) == before);
    // Existing signed, unsigned and excluded facts remain intersected.
    facts.clear(); save(x, Terms::Bounds{0, 255, -9, 7, {1}});
    learn(t.sle(ax, t.bv(5, 8))); auto b = kn(x);
    assert(b && b->slo == -5 && b->shi == 5 && llvm::is_contained(b->excluded, 1));
    learn(t.sle(ax, t.bv(3, 8))); b = kn(x);
    assert(b && b->slo == -3 && b->shi == 3 && llvm::is_contained(b->excluded, 1));
    assert(t.decide(t.smulo(x, x), {}) == -1);
    Term y = t.symbol("abs_other8", byte);
    for (Term other : {t.ite(t.slt(y, zero), t.sub(zero, x), x),
                       t.ite(t.slt(x, zero), t.sub(zero, y), x),
                       t.ite(t.slt(x, zero), x, t.sub(zero, x)),
                       t.ite(t.sle(x, zero), t.sub(zero, x), x),
                       t.ite(t.slt(zero, x), t.sub(zero, x), x),
                       t.ite(t.slt(x, zero), t.sub(t.bv(1, 8), x), x),
                       t.ite(t.ult(x, t.bv(128, 8)), t.sub(zero, x), x)}) {
      facts.clear(); learn(t.slt(t.bv(-128, 8), x)); before = kn(x);
      learn(t.sle(other, t.bv(5, 8))); assert(kn(x) == before); assert(!kn(y));
    }
    // Exhaustively check the inferred domain, including wrapped INT_MIN.
    for (unsigned w = 2; w <= 8; ++w) {
      Term v = t.symbol("abs_exhaustive_" + std::to_string(w), (*solver)->mkBVSort(w));
      Term z = t.bv(0, w), av = t.ite(t.slt(v, z), t.sub(z, v), v);
      for (bool excludeMin : {false, true})
        for (bool strict : {false, true})
          for (bool holds : {false, true})
            for (int64_t hi = minW(w); hi <= maxW(w); ++hi) {
              facts.clear();
              if (excludeMin) learn(t.slt(t.bv(minW(w), w), v));
              learn(strict ? t.slt(av, t.bv(hi, w)) : t.sle(av, t.bv(hi, w)), holds);
              auto bound = kn(v);
              for (int64_t value = minW(w) + excludeMin; value <= maxW(w); ++value) {
                int64_t absolute = value == minW(w) ? value : value < 0 ? -value : value;
                if ((strict ? absolute < hi : absolute <= hi) != holds) continue;
                uint64_t bits = uint64_t(value) & maskW(w);
                assert(!bound || (bound->slo <= value && value <= bound->shi &&
                                  bound->ulo <= bits && bits <= bound->uhi &&
                                  !llvm::is_contained(bound->excluded, bits)));
              }
            }
    }
  }
  // The unsigned and signed queries share one lookup, including an absent
  // fact, but a later query must see facts that changed or disappeared.
  {
    Term x = t.symbol("query_fact_x", word);
    Term cmp = t.slt(x, t.bv(5, 32));
    std::optional<Terms::Bounds> fact = Terms::Bounds{0, 3, 0, 3};
    unsigned calls = 0;
    auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
      if (v != x) return std::nullopt;
      ++calls;
      return fact;
    };
    assert(t.decide(cmp, known) == 1);
    assert(calls == 1);
    fact = Terms::Bounds{10, 20, 10, 20};
    calls = 0;
    assert(t.decide(cmp, known) == 0);
    assert(calls == 1);
    fact.reset();
    calls = 0;
    assert(t.decide(cmp, known) == -1);
    assert(calls == 1);
    fact = Terms::Bounds{0, 3, 0, 3};
    auto range = t.range(x, known);
    assert(range && range->lo == 0 && range->hi == 3);
    fact = Terms::Bounds{10, 20, 10, 20};
    range = t.range(x, known);
    assert(range && range->lo == 10 && range->hi == 20);
  }
  // A later literal in one narrow must see the bound set by an earlier
  // literal. A fact passed between walks must not survive a set callback.
  {
    Term x = t.symbol("learn_fact_x", word), y = t.symbol("learn_fact_y", word);
    llvm::DenseMap<const void *, Terms::Bounds> facts;
    facts[x.id()] = Terms::Bounds{0, 100, 0, 100};
    facts[y.id()] = Terms::Bounds{0, 10, 0, 10};
    auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
      auto it = facts.find(v.id());
      return it == facts.end() ? std::nullopt : std::optional<Terms::Bounds>(it->second);
    };
    Term cond = t.land(t.ult(x, t.bv(5, 32)), t.ule(y, x));
    t.narrow(cond, true, known, [&](const Term &v, const Terms::Bounds &b) {
      facts[v.id()] = b;
    });
    assert(facts.lookup(x.id()).uhi == 4);
    assert(facts.lookup(y.id()).uhi == 4);
  }
  // Constant signed queries still meet the path's fact: an inconsistent
  // fact means no range, rather than a proof using the constant alone.
  {
    Term x = t.symbol("constant_fact_x", word), five = t.bv(5, 32);
    Term cmp = t.slt(x, five);
    bool inconsistent = false, broad = false;
    auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
      if (v == x) {
        uint64_t hi = broad ? 100 : 3;
        return Terms::Bounds{0, hi, 0, int64_t(hi)};
      }
      if (v == five && inconsistent) return Terms::Bounds{0, 0xffffffffu, -10, -1};
      return std::nullopt;
    };
    assert(t.decide(cmp, known) == 1);
    inconsistent = true;
    assert(t.decide(cmp, known) == -1);
    broad = true;
    bool bounded = false;
    t.narrow(cmp, true, known, [&](const Term &v, const Terms::Bounds &) {
      bounded |= v == x;
    });
    assert(!bounded); // srange's empty constant result leaves its signed bounds full
  }
  // A constant queried between two comparisons must keep its scratch entry:
  // the next walk can have no budget left but already know both operands.
  {
    Term sum = t.symbol("constant_budget_0", word);
    for (unsigned i = 1; i <= 400; ++i)
      sum = t.add(sum, t.symbol("constant_budget_" + std::to_string(i), word));
    Term five = t.bv(5, 32);
    Term first = t.slt(sum, five);
    Term second = t.slt(t.add(sum, five), t.bv(9, 32));
    auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
      if (v == sum) return Terms::Bounds{0, 0xffffffffu, -3, 3};
      return std::nullopt;
    };
    assert(t.decide(t.land(first, second), known) == 1);
  }
  // given() must see arithmetic users of path bounds even when there
  // are no comparisons below the arithmetic term.
  for (unsigned bits : {8u, 32u, 64u}) {
    Term x = t.symbol("arithmetic_" + std::to_string(bits), (*solver)->mkBVSort(bits));
    Term zero = t.bv(0, bits), three = t.bv(3, bits);
    Term positive = t.sle(zero, x), small = t.ult(x, three);
    assert(t.given(t.sdiv(x, three), positive, true) == t.udiv(x, three));
    assert(t.given(t.srem(x, three), positive, true) == t.urem(x, three));
    assert(t.given(t.ashr(x, three), positive, true) == t.lshr(x, three));
    assert(t.given(t.udiv(x, three), small, true) == zero);
    assert(t.given(t.urem(x, three), small, true) == x);
    Term mod = t.urem(x, t.bv(5, bits));
    assert(t.extract(mod, bits - 1, 3) == t.bv(0, bits - 3));
    assert(!t.constant(t.extract(mod, bits - 1, 2)));

    // The unsigned hull of [-5,5] loses both endpoints. Translating
    // across the signed boundary, in contrast, must leave it open.
    for (int offset : {-1, 1, 127}) {
      Term shifted = t.add(x, t.bv(offset, bits));
      llvm::DenseMap<const void *, Terms::Bounds> facts;
      auto lookup = [&](const Term &v) -> std::optional<Terms::Bounds> {
        if (auto it = facts.find(v.id()); it != facts.end())
          return it->second;
        return std::nullopt;
      };
      for (Term c : {t.sle(t.bv(-5, bits), shifted), t.sle(shifted, t.bv(5, bits))})
        t.narrow(c, true, lookup, [&](const Term &v, const Terms::Bounds &b) {
          facts[v.id()] = b;
        });
      if (bits == 8 && offset == 127) {
        assert(!lookup(x) || (lookup(x)->slo == -128 && lookup(x)->shi == 127));
      } else {
        assert(lookup(x) && lookup(x)->slo == -5 - offset && lookup(x)->shi == 5 - offset);
      }
    }
  }
  // Translate unsigned bounds, including runs crossing either boundary.
  {
    Term x = t.symbol("translated", byte);
    auto check = [&](Term cond, unsigned lo, unsigned hi, int slo, int shi) {
      std::optional<Terms::Bounds> got;
      t.narrow(cond, true, {}, [&](const Term &v, const Terms::Bounds &b) {
        if (v == x)
          got = b;
      });
      assert(got && got->ulo == lo && got->uhi == hi && got->slo == slo && got->shi == shi);
    };
    check(t.ule(t.sub(x, t.bv(50, 8)), t.bv(10, 8)), 50, 60, 50, 60);
    check(t.ult(t.add(x, t.bv(3, 8)), t.bv(7, 8)), 0, 255, -3, 3);
    check(t.ult(t.sub(x, t.bv(126, 8)), t.bv(5, 8)), 126, 130, -128, 127);
    Term a = t.zext(x, 24), b = t.zext(t.symbol("residue", byte), 24);
    auto multiple = [&](Term v, unsigned k) { return t.mul(v, t.bv(k, 32)); };
    Term six = multiple(a, 6), nine = multiple(b, 9);
    assert(t.decide(t.eq(six, t.add(nine, t.bv(1, 32))), {}) == 0);
    assert(t.decide(t.eq(six, t.add(nine, t.bv(3, 32))), {}) == -1);
    // The same incongruent indices should preserve a load used in a guard.
    Term bytes = t.symbol("residue_bytes", (*solver)->mkArraySort(word, byte));
    Term written = t.store(bytes, t.add(nine, t.bv(1, 32)), t.bv(0, 8));
    Term read = t.select(written, six);
    assert(t.assuming(read, {}) == read);
  }
  // Repeated root queries have identical fresh-query budgets. Facts (including
  // absent facts) are fetched once per version, and a set inside narrow must
  // invalidate both kinds of cached answer before the next literal.
  {
    Term x = t.symbol("reuse_x", word), y = t.symbol("reuse_y", word);
    Term expr = t.add(x, y), cond = t.ule(expr, t.bv(100, 32));
    Terms::NarrowMemo memo;
    uint64_t version = 1;
    unsigned reads = 0;
    llvm::DenseMap<const void *, unsigned> calls;
    llvm::DenseMap<const void *, Terms::Bounds> facts;
    auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
      ++reads;
      assert(++calls[v.id()] == 1);
      auto it = facts.find(v.id());
      return it == facts.end() ? std::nullopt : std::optional<Terms::Bounds>(it->second);
    };
    auto query = [&] {
      t.narrow(cond, true, known, [&](const Term &, const Terms::Bounds &) {},
               &memo, [&] { return version; });
    };
    query();
    unsigned first = reads;
    uint64_t clears = t.scratchClears;
    assert(first > 0);
    query();
    assert(reads == first && t.scratchClears == clears);
    // A new root with shared operands can also reuse this generation.
    Term sibling = t.ule(t.sub(x, y), t.bv(200, 32));
    t.narrow(sibling, true, known, [&](const Term &, const Terms::Bounds &) {},
             &memo, [&] { return version; });
    assert(t.scratchClears == clears);
    first = reads;
    // An intervening query replaces scratch even when it leaves the facts
    // version alone. The cached answer must invalidate that generation.
    t.decide(cond, {});
    clears = t.scratchClears;
    query();
    assert(reads == first && t.scratchClears > clears);
    facts[x.id()] = Terms::Bounds{0, 10, 0, 10};
    ++version;
    calls.clear();
    query();
    assert(reads > first);
    first = reads;
    facts.clear();
    ++version;
    calls.clear();
    query();
    assert(reads > first);
    // Global symbol bounds are independent of the path-facts version.
    first = reads;
    t.bound(y, 8);
    calls.clear();
    query();
    assert(reads > first);
    // Same root after a mutation inside set must see the new version.
    Term pair = t.land(t.ule(x, t.bv(10, 32)), t.ule(x, t.bv(5, 32)));
    t.narrow(pair, true, known, [&](const Term &v, const Terms::Bounds &b) {
      facts[v.id()] = b;
      ++version;
      calls.clear();
    }, &memo, [&] { return version; });
    assert(facts.lookup(x.id()).uhi == 5);
    // Reusing a completed answer past the operand budgets agrees with a
    // fresh query, including when another root was queried in between.
    Term deep = x;
    for (unsigned i = 0; i < 400; ++i)
      deep = t.add(deep, t.symbol("reuse_deep_" + std::to_string(i), word));
    Term limit = t.ule(deep, t.bv(1000, 32));
    auto plain = [&](const Term &v) -> std::optional<Terms::Bounds> {
      auto it = facts.find(v.id());
      return it == facts.end() ? std::nullopt : std::optional<Terms::Bounds>(it->second);
    };
    auto ignore = [&](const Term &, const Terms::Bounds &) {};
    memo.results.clear();
    t.narrow(limit, true, plain, ignore, &memo, [&] { return version; });
    auto expected = memo.results;
    t.narrow(cond, true, plain, ignore, &memo, [&] { return version; });
    t.narrow(limit, true, plain, ignore, &memo, [&] { return version; });
    Terms::NarrowMemo fresh;
    t.narrow(limit, true, plain, ignore, &fresh, [&] { return version; });
    for (auto &[id, b] : expected)
      assert(memo.results.lookup(id) == b && fresh.results.lookup(id) == b);
  }
  t.setReadRanges(true);
  // Reads keep the hull of all possible stores and the base, including
  // both sign halves. Path-local index bounds may exclude a bad store,
  // but cannot become a global range for this read.
  auto arrays = (*solver)->mkArraySort(word, word);
  Term ri = t.symbol("read_index", word);
  Term table = t.store(t.constArray(word, t.bv(-6, 32)), t.bv(1, 32), t.bv(6, 32));
  Term value = t.select(table, ri);
  assert(t.decide(t.smulo(value, t.bv(65025, 32)), {}) == 0);
  table = t.store(table, t.bv(9, 32), t.bv(40000, 32));
  value = t.select(table, ri);
  auto first = [&](const Term &x) -> std::optional<Terms::Bounds> {
    return x == ri ? std::optional<Terms::Bounds>({0, 5, 0, 5}) : std::nullopt;
  };
  Term overflow = t.smulo(value, t.bv(65025, 32));
  assert(t.decide(overflow, {}) == -1);
  assert(t.decide(overflow, first) == 0);
  assert(t.decide(overflow, {}) == -1);
  Term unknown = t.symbol("unknown_array", arrays);
  Term partial = t.store(unknown, t.bv(1, 32), t.bv(6, 32));
  assert(t.decide(t.smulo(t.select(partial, ri), t.bv(65025, 32)), {}) == -1);
  Term choice = t.symbol("array_choice", (*solver)->mkBoolSort());
  Term joined = t.ite(choice, table, partial);
  assert(t.decide(t.smulo(t.select(joined, ri), t.bv(65025, 32)), first) == -1);
  // A matching symbolic write hides an otherwise unknown base.
  Term matched = t.store(unknown, ri, t.bv(6, 32));
  assert(t.decide(t.smulo(t.select(matched, ri), t.bv(65025, 32)), {}) == 0);
  // Include both array arms and every possibly aliasing symbolic write.
  Term other = t.store(t.constArray(word, t.bv(7, 32)), t.bv(2, 32), t.bv(8, 32));
  joined = t.ite(choice, table, other);
  assert(t.decide(t.smulo(t.select(joined, ri), t.bv(65025, 32)), first) == 0);
  Term writeIndex = t.symbol("write_index", word);
  Term aliased = t.store(other, writeIndex, t.bv(40000, 32));
  assert(t.decide(t.smulo(t.select(aliased, ri), t.bv(65025, 32)), first) == -1);
  // Unsigned bounds use the same read values, with no signed reinterpretation.
  auto r = t.range(t.select(other, ri));
  assert(r && r->lo == 7 && r->hi == 8);

  // Each traversal of a store chain asks for the read index once. The
  // outer read suspends until the nested read has a range. Both a signed
  // decision and its unsigned meet must reuse the selection under these
  // facts, even when the base is unknown.
  {
    Term outerIndex = t.symbol("outer_index", word);
    Term nested = t.select(t.store(t.constArray(word, t.bv(3, 32)), t.bv(1, 32),
                                   t.select(other, ri)), outerIndex);
    unsigned innerReads = 0, outerReads = 0;
    auto counts = [&](const Term &x) -> std::optional<Terms::Bounds> {
      innerReads += x == ri;
      outerReads += x == outerIndex;
      return std::nullopt;
    };
    auto hull = t.range(nested, counts);
    assert(hull && hull->lo == 3 && hull->hi == 8);
    assert(innerReads == 1 && outerReads == 1);
    innerReads = outerReads = 0;
    assert(t.decide(t.smulo(nested, t.bv(300000000, 32)), counts) == -1);
    assert(innerReads == 1 && outerReads == 1);
    // Both operands schedule the same suspended read. Its second visit
    // must use the completed range without consuming another read frame.
    Term square = t.mul(nested, nested);
    innerReads = outerReads = 0;
    hull = t.range(square, counts);
    assert(hull && hull->lo == 9 && hull->hi == 64);
    assert(innerReads == 1 && outerReads == 1);
    innerReads = outerReads = 0;
    assert(t.decide(t.smulo(square, t.bv(40000000, 32)), counts) == -1);
    assert(innerReads == 1 && outerReads == 1);
    innerReads = 0;
    assert(!t.range(t.select(partial, ri), counts));
    assert(innerReads == 1);
  }

  // Byte-array indices may contain a 32-bit object id above a 64-bit
  // offset. Stride residues distinguish byte positions; matching low
  // words alone must never hide an unknown array's other object.
  auto wideIndex = (*solver)->mkBVSort(96);
  auto wideArrays = (*solver)->mkArraySort(wideIndex, word);
  Term offset = t.mul(t.zext(ri, 32), t.bv(4, 64));
  Term wideTable = t.store(t.constArray(wideIndex, t.bv(0, 32)),
                          t.bv(llvm::APInt(96, 1).shl(64)), t.bv(40000, 32));
  Term wideRead = t.concat(t.bv(1, 32), t.add(offset, t.bv(1, 64)));
  assert(t.decide(t.smulo(t.select(wideTable, wideRead), t.bv(65025, 32)), first) == 0);
  Term wideUnknown = t.symbol("wide_unknown", wideArrays);
  wideTable = t.store(wideUnknown, t.concat(t.bv(1, 32), t.bv(0, 64)), t.bv(6, 32));
  wideRead = t.concat(t.bv(2, 32), t.bv(0, 64));
  assert(t.decide(t.smulo(t.select(wideTable, wideRead), t.bv(65025, 32)), {}) == -1);

  // A modular product's range must not discharge its overflow check.
  // Multiplication by INT_MIN wraps into {0, INT_MIN}, but inputs other
  // than zero and one can still overflow. Check the solver agrees.
  Term minimum = t.bv(llvm::APInt::getSignedMinValue(32));
  Term minOverflow = t.smulo(t.select(other, ri), minimum);
  // Both possible reads (7 and 8) are outside the safe interval [0, 1].
  assert(t.decide(minOverflow, {}) == 1);
  assert((*solver)->checkSatAssuming({t.solverTerm(minOverflow)}) == camada::CheckResult::SAT);
  auto zeroOne = [&](const Term &x) -> std::optional<Terms::Bounds> {
    return x == ri ? std::optional<Terms::Bounds>({0, 1, 0, 1}) : std::nullopt;
  };
  assert(t.decide(t.smulo(ri, minimum), zeroOne) == 0);
  assert(t.decide(t.smulo(minimum, ri), zeroOne) == 0);

  // Identical read bounds can see a different store when its symbolic
  // index acquires a new path fact. Changing only the read's bounds also
  // separates two selections from the same constant store chain.
  {
    Term j = t.symbol("store_index", word);
    Term write = t.store(t.constArray(word, t.bv(1, 32)), j, t.bv(20, 32));
    Term read = t.select(write, ri);
    auto at = [&](Term value, unsigned i, unsigned k) {
      auto r = t.range(value, [&](Term x) -> std::optional<Terms::Bounds> {
        if (x != ri && x != j)
          return {};
        unsigned n = x == ri ? i : k;
        return Terms::Bounds{n, n, n, n};
      });
      assert(r && r->lo == r->hi);
      return r->lo;
    };
    assert(at(read, 1, 2) == 1);
    assert(at(read, 1, 1) == 20);
    assert(at(value, 1, 0) == 6);
    assert(at(value, 9, 0) == 40000);
    assert(at(value, 1, 0) == 6);
  }

  // Cached read hulls cannot change queries outside summary verification.
  t.setReadRanges(false);
  assert(!t.range(t.select(other, ri)));
  t.setReadRanges(true);
  assert(t.range(t.select(other, ri)));

}
