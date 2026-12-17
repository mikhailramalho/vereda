// Forwarding array dependencies must retain every lambda definition after joins.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <vector>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  for (unsigned count : {1u, 2u, 4u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    auto bits = (*solver)->mkBVSort(8), arraySort = (*solver)->mkArraySort(bits, bits);
    Term x = t.symbol("index", bits);
    std::vector<Term> arrays, values;
    for (unsigned i = 0; i < count; ++i) {
      auto definition = [&, i](const Term &at) {
        return t.add(t.mul(at, t.bv(i + 1, 8)), t.bv(11 * i, 8));
      };
      arrays.push_back(t.lambda(arraySort, "lambda" + std::to_string(i), definition));
      values.push_back(definition(x));
    }
    // Four leaves force the bounded two-child representation to retain a DAG.
    for (unsigned width = count; width > 1; width /= 2)
      for (unsigned i = 0; i < width / 2; ++i) {
        Term c = t.symbol("join" + std::to_string(width) + ":" + std::to_string(i),
                          (*solver)->mkBoolSort());
        arrays[i] = t.ite(c, arrays[2 * i], arrays[2 * i + 1]);
        values[i] = t.ite(c, values[2 * i], values[2 * i + 1]);
      }
    Term a = arrays[0], expected = values[0];
    for (unsigned i = 0; i < 4; ++i) {
      Term c = t.symbol("write" + std::to_string(i), (*solver)->mkBoolSort());
      Term at = t.bv(i, 8), value = t.bv(100 + i, 8);
      a = t.ite(c, t.store(a, at, value), a);
      expected = t.ite(t.land(c, t.eq(x, at)), value, expected);
    }
    Term opaque = t.symbol("opaque", arraySort);
    Term choose = t.symbol("choose", (*solver)->mkBoolSort());
    a = t.store(t.ite(choose, a, opaque), t.bv(100, 8), t.bv(7, 8));
    expected = t.ite(t.eq(x, t.bv(100, 8)), t.bv(7, 8),
                     t.ite(choose, expected, t.select(opaque, x)));
    auto epoch = t.constraintsEpoch();
    Term same = t.eq(t.select(a, x), expected);
    assert(t.constraintsEpoch() == epoch);
    assert((*solver)->checkSatAssuming({t.solverTerm(same)}) == camada::CheckResult::SAT);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(same))}) ==
           camada::CheckResult::UNSAT);
    a = t.store(a, t.bv(200, 8), t.bv(9, 8));
    expected = t.ite(t.eq(x, t.bv(200, 8)), t.bv(9, 8), expected);
    same = t.eq(t.select(a, x), expected);
    assert(t.constraintsEpoch() == epoch);
    assert((*solver)->checkSatAssuming({t.solverTerm(same)}) == camada::CheckResult::SAT);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(same))}) ==
           camada::CheckResult::UNSAT);
  }

  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    auto index = (*solver)->mkBVSort(bits);
    auto sort = (*solver)->mkArraySort(index, (*solver)->mkBVSort(8));
    auto word = [&](uint64_t v) { return t.bv(v, bits); };
    Term x = t.symbol("x", index), y = t.symbol("y", index);
    Term old = t.symbol("old", sort);
    // Overlapping copy [0,8) to [2,10), followed by partial havoc.
    auto copy = [&](Term i) {
      Term from = t.sub(i, word(2));
      return t.select(old, t.ite(t.ult(from, word(8)), from, i));
    };
    Term moved = t.lambda(sort, "move", copy);
    Term changed = t.havoc(sort, "changed", moved,
                           [&](Term i) { return t.ult(i, word(4)); });
    Term choose = t.symbol("choose", (*solver)->mkBoolSort());
    Term joined = t.ite(choose, changed, moved);
    Term data = t.store(joined, word(7), t.bv(99, 8));
    auto mark = t.markConstraints();
    auto epoch = t.constraintsEpoch();
    Term a = t.select(data, x), b = t.select(data, y);
    assert(t.constraintsEpoch() == epoch);
    t.rollbackConstraints(mark);
    t.renew();
    auto sat = [&](Term q) { return (*solver)->checkSatAssuming({t.solverTerm(q)}); };
    Term equal = t.eq(x, y);
    assert(sat(t.land(equal, t.lnot(t.eq(a, b)))) == camada::CheckResult::UNSAT);
    assert(sat(t.land(equal, t.eq(a, b))) == camada::CheckResult::SAT);
    Term expected = t.ite(t.eq(x, word(7)), t.bv(99, 8), copy(x));
    Term preserved = t.lor(t.lnot(choose), t.uge(x, word(4)));
    Term differs = t.lnot(t.eq(a, expected));
    assert(sat(t.land(preserved, differs)) == camada::CheckResult::UNSAT);
    assert(sat(t.land(t.lnot(preserved), differs)) == camada::CheckResult::SAT);
  }
}
