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
  // Neither endpoint comparison exists. Deduce the signs agree without
  // interning comparisons just to look them up in the path facts.
  {
    auto sort = (*solver)->mkBVSort(32);
    auto a = t.symbol("start", sort), b = t.symbol("mid", sort), c = t.symbol("end", sort);
    for (Term fact : {t.ult(a, b), t.ule(b, c), t.slt(a, b), t.sle(b, c)})
      enc.learn(fact, enc.facts);
    auto overflow = t.ssubo(a, c);
    auto count = t.retainedCount();
    assert(t.isFalse(enc.assuming(overflow)));
    assert(t.retainedCount() <= count);
  }
  // An identity-only callback has no order graph. A known equality
  // discharges the query without visiting any other order or creating it.
  {
    auto sort = (*solver)->mkBVSort(32);
    auto a = t.symbol("raw_a", sort), b = t.symbol("raw_b", sort);
    auto eq = t.eq(a, b), lt = t.ult(a, b);
    unsigned calls = 0;
    auto count = t.retainedCount();
    assert(t.decide(lt, {}, [&](const Term &x) {
      ++calls;
      return x == eq ? 1 : -1;
    }) == 0);
    assert(calls == 2 && t.retainedCount() <= count);
  }
  for (unsigned width : {1u, 8u, 32u, 64u, 128u}) {
    auto sort = (*solver)->mkBVSort(width);
    auto u = t.symbol("u" + std::to_string(width), sort);
    auto v = t.symbol("v" + std::to_string(width), sort);
    auto other = t.symbol("other" + std::to_string(width), sort);
    auto borrow = t.usubo(u, v);
    enc.facts = {};
    assert(enc.assuming(borrow) == borrow);
    auto parent = enc.facts;
    Term carry = t.uaddo(u, v);
    for (Term safe : {t.ule(u, t.bvnot(v)), t.ult(v, t.bvnot(u)),
                      t.eq(t.bvnot(u), v), t.lnot(t.ult(t.bvnot(v), u))}) {
      enc.facts = parent;
      enc.learn(safe, enc.facts);
      assert(t.isFalse(enc.assuming(carry)));
    }
    enc.facts = parent;
    enc.learn(t.ult(t.bvnot(u), v), enc.facts);
    assert(t.isTrue(enc.assuming(carry)));
    enc.facts = parent;
    assert(enc.assuming(carry) == carry);
    enc.learn(t.ule(t.bvnot(v), u), enc.facts);
    assert(enc.assuming(carry) == carry);
    enc.facts = parent;
    enc.learn(t.sle(u, t.bvnot(v)), enc.facts);
    assert(enc.assuming(carry) == carry);
    enc.facts = parent;
    enc.learn(t.ule(u, t.bvnot(other)), enc.facts);
    assert(enc.assuming(carry) == carry);
    enc.facts = parent;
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
    enc.facts = {};
    enc.learn(t.ule(v, other), enc.facts);
    auto prefix = enc.facts;
    assert(enc.assuming(borrow) == borrow);
    enc.learn(t.ule(other, u), enc.facts);
    assert(t.isFalse(enc.assuming(borrow)));
    // The opposite branch removes the premise that closed the chain.
    enc.facts = prefix;
    enc.learn(t.lnot(t.ule(other, u)), enc.facts);
    assert(enc.assuming(borrow) == borrow);
    enc.facts = parent;
    assert(enc.assuming(borrow) == borrow);
  }
  // Exhaust every pair of order facts, including repetitions (a single
  // fact), in both polarities. Use concrete arithmetic as the oracle.
  auto small = (*solver)->mkBVSort(3);
  Term a = t.symbol("relation_a", small), b = t.symbol("relation_b", small);
  // Each complemented comparison partitions the 64 assignments into
  // sums below, equal to, or above 7. Test all pairs and polarities.
  std::vector<Term> guards;
  for (auto [u, v] : {std::pair(a, b), std::pair(b, a)}) {
    Term limit = t.bvnot(v);
    guards.insert(guards.end(), {t.ult(u, limit), t.ule(u, limit), t.eq(u, limit),
                                 t.ule(limit, u), t.ult(limit, u)});
  }
  std::vector<uint64_t> guardModels(guards.size());
  uint64_t carries = 0;
  for (unsigned x = 0; x < 8; ++x)
    for (unsigned y = 0; y < 8; ++y) {
      auto bit = uint64_t{1} << (8 * x + y);
      if (x + y > 7)
        carries |= bit;
      bool values[] = {x < 7 - y, x <= 7 - y, x == 7 - y, 7 - y <= x, 7 - y < x};
      for (unsigned q = 0; q < guards.size(); ++q)
        if (values[q % std::size(values)])
          guardModels[q] |= bit;
    }
  for (unsigned i = 0; i < guards.size(); ++i)
    for (unsigned j = i; j < guards.size(); ++j)
      for (bool first : {false, true})
        for (bool second : {false, true}) {
          uint64_t path = (first ? guardModels[i] : ~guardModels[i]) &
                          (second ? guardModels[j] : ~guardModels[j]);
          if (!path)
            continue;
          auto truth = [&](const Term &x) {
            return x == guards[i] ? int(first) : x == guards[j] ? int(second) : -1;
          };
          uint64_t yes = path & carries;
          assert(t.decide(t.uaddo(a, b), {}, truth) == (!yes ? 0 : yes == path ? 1 : -1));
        }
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
          enc.facts = {};
          enc.learn(first ? orders[f] : t.lnot(orders[f]), enc.facts);
          enc.learn(second ? orders[g] : t.lnot(orders[g]), enc.facts);
          for (unsigned q = 0; q < queries.size(); ++q) {
            uint64_t yes = path & models[q];
            int expected = !yes ? 0 : yes == path ? 1 : -1;
            assert(t.decide(queries[q], {}, truth) == expected);
            Term result = enc.assuming(queries[q]);
            assert((t.isTrue(result) ? 1 : t.isFalse(result) ? 0 : -1) == expected);
          }
        }
  enc.facts = {};
  enc.learn(t.ult(a, b), enc.facts);
  assert(t.isTrue(enc.assuming(t.ule(a, b))));
  assert(t.isFalse(enc.assuming(t.usubo(b, a))));
  enc.facts = {};
  assert(enc.assuming(t.ule(a, b)) == t.ule(a, b));
  // Three-leaf oracle: all 64 valuations of two-bit leaves and every pair
  // of order facts in both polarities. Every graph answer must be entailed.
  auto tiny = (*solver)->mkBVSort(2);
  Term leaves[] = {t.symbol("triple_a", tiny), t.symbol("triple_b", tiny),
                   t.symbol("triple_c", tiny)};
  std::vector<Term> triple;
  std::vector<uint64_t> tripleModels;
  for (unsigned i = 0; i < 3; ++i)
    for (unsigned j = 0; j < 3; ++j) {
      if (i == j) continue;
      Term x = leaves[i], y = leaves[j];
      for (unsigned op = 0; op < 6; ++op) {
        Term q[] = {t.ult(x, y), t.ule(x, y), t.slt(x, y), t.sle(x, y),
                    t.eq(x, y), t.usubo(x, y)};
        triple.push_back(q[op]);
        uint64_t model = 0;
        for (unsigned assignment = 0; assignment < 64; ++assignment) {
          int u = (assignment >> (2 * i)) & 3;
          int v = (assignment >> (2 * j)) & 3;
          int su = u < 2 ? u : u - 4, sv = v < 2 ? v : v - 4;
          bool value[] = {u < v, u <= v, su < sv, su <= sv, u == v, u < v};
          if (value[op]) model |= uint64_t{1} << assignment;
        }
        tripleModels.push_back(model);
      }
    }
  for (unsigned f = 0; f < triple.size(); ++f)
    for (unsigned g = f; g < triple.size(); ++g)
      for (bool first : {false, true})
        for (bool second : {false, true}) {
          if (triple[f] == triple[g] && first != second) continue;
          uint64_t path = (first ? tripleModels[f] : ~tripleModels[f]) &
                          (second ? tripleModels[g] : ~tripleModels[g]);
          if (!path) continue;
          Terms::OrderRelations relations;
          t.addOrderFact(relations, triple[f].id(), first);
          t.addOrderFact(relations, triple[g].id(), second);
          for (unsigned q = 0; q < triple.size(); ++q) {
            int answer = t.orderTruth(relations, triple[q]);
            if (answer >= 0)
              assert((path & tripleModels[q]) == (answer ? path : 0));
          }
        }
  Terms::OrderRelations relations;
  Term x = leaves[0], y = leaves[1], z = leaves[2];
  t.addOrderFact(relations, t.ule(x, y).id(), true);
  t.addOrderFact(relations, t.ule(y, z).id(), true);
  assert(t.orderTruth(relations, t.usubo(z, x)) == 0);
  assert(t.orderTruth(relations, t.ult(x, z)) == -1);
  t.addOrderFact(relations, t.ult(x, y).id(), true);
  assert(t.orderTruth(relations, t.ult(x, z)) == 1);
  relations = Terms::OrderRelations();
  t.addOrderFact(relations, t.ule(x, y).id(), true);
  t.addOrderFact(relations, t.sle(y, z).id(), true);
  assert(t.orderTruth(relations, t.ule(x, z)) == -1);
  relations = Terms::OrderRelations();
  t.addOrderFact(relations, t.ule(x, y).id(), true);
  t.addOrderFact(relations, t.ule(y, z).id(), true);
  t.addOrderFact(relations, t.ule(z, x).id(), true);
  assert(t.orderTruth(relations, t.eq(x, z)) == 1);
  assert(t.orderTruth(relations, t.ult(x, z)) == 0);
  // A direct inclusive edge answers the first query. The strict route
  // through y must still be found after a reverse query and a cycle.
  {
    Terms::OrderRelations paths;
    t.addOrderFact(paths, t.ule(x, z).id(), true);
    t.addOrderFact(paths, t.ule(x, y).id(), true);
    t.addOrderFact(paths, t.ule(y, x).id(), true);
    t.addOrderFact(paths, t.ult(y, z).id(), true);
    assert(t.orderTruth(paths, t.ule(x, z)) == 1);
    assert(t.orderTruth(paths, t.ule(y, x)) == 1);
    assert(t.orderTruth(paths, t.ult(x, z)) == 1);
    assert(t.orderTruth(paths, t.eq(x, y)) == 1);
    assert(t.orderTruth(paths, t.slt(x, z)) == -1);
    // Exhaust both directions, then grow the graph from a visited node.
    assert(t.orderTruth(paths, t.ult(x, y)) == 0);
    assert(t.orderTruth(paths, t.ult(y, x)) == 0);
    Term w = t.symbol("order_tail", tiny);
    assert(t.orderTruth(paths, t.ule(x, w)) == -1);
    assert(t.orderTruth(paths, t.ule(y, w)) == -1);
    t.addOrderFact(paths, t.ule(z, w).id(), true);
    assert(t.orderTruth(paths, t.ult(x, w)) == 1);
    assert(t.orderTruth(paths, t.ult(y, w)) == 1);
  }
  // Restoring a snapshot must discard transitive answers from its child.
  enc.facts = {};
  enc.learn(t.ule(x, y), enc.facts);
  auto oneLink = enc.facts;
  enc.learn(t.ule(y, z), enc.facts);
  assert(t.isFalse(enc.assuming(t.usubo(z, x))));
  enc.facts = oneLink;
  assert(enc.assuming(t.usubo(z, x)) == t.usubo(z, x));
  // Exhaust every signed four-bit limit, modular offset and endpoint.
  // Any folded answer must hold for every concrete pair in its path.
  {
    auto sort = (*solver)->mkBVSort(4);
    auto a = t.symbol("offset", sort), b = t.symbol("limit", sort);
    auto shifted = [&](int i) { return t.add(a, t.bv(i, 4)); };
    auto wrap = [](int v) { return ((v + 8) & 15) - 8; };
    for (int d = 1; d <= 8; ++d)
      for (int i = -8; i < 8; ++i) {
        Terms::OrderRelations orders;
        auto premise = t.slt(shifted(i), t.add(b, t.bv(-d, 4)));
        t.addOrderFact(orders, premise.id(), true);
        for (int lo = -8; lo < 8; ++lo) {
          auto bounds = [&](Term e) -> std::optional<Terms::Bounds> {
            assert(e == b);
            return Terms::Bounds{0, 15, lo, 7};
          };
          for (int j = -8; j < 8; ++j) {
            int answer = t.orderTruth(orders, t.slt(shifted(j), b), bounds);
            if (lo >= -8 + d && ((j - i) & 15) <= d)
              assert(answer == 1);
            if (answer == 1)
              for (int u = -8; u < 8; ++u)
                for (int v = lo; v < 8; ++v)
                  assert(wrap(u + i) >= wrap(v - d) || wrap(u + j) < v);
          }
        }
      }
  }
  for (unsigned w : {8u, 32u, 64u}) {
    auto sort = (*solver)->mkBVSort(w);
    auto a = t.symbol("offset" + std::to_string(w), sort);
    auto b = t.symbol("limit" + std::to_string(w), sort);
    auto c = [&](int n) { return t.bv(n, w); };
    auto premise = t.slt(a, t.sub(b, c(4)));
    auto query = [&](int n) { return enc.assuming(t.slt(t.add(a, c(n)), b)); };
    enc.facts = {};
    enc.learn(premise, enc.facts);
    auto mayWrap = enc.facts;
    assert(!t.isTrue(query(0)));
    enc.learn(t.sle(c(0), b), enc.facts);
    assert(t.isTrue(query(0)));
    assert(t.isTrue(query(4)));
    assert(!t.isTrue(query(5)));
    assert(!t.isTrue(query(-1)));
    enc.facts = mayWrap;
    assert(!t.isTrue(query(4)));
    enc.facts = {};
    enc.learn(t.sle(c(0), b), enc.facts);
    enc.learn(t.lnot(premise), enc.facts);
    assert(!t.isTrue(query(4)));
  }
  // A false equality contributes no edges. Flipping it to true adds
  // edges even if a graph already exists. Dropping a contributing
  // premise on a sibling path must then discard those edges.
  {
    enc.facts = {};
    Term eq = t.eq(x, y), comparison = t.ult(x, z);
    auto record = [&](Term term, bool value) {
      Encoder::Fact fact;
      fact.equal = t.boolean(value);
      enc.facts.set(Encoder::key(term), fact);
    };
    record(t.ult(y, z), true);
    record(eq, false);
    auto parent = enc.facts;
    assert(enc.assuming(comparison) == comparison);
    record(eq, true);
    assert(t.isTrue(enc.assuming(comparison)));
    record(t.symbol("unrelated", (*solver)->mkBoolSort()), true);
    assert(t.isTrue(enc.assuming(comparison)));
    enc.facts = parent;
    assert(enc.assuming(comparison) == comparison);
  }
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
