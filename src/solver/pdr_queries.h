// Stage solver: exact bit-clause queries for finite-state reachability.
#pragma once
#include "encode/terms.h"
#include <set>
#include <vector>

namespace vereda::solver {
// A cube is a conjunction of signed state-bit literals. A frame stores
// their negations as clauses. Bit numbers start at one.
using BitCube = std::vector<int>;
using ClauseFrame = std::set<BitCube>;
enum class QueryAnswer { Sat, Unsat, Unknown };

class PDRQueries {
public:
  PDRQueries(encode::Terms &terms, const std::vector<encode::Term> &pre,
             const std::vector<encode::Term> &post, encode::Term initial,
             encode::Term next, encode::Term bad, encode::Term prefixBad = {});
  QueryAnswer initial(const BitCube &cube);
  QueryAnswer bad(const ClauseFrame &frame, BitCube &model);
  // Relative induction of !cube: F & !cube & T & cube'. Initial-state
  // exclusion is checked separately before a clause is learned.
  QueryAnswer predecessor(const ClauseFrame &frame, bool fromInitial,
                          const BitCube &cube, BitCube &model);
  bool certify(const ClauseFrame &frame);
  size_t stateBits() const { return before.size(); }
  uint64_t queryCount() const { return queries; }

private:
  encode::Term cube(const BitCube &c, bool post);
  encode::Term frame(const ClauseFrame &f, bool post);
  QueryAnswer query(encode::Term condition, BitCube *model = nullptr);
  uint64_t queries = 0;
  encode::Terms &t;
  std::vector<encode::Term> before, after;
  encode::Term init, next, error, prefixError;
};
} // namespace vereda::solver
