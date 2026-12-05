// Unsigned borrow consumes scoped comparison facts without global caching.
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
