// Narrow unsigned operations must remain equal to the original-width SMT
// operations, including zero divisors and products that wrap.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <string>
#include <vector>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  Terms t(s);
  unsigned serial = 0;
  auto symbol = [&](unsigned width) {
    return t.symbol("x" + std::to_string(serial++), s.mkBVSort(width));
  };
  auto prove = [&](Term a, Term b, std::vector<camada::SMTExprRef> assumptions = {}) {
    auto x = t.solverTerm(a), y = t.solverTerm(b);
    for (unsigned op = 0; op < 3; ++op) {
      Term built = op == 0 ? t.mul(a, b) : op == 1 ? t.udiv(a, b) : t.urem(a, b);
      auto raw = op == 0 ? s.mkBVMul(x, y) : op == 1 ? s.mkBVUDiv(x, y) : s.mkBVURem(x, y);
      auto query = assumptions;
      query.push_back(s.mkNot(s.mkEqual(t.solverTerm(built), raw)));
      assert(s.checkSatAssuming(query) == camada::CheckResult::UNSAT);
    }
  };
  // Check builder shape before solver lowering: equivalence alone also
  // passes when the narrowing implementation is absent.
  Term smallX = symbol(3), smallY = symbol(5);
  Term x32 = t.zext(smallX, 29), y32 = t.zext(smallY, 27);
  Term product8 = t.mul(t.extract(x32, 7, 0), t.extract(y32, 7, 0));
  assert(t.mul(x32, y32) == t.zext(product8, 24));
  Term quotient5 = t.udiv(t.extract(x32, 4, 0), t.extract(y32, 4, 0));
  Term zeroCase = t.eq(y32, t.bv(0, 32));
  Term expectedDivision = t.ite(zeroCase, t.bv(llvm::APInt::getAllOnes(32)),
                                 t.zext(quotient5, 27));
  assert(t.udiv(x32, y32) == expectedDivision);
  Term remainder5 = t.urem(t.extract(x32, 4, 0), t.extract(y32, 4, 0));
  assert(t.urem(x32, y32) == t.zext(remainder5, 27));
  Term memoryX = t.concat(t.bv(0, 29), smallX);
  Term memoryY = t.concat(t.bv(0, 27), smallY);
  Term memoryProduct8 = t.mul(t.extract(memoryX, 7, 0), t.extract(memoryY, 7, 0));
  assert(t.mul(memoryX, memoryY) == t.zext(memoryProduct8, 24));
  for (unsigned width : {1u, 2u, 8u, 32u, 64u}) {
    // Unknown widths and wrapping products must keep their original meaning.
    prove(symbol(width), symbol(width));
    for (unsigned bits : {1u, 2u, 5u}) {
      if (bits > width)
        continue;
      Term x = symbol(bits), y = symbol(bits);
      prove(t.zext(x, width - bits), t.zext(y, width - bits));
      // Byte memory reconstruction can retain concatenations with zero high
      // bits rather than LLVM's explicit zero-extension instruction.
      if (bits < width)
        prove(t.concat(t.bv(0, width - bits), x),
              t.concat(t.bv(0, width - bits), y));
      prove(t.zext(x, width - bits), t.bv(0, width));
      prove(t.bv(0, width), t.zext(y, width - bits));
    }
  }
  // Different required widths: max is enough for division, but multiplication
  // needs their sum. The 8-bit case also exercises a product that must wrap.
  prove(t.zext(symbol(3), 29), t.zext(symbol(5), 27));
  prove(t.zext(symbol(7), 1), t.zext(symbol(7), 1));
  Term p = t.symbol("p", s.mkBoolSort());
  prove(t.ite(p, t.zext(symbol(3), 29), t.zext(symbol(5), 27)),
        t.zext(symbol(4), 28));
  // A globally nonzero divisor needs no zero case, unlike a zero extension
  // whose source symbol may be zero.
  prove(t.zext(symbol(4), 28), t.add(t.zext(symbol(3), 29), t.bv(1, 32)));

  for (unsigned width : {8u, 32u, 64u}) {
    Term a = symbol(width), b = symbol(width);
    t.bound(a, 13);
    t.bound(b, 7);
    prove(a, b, {s.mkBVUlt(t.solverTerm(a), t.solverTerm(t.bv(13, width))),
                 s.mkBVUlt(t.solverTerm(b), t.solverTerm(t.bv(7, width)))});
  }

  // Querying a path's bounds must never make those bounds available to the
  // globally shared builder or poison its range cache.
  Term u = symbol(32), v = symbol(32);
  auto onlyOnPath = [&](const Term &e) -> std::optional<Terms::Bounds> {
    if (e == u || e == v)
      return Terms::Bounds{0, 3, 0, 3};
    return std::nullopt;
  };
  assert(t.range(u, onlyOnPath)->hi == 3);
  assert(t.range(v, onlyOnPath)->hi == 3);
  prove(u, v);
  Term nextU = t.add(u, t.bv(1, 32)), nextV = t.add(v, t.bv(1, 32));
  assert(t.range(nextU, onlyOnPath)->hi == 4);
  assert(t.range(nextV, onlyOnPath)->hi == 4);
  prove(nextU, nextV);
  return 0;
}
