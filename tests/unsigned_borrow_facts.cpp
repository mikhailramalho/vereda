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
  // Recursive decisions share one work budget, including the borrow bridge.
  auto sort = (*solver)->mkBVSort(32);
  Term chain = t.boolean(true);
  std::vector<Term> comparisons;
  for (unsigned i = 0; i < 200; ++i) {
    auto u = t.symbol("budget_u" + std::to_string(i), sort);
    auto v = t.symbol("budget_v" + std::to_string(i), sort);
    comparisons.push_back(t.ult(u, v));
    comparisons.push_back(t.ule(v, u));
    chain = t.land(t.usubo(u, v), chain);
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
