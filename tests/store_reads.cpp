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
  // Conditional updates over a common base, in either orientation. The
  // second store either misses modulo 2^64 or may alias the first.
  Term j = t.symbol("j", indexSort);
  for (bool reversed : {false, true}) {
    auto update = [&](Term last, Term at) {
      Term stores = t.store(t.store(original, k, v), last, w);
      Term choice = reversed ? t.ite(c, original, stores) : t.ite(c, stores, original);
      Term result = t.select(choice, at);
      equal(result, t.fromSolver((*solver)->mkArraySelect(t.solverTerm(choice), t.solverTerm(at))));
      return result;
    };
    Term next = t.add(k, t.bv(1, 64));
    Term oldValue = t.select(original, k);
    Term expected = reversed ? t.ite(c, oldValue, v) : t.ite(c, v, oldValue);
    assert(update(next, k) == expected);
    Term prior = t.sub(k, t.bv(1, 64));
    assert(update(next, prior) == t.select(original, prior));
    assert(update(j, k) != expected);
  }
  // Different constant arms fold all the way through a comparison.
  Term flags = t.ite(c, t.store(a, k, t.bv(1, 32)), t.store(other, k, t.bv(0, 32)));
  assert(t.eq(t.select(flags, k), t.bv(1, 32)) == c);

  // An unrelated outer write must not hide a different-valued inner choice.
  Term d = t.symbol("d", (*solver)->mkBoolSort());
  Term inner = t.ite(c, t.store(original, t.bv(700, 64), v),
                        t.store(other, t.bv(700, 64), w));
  Term outer = t.ite(d, t.store(inner, t.bv(701, 64), t.bv(41, 32)), inner);
  Term chosenValue = t.ite(c, v, w);
  assert(t.select(outer, t.bv(700, 64)) == chosenValue);
  equal(t.fromSolver((*solver)->mkArraySelect(t.solverTerm(outer),
                                            t.solverTerm(t.bv(700, 64)))), chosenValue);

  // A nested choice guarded by a product stays in the array.
  Term costly = t.ult(t.mul(v, w), v);
  Term guarded = t.ite(costly, t.store(original, t.bv(700, 64), v),
                               t.store(other, t.bv(700, 64), w));
  Term wrapped = t.ite(d, t.store(guarded, t.bv(701, 64), w), guarded);
  Term read = t.select(wrapped, t.bv(700, 64));
  Term value = t.ite(costly, v, w);
  assert(read != value);
  equal(read, value);

  // Unchanged reads do not expose a nonlinear guard, even below a join
  // whose arms share the same array past unrelated stores.
  Term common = t.store(original, t.bv(710, 64), v);
  Term unchanged = t.ite(costly, t.store(common, t.bv(711, 64), w),
                                  t.store(common, t.bv(712, 64), w));
  Term envelope = t.ite(d, t.store(unchanged, t.bv(713, 64), w), unchanged);
  assert(t.select(envelope, t.bv(710, 64)) == v);
  equal(t.fromSolver((*solver)->mkArraySelect(t.solverTerm(envelope),
                                            t.solverTerm(t.bv(710, 64)))), v);

  // Shared tails below several joins must not consume the read budget
  // exponentially. All stores here miss the requested index.
  Term layered = envelope;
  for (unsigned depth = 0; depth < 8; ++depth) {
    Term guard = t.symbol("layer-" + std::to_string(depth), (*solver)->mkBoolSort());
    layered = t.ite(guard, t.store(layered, t.bv(720 + depth, 64), w), layered);
  }
  assert(t.select(layered, t.bv(710, 64)) == v);

  // A symbolic store can alias the byte and must remain a barrier.
  Term barrier = t.store(common, k, w);
  Term hidden = t.ite(d, t.store(barrier, t.bv(714, 64), v), barrier);
  Term maybeChanged = t.select(hidden, t.bv(710, 64));
  assert(maybeChanged != v);
  equal(maybeChanged, t.ite(t.eq(k, t.bv(710, 64)), w, v));

  // A symbolic barrier prevents a scalar fold. A join writing other
  // indices must still share the select, even under an arithmetic guard.
  Term at = t.bv(710, 64);
  Term beforeJoin = t.select(barrier, at);
  Term afterJoin = t.ite(costly, t.store(barrier, t.bv(711, 64), v),
                                t.store(barrier, t.bv(712, 64), w));
  assert(t.select(afterJoin, at) == beforeJoin);
  equal(t.fromSolver((*solver)->mkArraySelect(t.solverTerm(afterJoin), t.solverTerm(at))),
        beforeJoin);

  // Without an earlier read, keep the join as the solver array. A later
  // read of the barrier alone still has a distinct, equivalent select.
  Term fresh = t.bv(709, 64);
  Term first = t.select(afterJoin, fresh);
  Term later = t.select(barrier, fresh);
  assert(first != later);
  equal(first, later);

  // Joined bytes recover the original word and its conditional assignment.
  auto byteArrays = (*solver)->mkArraySort(indexSort, (*solver)->mkBVSort(8));
  for (unsigned bits : {32u, 64u}) {
    Term x = t.symbol("nested-x-" + std::to_string(bits), (*solver)->mkBVSort(bits));
    Term y = t.symbol("nested-y-" + std::to_string(bits), (*solver)->mkBVSort(bits));
    // A flush can store the low byte as the array default. Recover
    // the same guard for that byte as for the explicitly stored bytes.
    auto flushed = [&](Term value) {
      Term arr = t.constArray(indexSort, t.extract(value, 7, 0));
      for (unsigned byte = 1; byte < bits / 8; ++byte)
        arr = t.store(arr, t.bv(byte, 64), t.extract(value, 8 * byte + 7, 8 * byte));
      return arr;
    };
    Term merged = t.ite(c, flushed(x), flushed(y));
    Term recovered;
    for (unsigned byte = 0; byte < bits / 8; ++byte) {
      Term at = t.bv(byte, 64);
      Term part = t.select(merged, at);
      equal(part, t.fromSolver((*solver)->mkArraySelect(t.solverTerm(merged), t.solverTerm(at))));
      recovered = recovered ? t.concat(part, recovered) : part;
    }
    assert(recovered == t.ite(c, x, y));

    Term bytes = t.symbol("nested-bytes-" + std::to_string(bits), byteArrays);
    Term a = bytes, b = bytes;
    for (unsigned byte = 0; byte < bits / 8; ++byte) {
      a = t.store(a, t.bv(byte, 64), t.extract(x, 8 * byte + 7, 8 * byte));
      b = t.store(b, t.bv(byte, 64), t.extract(y, 8 * byte + 7, 8 * byte));
    }
    Term joined = t.ite(c, a, b);
    Term outer = t.ite(d, t.store(joined, t.bv(16, 64), t.bv(42, 8)), joined);
    Term word;
    for (unsigned byte = 0; byte < bits / 8; ++byte) {
      Term read = t.select(outer, t.bv(byte, 64));
      Term raw = t.fromSolver((*solver)->mkArraySelect(t.solverTerm(outer),
                                                     t.solverTerm(t.bv(byte, 64))));
      equal(read, raw);
      word = word ? t.concat(read, word) : read;
    }
    assert(word == t.ite(c, x, y));
    Term changed = t.ite(d, word, t.bv(-2, bits));
    equal(t.ite(d, t.eq(changed, word), t.boolean(true)), t.boolean(true));

    // An unknown intervening index may alias the read; keep an exact fallback.
    Term barrier = t.ite(d, t.store(joined, k, t.bv(43, 8)), joined);
    Term read = t.select(barrier, t.bv(0, 64));
    Term raw = t.fromSolver((*solver)->mkArraySelect(t.solverTerm(barrier),
                                                   t.solverTerm(t.bv(0, 64))));
    equal(read, raw);
    assert(read != t.extract(word, 7, 0));
  }

  // Shared tails fit in the common budget when each is visited once.
  Term deep = t.store(original, t.bv(700, 64), v);
  for (unsigned i = 0; i < 32; ++i) {
    Term guard = t.symbol("nested-guard-" + std::to_string(i), (*solver)->mkBoolSort());
    deep = t.ite(guard, t.store(deep, t.bv(701, 64), v),
                        t.store(deep, t.bv(702, 64), w));
  }
  Term bounded = t.select(deep, t.bv(700, 64));
  assert(bounded == v);
  assert(t.select(deep, t.bv(700, 64)) == bounded);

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
