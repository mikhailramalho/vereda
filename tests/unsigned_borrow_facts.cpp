// Scoped pair facts for comparisons and overflow checks.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/DataLayout.h>
#include <cassert>
#include <algorithm>
#include <vector>

using vereda::encode::Encoder;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::DataLayout dl("e-p:64:64");
  vereda::memory::Memory memory(t, dl);
  Encoder enc(t, memory);
  for (unsigned width : {1u, 8u, 32u, 64u, 128u}) {
    auto sort = (*solver)->mkBVSort(width);
    auto u = t.symbol("u" + std::to_string(width), sort);
    auto v = t.symbol("v" + std::to_string(width), sort);
    auto other = t.symbol("other" + std::to_string(width), sort);
    auto borrow = t.usubo(u, v);
    enc.facts = {};
    assert(enc.assuming(borrow) == borrow);
    auto parent = enc.facts;
    for (Term safe : {t.ule(v, u), t.uge(u, v), t.lnot(t.ult(u, v))}) {
      enc.facts = parent;
      enc.learn(safe, enc.facts);
      assert(t.isFalse(enc.assuming(borrow)));
    }
    enc.facts = parent;
    enc.learn(t.ult(u, v), enc.facts);
    assert(t.isTrue(enc.assuming(borrow)));
    enc.facts = parent;
    assert(enc.assuming(borrow) == borrow);
    enc.learn(t.sle(v, u), enc.facts);
    assert(enc.assuming(borrow) == borrow);
    enc.facts = parent;
    enc.learn(t.ule(other, u), enc.facts);
    assert(enc.assuming(borrow) == borrow);
    enc.facts = parent;
    enc.learn(t.ule(v, u), enc.facts);
    assert(enc.assuming(t.ssubo(u, v)) == t.ssubo(u, v));
    enc.facts = parent;
    assert(enc.assuming(borrow) == borrow);
    assert(t.decide(borrow, {}) == -1);
    auto carry = t.uaddo(u, v);
    for (Term safe : {t.ule(u, t.bvnot(v)), t.ult(u, t.bvnot(v)),
                      t.ule(v, t.bvnot(u)), t.ult(v, t.bvnot(u)),
                      t.eq(u, t.bvnot(v))}) {
      enc.facts = {};
      enc.learn(safe, enc.facts);
      assert(t.isFalse(enc.assuming(carry)));
    }
    enc.facts = {};
    enc.learn(t.ult(t.bvnot(v), u), enc.facts);
    assert(t.isTrue(enc.assuming(carry)));
    enc.facts = {};
    enc.learn(t.ule(u, t.bvnot(other)), enc.facts);
    assert(enc.assuming(carry) == carry);
  }
  // Exhaust every pair of order facts, including repetitions (a single
  // fact), in both polarities. Use concrete arithmetic as the oracle.
  auto small = (*solver)->mkBVSort(3);
  Term a = t.symbol("relation_a", small), b = t.symbol("relation_b", small);
  std::vector<Term> orders{t.ult(a, b), t.ule(a, b), t.ult(b, a), t.ule(b, a),
                           t.slt(a, b), t.sle(a, b), t.slt(b, a), t.sle(b, a),
                           t.eq(a, b), t.usubo(a, b), t.usubo(b, a)};
  auto queries = orders;
  queries.insert(queries.end(), {t.ssubo(a, b), t.ssubo(b, a), t.saddo(a, b)});
  std::vector<uint64_t> models(queries.size());
  for (int x = 0; x < 8; ++x)
    for (int y = 0; y < 8; ++y) {
      int sx = x < 4 ? x : x - 8, sy = y < 4 ? y : y - 8;
      auto overflow = [](int z) { return z < -4 || z > 3; };
      bool values[] = {x < y, x <= y, y < x, y <= x,
                       sx < sy, sx <= sy, sy < sx, sy <= sx,
                       x == y, x < y, y < x,
                       overflow(sx - sy), overflow(sy - sx), overflow(sx + sy)};
      assert(std::size(values) == queries.size());
      for (unsigned q = 0; q < queries.size(); ++q)
        if (values[q])
          models[q] |= uint64_t{1} << (8 * x + y);
    }
  for (unsigned f = 0; f < orders.size(); ++f)
    for (unsigned g = f; g < orders.size(); ++g)
      for (bool first : {false, true})
        for (bool second : {false, true}) {
          uint64_t path = (first ? models[f] : ~models[f]) &
                          (second ? models[g] : ~models[g]);
          if (!path)
            continue;
          auto truth = [&](const Term &x) {
            return x == orders[f] ? int(first) : x == orders[g] ? int(second) : -1;
          };
          for (unsigned q = 0; q < queries.size(); ++q) {
            uint64_t yes = path & models[q];
            int expected = !yes ? 0 : yes == path ? 1 : -1;
            assert(t.decide(queries[q], {}, truth) == expected);
          }
        }
  enc.facts = {};
  enc.learn(t.ult(a, b), enc.facts);
  assert(t.isTrue(enc.assuming(t.ule(a, b))));
  assert(t.isFalse(enc.assuming(t.usubo(b, a))));
  enc.facts = {};
  assert(enc.assuming(t.ule(a, b)) == t.ule(a, b));
  // Exhaust concrete assignments independently of the term builder, including
  // equality at the largest non-wrapping sum and ambiguous strict boundaries.
  for (unsigned width : {1u, 2u, 3u, 4u}) {
    auto sort = (*solver)->mkBVSort(width);
    Term x = t.symbol("carry_x" + std::to_string(width), sort);
    Term y = t.symbol("carry_y" + std::to_string(width), sort);
    std::vector<Term> facts{t.ule(x, t.bvnot(y)), t.ult(t.bvnot(y), x),
                            t.ule(y, t.bvnot(x)), t.ult(t.bvnot(x), y),
                            t.ult(x, t.bvnot(y)), t.ule(t.bvnot(y), x),
                            t.ult(y, t.bvnot(x)), t.ule(t.bvnot(x), y),
                            t.eq(x, t.bvnot(y))};
    unsigned max = (1u << width) - 1;
    for (unsigned f = 0; f < facts.size(); ++f)
      for (bool polarity : {false, true}) {
        bool yes = false, no = false;
        for (unsigned a = 0; a <= max; ++a)
          for (unsigned b = 0; b <= max; ++b) {
            bool values[] = {a <= (max ^ b), (max ^ b) < a,
                             b <= (max ^ a), (max ^ a) < b,
                             a < (max ^ b), (max ^ b) <= a,
                             b < (max ^ a), (max ^ a) <= b,
                             a == (max ^ b)};
            if (values[f] == polarity) {
              yes |= a + b > max;
              no |= a + b <= max;
            }
          }
        auto truth = [&](const Term &q) { return q == facts[f] ? int(polarity) : -1; };
        int answer = t.decide(t.uaddo(x, y), {}, truth);
        assert(answer == (yes && no ? -1 : int(yes)));
        enc.facts = {};
        enc.learn(polarity ? facts[f] : t.lnot(facts[f]), enc.facts);
        auto result = enc.assuming(t.uaddo(x, y));
        assert(t.isTrue(result) == (yes && !no));
        assert(t.isFalse(result) == (no && !yes));
        enc.facts = {};
        assert(enc.assuming(t.uaddo(x, y)) == t.uaddo(x, y));
      }
    assert(t.decide(t.uaddo(x, y), {}) == -1);
    auto signedTruth = [&](const Term &q) { return q == t.sle(x, t.bvnot(y)) ? 1 : -1; };
    assert(t.decide(t.uaddo(x, y), {}, signedTruth) == -1);
  }
  // Recursive decisions share one work budget, including both bridges.
  auto sort = (*solver)->mkBVSort(32);
  for (bool carry : {false, true}) {
    Term chain = t.boolean(true);
    std::vector<Term> comparisons;
    for (unsigned i = 0; i < 200; ++i) {
      auto u = t.symbol("budget_u" + std::to_string(i), sort);
      auto v = t.symbol("budget_v" + std::to_string(i), sort);
      comparisons.push_back(carry ? t.ult(t.bvnot(v), u) : t.ult(u, v));
      comparisons.push_back(carry ? t.ule(u, t.bvnot(v)) : t.ule(v, u));
      chain = t.land(carry ? t.uaddo(u, v) : t.usubo(u, v), chain);
    }
    unsigned calls = 0, comparisonCalls = 0;
    auto unknown = [&](const Term &x) {
      ++calls;
      if (std::find(comparisons.begin(), comparisons.end(), x) != comparisons.end())
        ++comparisonCalls;
      return -1;
    };
    assert(t.decide(chain, {}, unknown) == -1);
    assert(comparisonCalls > 0);
    assert(calls <= 64);
  }
}
