// Terms::choose and Memory::merge group mutually exclusive arms sharing the
// same value, keeping the first value as the default else arm, and stay
// equivalent to pairwise ite across all arms.
#undef NDEBUG
#include "encode/terms.h"
#include "memory/memory.h"
#include "solver/solver.h"
#include <cassert>
#include <string>
#include <vector>

using vereda::encode::Term;
using vereda::encode::Terms;
using vereda::memory::Memory;
using vereda::memory::State;

static unsigned countIte(const Terms &t, const Term &root) {
  // Count distinct ite nodes by peeling top-level choices.
  unsigned n = 0;
  Term cur = root, c, a, b;
  while (t.choice(cur, c, a, b)) {
    ++n;
    cur = b;
  }
  return n;
}

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  camada::SMTSolver &s = **solver;
  Terms t(s);
  llvm::DataLayout dl("e-p:64:64");
  Memory mem(t, dl);

  // Build 8 mutually exclusive guards from a 3-bit selector.
  Term sel = t.symbol("sel", s.mkBVSort(3));
  std::vector<Term> guards;
  for (unsigned i = 0; i < 8; ++i)
    guards.push_back(t.eq(sel, t.bv(i, 3)));

  // Values: 10 appears 5 times (arms 0, 2, 3, 5, 7), 20 appears 2 times (1, 4),
  // 30 appears once (6). The first value (10) stays the default else arm, so
  // choose() builds only 2 ites instead of 7.
  uint64_t vals[8] = {10, 20, 10, 10, 20, 10, 30, 10};
  llvm::SmallVector<std::pair<Term, Term>, 8> arms;
  Term pairwise = t.bv(vals[0], 8);
  for (unsigned i = 0; i < 8; ++i) {
    Term v = t.bv(vals[i], 8);
    arms.emplace_back(guards[i], v);
    if (i > 0)
      pairwise = t.ite(guards[i], v, pairwise);
  }
  Term grouped = t.choose(arms);
  assert(countIte(t, grouped) == 2);
  assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(grouped), t.solverTerm(pairwise)))}) ==
         camada::CheckResult::UNSAT);

  // The first value need not be the most frequent one. Grouping must
  // still agree with the original join and need only two choices.
  uint64_t minority[8] = {30, 20, 10, 10, 20, 10, 10, 10};
  llvm::SmallVector<std::pair<Term, Term>, 8> minorityArms;
  Term minorityPairwise = t.bv(minority[0], 8);
  for (unsigned i = 0; i < 8; ++i) {
    Term v = t.bv(minority[i], 8);
    minorityArms.emplace_back(guards[i], v);
    if (i > 0)
      minorityPairwise = t.ite(guards[i], v, minorityPairwise);
  }
  Term minorityGrouped = t.choose(minorityArms);
  assert(countIte(t, minorityGrouped) == 2);
  Term fallback = minorityGrouped, cond, yes, no;
  while (t.choice(fallback, cond, yes, no))
    fallback = no;
  assert(fallback == minorityArms[0].second);
  assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(minorityGrouped),
                                            t.solverTerm(minorityPairwise)))}) ==
         camada::CheckResult::UNSAT);

  // All equal arms collapse without any ite.
  llvm::SmallVector<std::pair<Term, Term>, 8> sameArms;
  for (unsigned i = 0; i < 8; ++i)
    sameArms.emplace_back(guards[i], t.bv(42, 8));
  assert(t.choose(sameArms) == t.bv(42, 8));

  // Memory::merge over 8 states writing a shared scalar byte. Arm 6 leaves it
  // unwritten and must read the shared initial array, not arm 0's byte.
  State base = mem.initial();
  Term obj = mem.allocate(t.bv(4, 64), 1, t.boolean(true));
  llvm::LLVMContext ctx;
  llvm::Type *i8Ty = llvm::Type::getInt8Ty(ctx);
  std::vector<State> states(8, base);
  for (unsigned i = 0; i < 8; ++i)
    if (i != 6)
      mem.store(states[i], obj, t.bv(vals[i], 8), i8Ty);

  llvm::SmallVector<std::pair<Term, const State *>, 8> memArms;
  State pairSt = states[0];
  for (unsigned i = 0; i < 8; ++i) {
    memArms.emplace_back(guards[i], &states[i]);
    if (i > 0)
      pairSt = mem.ite(guards[i], states[i], pairSt);
  }
  State mergedSt = mem.merge(memArms);
  Term mVal = mem.load(mergedSt, obj, i8Ty);
  Term pVal = mem.load(pairSt, obj, i8Ty);
  // 3 distinct values (10, 20, initial byte) -> 2 ites instead of 7.
  assert(countIte(t, mVal) == 2);
  assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(mVal), t.solverTerm(pVal)))}) ==
         camada::CheckResult::UNSAT);

  // A symbolic store on one arm flushes the known bytes. The join should
  // keep one choice of arrays and preserve both alias and miss cases.
  State known = base;
  mem.store(known, obj, t.bv(42, 8), i8Ty);
  State changed = known;
  Term offset = t.symbol("offset", s.mkBVSort(64));
  Term other = mem.allocate(t.bv(4, 64), 1, t.boolean(true));
  Term pick = t.symbol("pick", s.mkBoolSort());
  Term at = t.concat(t.ite(pick, mem.object(obj), mem.object(other)), offset);
  mem.store(changed, at, t.bv(17, 8), i8Ty);
  for (bool reverse : {false, true}) {
    Term write = reverse ? t.lnot(guards[0]) : guards[0];
    State joined = reverse ? mem.ite(guards[0], known, changed)
                           : mem.ite(guards[0], changed, known);
    assert(joined.known.size() == 0);
    Term actual = mem.load(joined, obj, i8Ty);
    Term hit = t.land(write, t.land(pick, t.eq(offset, t.bv(0, 64))));
    Term expected = t.ite(hit, t.bv(17, 8), t.bv(42, 8));
    assert(s.checkSatAssuming({t.solverTerm(t.lnot(t.eq(actual, expected)))}) ==
           camada::CheckResult::UNSAT);
  }

  return 0;
}
