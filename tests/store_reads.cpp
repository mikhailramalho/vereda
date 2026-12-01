// Constant-index reads preserve stores, joins, symbolic barriers and old arrays.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <vector>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto indexSort = (*solver)->mkBVSort(64), valueSort = (*solver)->mkBVSort(32);
  auto arraySort = (*solver)->mkArraySort(indexSort, valueSort);
  Term original = t.symbol("original", arraySort), a = original;
  std::vector<Term> arrays{a};
  for (unsigned i = 0; i < 600; ++i) {
    Term next = t.store(a, t.bv(i, 64), t.bv(3 * i + 1, 32));
    assert(t.store(a, t.bv(i, 64), t.bv(3 * i + 1, 32)) == next);
    arrays.push_back(a = next);
  }
  auto equal = [&](const Term &x, const Term &y) {
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(x, y)))}) ==
           camada::CheckResult::UNSAT);
  };
  // Reads inside and beyond the 256-node budget, plus the opaque-array tail.
  for (unsigned i : {0u, 1u, 343u, 344u, 345u, 599u}) {
    Term value = t.select(a, t.bv(i, 64));
    equal(value, t.bv(3 * i + 1, 32));
    assert(t.select(a, t.bv(i, 64)) == value);
  }
  const auto *edge = t.constant(t.select(a, t.bv(344, 64)));
  assert(edge && *edge == llvm::APInt(32, 1033));
  assert(!t.constant(t.select(a, t.bv(343, 64))));
  equal(t.select(a, t.bv(700, 64)), t.select(original, t.bv(700, 64)));
  equal(t.select(arrays[100], t.bv(99, 64)), t.bv(298, 32));
  Term overwritten = t.store(a, t.bv(0, 64), t.bv(17, 32));
  equal(t.select(overwritten, t.bv(0, 64)), t.bv(17, 32));
  equal(t.select(a, t.bv(0, 64)), t.bv(1, 32));

  Term k = t.symbol("k", indexSort), v = t.symbol("v", valueSort);
  Term symbolic = t.store(a, k, v);
  equal(t.select(symbolic, t.bv(0, 64)), t.ite(t.eq(k, t.bv(0, 64)), v, t.bv(1, 32)));
  Term c = t.symbol("c", (*solver)->mkBoolSort());
  Term joined = t.ite(c, t.store(a, t.bv(0, 64), t.bv(17, 32)),
                        t.store(a, t.bv(1, 64), t.bv(19, 32)));
  equal(t.select(t.store(joined, t.bv(2, 64), t.bv(23, 32)), t.bv(0, 64)),
        t.ite(c, t.bv(17, 32), t.bv(1, 32)));
  equal(t.select(joined, t.bv(599, 64)), t.bv(1798, 32));
  Term filled = t.constArray(indexSort, t.bv(31, 32));
  equal(t.select(t.store(filled, t.bv(1, 64), v), t.bv(2, 64)), t.bv(31, 32));

  // A backend rewrite can make a formerly opaque array acquire a node later.
  Term tail = t.symbol("tail", arraySort);
  Term before = t.store(tail, t.bv(1, 64), t.bv(41, 32));
  Term old = t.select(tail, t.bv(0, 64));
  Term alias = t.store(tail, t.bv(0, 64), old);
  equal(alias, tail);
  equal(t.select(before, t.bv(0, 64)), old);
  assert(t.store(tail, t.bv(1, 64), t.bv(41, 32)) == before);
  // Read-over-write through a choice never needs either complete array value.
  Term other = t.symbol("other", arraySort), w = t.symbol("w", valueSort);
  for (Term at : {t.bv(700, 64), k}) {
    Term chosen = t.ite(c, t.store(a, at, v), t.store(other, at, w));
    Term expected = t.ite(c, v, w);
    assert(t.select(chosen, at) == expected);
    Term raw = t.fromSolver((*solver)->mkArraySelect(t.solverTerm(chosen), t.solverTerm(at)));
    equal(raw, expected);
    Term mismatched = t.ite(c, t.store(a, at, v), t.store(other, t.bv(701, 64), w));
    equal(t.select(mismatched, at),
          t.ite(c, v, t.select(t.store(other, t.bv(701, 64), w), at)));
  }
  // Different constant arms fold all the way through a comparison.
  Term flags = t.ite(c, t.store(a, k, t.bv(1, 32)), t.store(other, k, t.bv(0, 32)));
  assert(t.eq(t.select(flags, k), t.bv(1, 32)) == c);

  // Short byte-store suffixes resolve every byte, including modular wrap.
  for (unsigned width : {8u, 32u, 64u}) for (unsigned encoded : {0u, 1u, 2u}) {
    std::string tag = std::to_string(width) + "-prefix-" + std::to_string(encoded);
    Term prefix = encoded == 2 ? t.symbol("object-" + tag, (*solver)->mkBVSort(32)) : t.bv(7, 32);
    Term base = t.symbol("byte-index-" + tag, (*solver)->mkBVSort(width));
    auto at = [&](unsigned offset) {
      Term low = t.add(base, t.bv(offset, width));
      return encoded ? t.concat(prefix, low) : low;
    };
    auto bytesSort = (*solver)->mkArraySort((*solver)->mkBVSort(at(0).width()),
                                            (*solver)->mkBVSort(8));
    Term left = t.symbol("bytes-left-" + tag, bytesSort);
    Term right = t.symbol("bytes-right-" + tag, bytesSort);
    for (unsigned count : {2u, 4u, 8u}) {
      auto wordSort = (*solver)->mkBVSort(8 * count);
      Term x = t.symbol("word-x-" + tag + std::to_string(count), wordSort);
      Term y = t.symbol("word-y-" + tag + std::to_string(count), wordSort);
      Term a = left, b = right;
      for (unsigned byte = 0; byte < count; ++byte) {
        a = t.store(a, at(byte), t.extract(x, 8 * byte + 7, 8 * byte));
        Term reversed = t.add(t.bv(byte, width), base);
        if (encoded) reversed = t.concat(prefix, reversed);
        b = t.store(b, reversed, t.extract(y, 8 * byte + 7, 8 * byte));
      }
      Term choice = t.ite(c, a, b);
      for (unsigned byte = 0; byte < count; ++byte) {
        Term got = t.select(choice, at(byte));
        Term expected = t.ite(c, t.extract(x, 8 * byte + 7, 8 * byte),
                                 t.extract(y, 8 * byte + 7, 8 * byte));
        assert(got == expected);
        Term raw = t.fromSolver((*solver)->mkArraySelect(
            t.solverTerm(choice), t.solverTerm(at(byte))));
        equal(raw, got);
      }
    }
    // The ninth store is beyond the scan bound; keep the exact fallback.
    Term a = left, b = right;
    for (unsigned byte = 0; byte < 9; ++byte) {
      a = t.store(a, at(byte), t.bv(42, 8));
      b = t.store(b, at(byte), t.bv(43, 8));
    }
    Term choice = t.ite(c, a, b), got = t.select(choice, at(0));
    assert(got != t.ite(c, t.bv(42, 8), t.bv(43, 8)));
    equal(got, t.ite(c, t.bv(42, 8), t.bv(43, 8)));
  }
  // A possibly aliasing newer store blocks the scan, rather than disappearing.
  Term unknown = t.symbol("unknown-index", indexSort), z = t.symbol("z", valueSort);
  Term aliased = t.ite(c, t.store(t.store(original, k, v), unknown, z),
                         t.store(t.store(other, k, w), unknown, z));
  Term got = t.select(aliased, k), stale = t.ite(c, v, w);
  assert(got != stale);
  equal(got, t.ite(t.eq(unknown, k), z, stale));
  assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(unknown, k)),
                                    t.solverTerm(t.lnot(t.eq(got, stale)))}) == camada::CheckResult::SAT);
  // Equivalent negative and wrapped displacements select the newest write.
  Term byteIndex = t.symbol("wrapped", (*solver)->mkBVSort(8));
  auto smallArrays = (*solver)->mkArraySort((*solver)->mkBVSort(8), valueSort);
  Term small = t.symbol("small", smallArrays);
  Term minus = t.sub(byteIndex, t.bv(1, 8)), plus = t.add(byteIndex, t.bv(255, 8));
  Term overlap = t.ite(c, t.store(t.store(small, plus, v), minus, z),
                          t.store(t.store(small, plus, w), minus, z));
  assert(t.select(overlap, plus) == z);
  equal(t.fromSolver((*solver)->mkArraySelect(t.solverTerm(overlap), t.solverTerm(plus))), z);

  // Distinct symbolic prefixes can denote the same object; do not skip them.
  Term objectA = t.symbol("object-a", (*solver)->mkBVSort(32));
  Term objectB = t.symbol("object-b", (*solver)->mkBVSort(32));
  Term pa = t.concat(objectA, k), pb = t.concat(objectB, k);
  auto pointerArrays = (*solver)->mkArraySort((*solver)->mkBVSort(pa.width()), valueSort);
  Term pointers = t.symbol("pointers", pointerArrays);
  Term uncertain = t.ite(c, t.store(t.store(pointers, pa, v), pb, z),
                            t.store(t.store(pointers, pa, w), pb, z));
  Term selected = t.select(uncertain, pa);
  assert(selected != stale);
  equal(selected, t.ite(t.eq(objectA, objectB), z, stale));

}
