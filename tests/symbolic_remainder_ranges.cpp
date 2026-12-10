// Symbolic unsigned divisors: sound hulls, zero and per-query facts.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <iostream>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  uint64_t checked = 0;
  // Every nonempty unsigned interval pair, and every valuation in each pair.
  for (unsigned width : {2u, 3u, 4u}) {
    uint64_t max = (uint64_t(1) << width) - 1;
    auto sort = (*solver)->mkBVSort(width);
    Term x = t.symbol("x" + std::to_string(width), sort);
    Term y = t.symbol("y" + std::to_string(width), sort);
    Term rem = t.urem(x, y);
    for (uint64_t xl = 0; xl <= max; ++xl)
      for (uint64_t xh = xl; xh <= max; ++xh)
        for (uint64_t yl = 1; yl <= max; ++yl)
          for (uint64_t yh = yl; yh <= max; ++yh) {
            auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
              if (v == x) return Terms::Bounds{xl, xh, 0, 0};
              if (v == y) return Terms::Bounds{yl, yh, 0, 0};
              return std::nullopt;
            };
            auto range = t.range(rem, known);
            assert(range && range->lo == 0 && range->hi == std::min(xh, yh - 1));
            for (uint64_t a = xl; a <= xh; ++a)
              for (uint64_t b = yl; b <= yh; ++b) {
                assert(range->lo <= a % b && a % b <= range->hi);
                ++checked;
              }
          }
    assert(!t.range(rem));
    auto includesZero = [&](const Term &v) -> std::optional<Terms::Bounds> {
      if (v == y) return Terms::Bounds{0, max, 0, 0};
      return std::nullopt;
    };
    assert(!t.range(rem, includesZero));
    assert(!t.range(t.srem(x, y)));
  }
  for (unsigned width : {8u, 32u, 64u}) {
    uint64_t max = UINT64_MAX >> (64 - width);
    auto sort = (*solver)->mkBVSort(width);
    Term x = t.symbol("wide_x" + std::to_string(width), sort);
    Term y = t.symbol("wide_y" + std::to_string(width), sort);
    Term rem = t.urem(x, y);
    for (uint64_t hi : {uint64_t(1), uint64_t(7), max}) {
      auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
        if (v == y) return Terms::Bounds{1, hi, 0, 0};
        return std::nullopt;
      };
      auto range = t.range(rem, known);
      assert(range && range->lo == 0 && range->hi == hi - 1);
      assert(!t.range(rem)); // The previous path's bounds never become global.
    }
    // Both operands have structural ranges; the divisor is an expression.
    Term dividend = t.zext(t.symbol("small_x" + std::to_string(width),
                                   (*solver)->mkBVSort(4)), width - 4);
    Term divisor = t.add(t.zext(t.symbol("small_y" + std::to_string(width),
                                        (*solver)->mkBVSort(4)), width - 4),
                         t.bv(1, width));
    auto range = t.range(t.urem(dividend, divisor));
    assert(range && range->lo == 0 && range->hi == 15);
    Term maskedDivisor = t.add(t.bvand(y, t.bv(7, width)), t.bv(1, width));
    Term maskedRemainder = t.urem(x, maskedDivisor);
    assert(t.isTrue(t.ult(maskedRemainder, t.bv(8, width))));
    Term zeroPossible = t.bvand(y, t.bv(7, width));
    assert(!t.range(t.urem(x, zeroPossible)));
    // Contradictory facts intersect to an empty range, not a positive divisor.
    auto disjoint = [&](const Term &v) -> std::optional<Terms::Bounds> {
      if (v == zeroPossible) return Terms::Bounds{8, 9, 0, 0};
      return std::nullopt;
    };
    assert(!t.range(t.urem(x, zeroPossible), disjoint));
  }
  std::cout << "Checked " << checked << " interval valuations\n";
}
