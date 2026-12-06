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
  // Narrowing must keep numeric bounds, not just the narrower bit width.
  // This is the return-expression shape at recursive depth 513 in ps3.
  for (unsigned width : {32u, 64u}) {
    Term y = t.urem(symbol(width), t.bv(513, width));
    Term square = t.mul(y, y);
    auto sq = t.range(square);
    assert(sq && sq->lo == 0 && sq->hi == 512 * 512 && sq->stride == 1);
    Term cube2 = t.mul(t.mul(t.mul(t.bv(2, width), y), y), y);
    auto cube = t.range(cube2);
    assert(cube && cube->lo == 0 && cube->hi == 268435456);
    Term partial = t.sub(t.bv(0, width), cube2);
    Term square3 = t.mul(t.bv(3, width), square);
    assert(t.decide(t.ssubo(partial, square3), {}) == 0);
    assert(t.decide(t.ssubo(t.sub(partial, square3), y), {}) == 0);
  }
  // A product of two strided intervals need not have either input stride.
  Term even = t.mul(t.zext(symbol(3), 29), t.bv(2, 32));
  auto strided = t.range(t.mul(even, t.zext(symbol(3), 29)));
  assert(strided && strided->lo == 0 && strided->hi == 98 && strided->stride == 1);
  // Wrapping endpoints must fall back, including products wider than uint64.
  assert(!t.range(t.mul(symbol(8), symbol(8))));
  Term wrapA = t.urem(symbol(8), t.bv(200, 8));
  Term wrapB = t.urem(symbol(8), t.bv(200, 8));
  assert(!t.range(t.mul(wrapA, wrapB)));
  Term wideA = t.urem(symbol(64), t.bv(uint64_t(1) << 40, 64));
  Term wideB = t.urem(symbol(64), t.bv(uint64_t(1) << 40, 64));
  assert(!t.range(t.mul(wideA, wideB)));
  // Path facts use scratch ranges; neither query may seed the global cache.
  Term ctxA = symbol(32), ctxB = symbol(32), ctxProduct = t.mul(ctxA, ctxB);
  auto context = [&](uint64_t lo, uint64_t hi) {
    return [&, lo, hi](const Term &e) -> std::optional<Terms::Bounds> {
      if (e == ctxA || e == ctxB)
        return Terms::Bounds{lo, hi, int64_t(lo), int64_t(hi)};
      return std::nullopt;
    };
  };
  auto small = t.range(ctxProduct, context(0, 3));
  auto larger = t.range(ctxProduct, context(0, 7));
  assert(small && small->hi == 9 && larger && larger->hi == 49);
  auto positive = t.range(ctxProduct, context(2, 7));
  assert(positive && positive->lo == 4 && positive->hi == 49);
  assert(!t.range(ctxProduct));
  // Empty Known uses structural ranges; actual facts remain query-local.
  for (unsigned width : {8u, 32u, 64u}) {
    Term a = symbol(width), b = symbol(width);
    Term condition = t.ult(a, t.bv(9, width));
    std::optional<Terms::Bounds> structural, emptyCallback;
    auto save = [&](std::optional<Terms::Bounds> &out) {
      return [&, target = &out](const Term &x, const Terms::Bounds &bound) {
        if (x == a) *target = bound;
      };
    };
    t.narrow(condition, true, {}, save(structural));
    t.narrow(condition, true,
             [](const Term &) -> std::optional<Terms::Bounds> {
               return std::nullopt;
             }, save(emptyCallback));
    assert(structural && emptyCallback && *structural == *emptyCallback);
    Term quotient = t.ite(t.ult(a, t.bv(8, width)), t.bv(0, width),
                          t.bv(2, width));
    assert(t.given(quotient, t.eq(a, t.bv(3, width)), true) == t.bv(0, width));
    assert(t.given(quotient, t.eq(a, t.bv(17, width)), true) == t.bv(2, width));
    assert(!t.range(a)); // neither branch's bound escaped into the global cache
    Term less = t.ult(a, b);
    assert(t.given(quotient, less, true) != t.bv(0, width));
    t.bound(b, 8); // a later global bound must refresh given's inference
    assert(t.given(quotient, less, true) == t.bv(0, width));
    Term negative = t.bv(-llvm::APInt(width, 3));
    Term signedChoice = t.ite(t.slt(a, t.bv(0, width)), negative, t.bv(0, width));
    Term reduced = t.given(signedChoice, t.eq(a, negative), true);
    assert(reduced == negative);
    auto wrong = s.mkNot(s.mkEqual(t.solverTerm(reduced), t.solverTerm(signedChoice)));
    assert(s.checkSatAssuming({t.solverTerm(t.eq(a, negative)), wrong}) ==
           camada::CheckResult::UNSAT);
  }
  return 0;
}
