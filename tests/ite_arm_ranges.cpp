// The range of an ite whose condition compares an arm, or the arm's
// negation, with a constant: the arms are met with the condition. Every
// value of many small terms, with and without a path's facts, lies in the
// range found, and what a path's facts gave is gone with the query.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <functional>
#include <optional>
#include <random>
#include <string>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto is = [](std::optional<Terms::Range> r, uint64_t lo, uint64_t hi) {
    return r && r->lo == lo && r->hi == hi;
  };
  auto magnitude = [&](const Term &v) {
    Term zero = t.bv(0, v.width());
    return t.ite(t.slt(v, zero), t.sub(zero, v), v);
  };

  // The absolute value of a word sign-extended, as a printf width is read.
  Term word = t.symbol("word", (*solver)->mkBVSort(32)), wide = t.sext(word, 32);
  auto nine = [&](const Term &x) {
    return x == word ? std::optional<Terms::Bounds>({0, UINT32_MAX, -9, 9}) : std::nullopt;
  };
  Term width = magnitude(wide), precision = t.ite(t.sge(wide, t.bv(0, 64)), wide, t.bv(1, 64));
  assert(is(t.range(width, nine), 0, 9));
  assert(is(t.range(precision, nine), 0, 9));
  assert(is(t.range(width), 0, uint64_t(1) << 31));
  assert(is(t.range(precision), 0, INT32_MAX));
  // At full width the least value is its own negation.
  assert(is(t.range(magnitude(word)), 0, uint64_t(1) << 31));
  Term least = t.symbol("least", (*solver)->mkBVSort(64));
  assert(is(t.range(magnitude(least)), 0, uint64_t(1) << 63));
  // One side of a conjunction, as when ites that share an arm are merged.
  Term some = t.symbol("some", (*solver)->mkBoolSort());
  assert(is(t.range(t.ite(t.land(some, t.ult(word, t.bv(8, 32))), word, t.bv(1, 32))), 0, 7));
  assert(!t.range(t.ite(t.lor(some, t.ult(word, t.bv(8, 32))), word, t.bv(1, 32))));
  // An unsigned minimum; a condition on another term says nothing.
  assert(is(t.range(t.ite(t.ult(word, t.bv(8, 32)), word, t.bv(8, 32))), 0, 8));
  Term other = t.symbol("other", (*solver)->mkBVSort(32));
  assert(!t.range(t.ite(t.ult(other, t.bv(8, 32)), word, t.bv(8, 32))));

  // Brute force: random nests of ites over two 4-bit values. The same
  // choices over constants fold to the term's value.
  constexpr unsigned W = 4, N = 1 << W;
  Term x = t.symbol("x", (*solver)->mkBVSort(W)), y = t.symbol("y", (*solver)->mkBVSort(W));
  std::mt19937 rng;
  auto pick = [&](unsigned n) { return unsigned(rng() % n); };
  std::function<Term(unsigned, const Term &, const Term &)> build =
      [&](unsigned depth, const Term &a, const Term &b) -> Term {
    if (!depth)
      return pick(3) ? a : b;
    Term v = build(depth - 1, a, b), k = t.bv(pick(N), W);
    Term u = pick(5) ? v : build(depth - 1, a, b); // the term compared
    bool left = pick(2);
    auto test = [&](const Term &p, const Term &q) {
      Term r;
      switch (pick(4)) {
      case 0: r = t.slt(p, q); break;
      case 1: r = t.sle(p, q); break;
      case 2: r = t.ult(p, q); break;
      default: r = t.ule(p, q); break;
      }
      return pick(2) ? t.lnot(r) : r;
    };
    Term c = test(left ? k : u, left ? u : k);
    if (unsigned both = pick(4); both < 2) {
      Term d = test(v, t.bv(pick(N), W));
      c = both ? t.land(c, d) : t.lor(c, d);
    }
    auto arm = [&] {
      Term zero = t.bv(0, W);
      switch (pick(4)) {
      case 0: return t.sub(zero, v);
      case 1: return t.bv(pick(N), W);
      default: return v;
      }
    };
    Term yes = arm(), no = arm();
    unsigned how = pick(4);
    if (depth == 1 && how < 2) { // extended arms, cut back so that nests go on
      auto extend = [&](const Term &e) { return how ? t.sext(e, 3) : t.zext(e, 3); };
      Term zero = t.bv(0, W + 3), e = extend(v);
      Term r = t.ite(c, pick(2) ? t.sub(zero, e) : e, pick(2) ? t.sub(zero, e) : e);
      return t.extract(r, W - 1, 0);
    }
    return t.ite(c, yes, no);
  };
  auto top = [&](const Term &a, const Term &b, unsigned depth) {
    Term v = build(depth, a, b), zero = t.bv(0, W + 3);
    unsigned how = pick(3);
    if (!how)
      return v;
    Term e = how == 1 ? t.sext(v, 3) : t.zext(v, 3), k = t.bv(pick(N), W);
    Term c = pick(2) ? t.slt(v, k) : t.ult(v, k);
    bool flip = pick(2);
    return t.ite(c, flip ? t.sub(zero, e) : e, flip ? e : t.sub(zero, e));
  };
  unsigned found = 0, narrower = 0;
  for (unsigned seed = 0; seed < 4000; ++seed) {
    auto make = [&](const Term &a, const Term &b) {
      rng.seed(seed);
      return top(a, b, 1 + seed % 3);
    };
    Term e = make(x, y);
    // Facts about x: a signed interval and an unsigned one.
    int slo = int(pick(N)) - 8, shi = slo + int(pick(8 - slo));
    unsigned ulo = pick(N), uhi = ulo + pick(N - ulo);
    if (seed % 2)
      ulo = 0, uhi = N - 1;
    Terms::Bounds fact{ulo, uhi, slo, shi};
    auto known = [&](const Term &v) {
      return v == x ? std::optional<Terms::Bounds>(fact) : std::nullopt;
    };
    auto before = t.range(e), under = t.range(e, known), after = t.range(e);
    assert(before == after);
    found += before.has_value();
    narrower += under && under != before;
    auto in = [](const Terms::Range &r, uint64_t v) {
      return v >= r.lo && v <= r.hi && (r.stride ? (v - r.lo) % r.stride == 0 : v == r.lo);
    };
    for (unsigned i = 0; i < N; ++i)
      for (unsigned j = 0; j < N; ++j) {
        const llvm::APInt *v = t.constant(make(t.bv(i, W), t.bv(j, W)));
        assert(v);
        int s = i < N / 2 ? int(i) : int(i) - int(N);
        assert(!before || in(*before, v->getZExtValue()));
        if (i >= ulo && i <= uhi && s >= slo && s <= shi)
          assert(!under || in(*under, v->getZExtValue()));
      }
  }
  assert(found > 1000 && narrower > 200);
}
