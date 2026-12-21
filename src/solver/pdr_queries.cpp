// Stage solver: exact, assumption-scoped PDR queries and certificate checks.
#include "solver/pdr_queries.h"
#include "solver/model.h"
#include <cstdlib>

namespace vereda::solver {
PDRQueries::PDRQueries(encode::Terms &terms,
                       const std::vector<encode::Term> &pre,
                       const std::vector<encode::Term> &post,
                       encode::Term initial, encode::Term edge,
                       encode::Term bad, encode::Term prefixBad)
    : t(terms), init(initial), next(edge), error(bad),
      prefixError(prefixBad ? prefixBad : terms.boolean(false)) {
  for (size_t i = 0; i < pre.size(); ++i) {
    if (pre[i].isBool()) {
      before.push_back(pre[i]);
      after.push_back(post[i]);
    } else {
      for (unsigned bit = 0; bit < pre[i].width(); ++bit) {
        before.push_back(t.eq(t.extract(pre[i], bit, bit), t.bv(1, 1)));
        after.push_back(t.eq(t.extract(post[i], bit, bit), t.bv(1, 1)));
      }
    }
  }
}

encode::Term PDRQueries::cube(const BitCube &c, bool post) {
  auto result = t.boolean(true);
  for (int lit : c) {
    auto bit = (post ? after : before).at(std::abs(lit) - 1);
    result = t.land(result, lit > 0 ? bit : t.lnot(bit));
  }
  return result;
}
encode::Term PDRQueries::frame(const ClauseFrame &f, bool post) {
  auto result = t.boolean(true);
  for (const auto &c : f)
    result = t.land(result, t.lnot(cube(c, post)));
  return result;
}
QueryAnswer PDRQueries::query(encode::Term condition, BitCube *model) {
  ++queries;
  auto &s = t.solver();
  auto result =
      encode::checked(s, s.checkSatAssuming({t.solverTerm(condition)}));
  if (result == camada::CheckResult::UNSAT)
    return QueryAnswer::Unsat;
  if (result != camada::CheckResult::SAT)
    return QueryAnswer::Unknown;
  if (model) {
    Model values(s, t);
    model->clear();
    for (size_t bit = 0; bit < before.size(); ++bit) {
      auto *value = values.value(before[bit]);
      if (!value)
        return QueryAnswer::Unknown;
      int lit = static_cast<int>(bit + 1);
      model->push_back(value->isZero() ? -lit : lit);
    }
  }
  return QueryAnswer::Sat;
}
QueryAnswer PDRQueries::initial(const BitCube &c) {
  return query(t.land(init, cube(c, false)));
}
QueryAnswer PDRQueries::bad(const ClauseFrame &f, BitCube &model) {
  return query(t.land(frame(f, false), error), &model);
}
QueryAnswer PDRQueries::predecessor(const ClauseFrame &f, bool fromInitial,
                                    const BitCube &c, BitCube &model) {
  return query(
      t.land(fromInitial ? init : frame(f, false),
             t.land(t.lnot(cube(c, false)), t.land(next, cube(c, true)))),
      &model);
}
bool PDRQueries::certify(const ClauseFrame &f) {
  // Rebuild and check all three proof obligations. No SAT answer from the
  // blocking search is itself a program verdict.
  auto inv = frame(f, false);
  return query(prefixError) == QueryAnswer::Unsat &&
         query(t.land(init, t.lnot(inv))) == QueryAnswer::Unsat &&
         query(t.land(inv, t.land(next, t.lnot(frame(f, true))))) ==
             QueryAnswer::Unsat &&
         query(t.land(inv, error)) == QueryAnswer::Unsat;
}
} // namespace vereda::solver
