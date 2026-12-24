// Bodyless calls follow values stored in provenance arrays, with an exposed fallback for unexplained arrays.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;
using vereda::memory::Memory;

int main() {
  // Extending a cached provenance array must not widen older prefixes.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    Memory mem(t, dl);
    auto sort = (*solver)->mkBVSort(64);
    Term index = t.symbol("idx", sort);
    Term ar = t.constArray(sort, t.bv(0, 32));
    for (unsigned i = 0; i < 8; ++i)
      ar = t.store(ar, t.bv(i, 64), t.bv(i + 1, 32));
    assert(mem.mayPointInto(t.select(ar, index), 8));
    Term before = t.store(ar, t.bv(8, 64), t.bv(2, 32));
    Term after = t.store(before, t.bv(9, 64), t.bv(9, 32));
    after = t.store(after, t.bv(10, 64), t.bv(9, 32));
    assert(mem.mayPointInto(t.select(after, index), 9));
    assert(!mem.mayPointInto(t.select(before, index), 9));
    assert(mem.mayPointInto(t.select(before, index), 8));
  }

  // Scalar lookups have no byte group. Sharing a walk must neither drop
  // a sibling's private target nor leak unknown memory into the other arm.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto allocate = [&](bool exposed) {
      return mem.object(mem.allocate(t.bv(16, bits), 8, t.boolean(true), exposed));
    };
    Term x = allocate(false), y = allocate(false), z = allocate(false), other = allocate(true);
    auto sort = (*solver)->mkBVSort(bits);
    Term i = t.symbol("i", sort), j = t.symbol("j", sort);
    Term guard = t.symbol("guard", (*solver)->mkBoolSort());
    Term shared = t.store(t.constArray(sort, x), t.bv(0, bits), y);
    Term left = t.select(t.store(shared, j, z), i);
    Term unknown = t.symbol("unknown", (*solver)->mkArraySort(sort, (*solver)->mkBVSort(32)));
    Term right = t.select(t.store(unknown, i, t.select(shared, j)), j);
    Term both = t.ite(guard, left, right);
    auto reaches = [&](Term p, Term target) {
      return mem.mayPointInto(p, t.constant(target)->getZExtValue());
    };
    for (Term target : {x, y, z, other})
      assert(reaches(both, target));
    assert(!reaches(left, other));
    assert(!reaches(right, z));
    assert(reaches(right, other));
    assert(reaches(left, z));
  }

  // A shared array can be reached through different stored reads. Each
  // destination also has a private target which must stay out of the other
  // destination and out of the cached source.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto allocate = [&] { return mem.allocate(t.bv(16, bits), 8, t.boolean(true), false); };
    Term first = allocate(), second = allocate(), single = allocate();
    Term a = allocate(), b = allocate(), x = allocate(), y = allocate();
    auto sort = (*solver)->mkBVSort(bits);
    Term i = t.symbol("i", sort), j = t.symbol("j", sort);
    auto layer = [&](Term target, Term value) {
      return t.store(t.constArray(sort, mem.object(target)), t.bv(0, bits), value);
    };
    Term source = layer(a, mem.object(b));
    Term left = layer(x, t.select(source, i));
    Term right = layer(y, t.select(source, j));
    Term guard = t.symbol("guard", (*solver)->mkBoolSort());
    auto set = [&](Term root, Term prov) {
      uint64_t id = t.constant(mem.object(root))->getZExtValue();
      st.known.set({id, 0}, {t.bv(0, 8), prov});
    };
    set(first, t.ite(guard, t.select(left, i), t.select(right, j)));
    set(second, t.ite(guard, t.select(left, j), t.select(right, i)));
    set(single, t.select(left, t.symbol("k", sort)));
    for (Term root : {first, second, single}) {
      auto reachable = mem.loopCallObjects(st, {root});
      for (Term target : {a, b, x})
        assert(llvm::is_contained(reachable, target));
      assert(llvm::is_contained(reachable, y) == (root != single));
    }
  }

  // A later store through the same symbolic index hides the old target
  // even under a long chain of distinct newer indices. At a join it must
  // do so on both paths. Exercise multiple bitmap words and partial joins.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto allocate = [&] { return mem.allocate(t.bv(4096, bits), 8, t.boolean(true)); };
    Term root = allocate(), old = allocate(), other = allocate(), now = allocate();
    Term index = t.symbol("index", (*solver)->mkBVSort(bits));
    auto at = [&](unsigned i) { return mem.advance(root, t.add(index, t.bv(i, bits))); };
    Term initial = st.prov;
    for (unsigned i = 0; i < 1025; ++i)
      initial = t.store(initial, at(i), mem.object(old));
    Term g = t.symbol("guard", (*solver)->mkBoolSort());
    Term left = t.store(initial, at(0), mem.object(now));
    Term right = t.store(initial, at(0), mem.object(other));
    Term both = t.ite(g, left, right), partial = t.ite(g, left, initial);
    for (Term branch : {left, both, partial}) {
      st.prov = branch;
      for (unsigned i = 1; i < 1025; ++i)
        st.prov = t.store(st.prov, at(i), mem.object(now));
      auto reachable = mem.loopCallObjects(st, {root});
      assert(llvm::is_contained(reachable, now));
      assert(llvm::is_contained(reachable, old) == (branch == partial));
      assert(llvm::is_contained(reachable, other) == (branch == both));
    }
  }

  // Resolving a possible overwrite needs the copied pointer targets but
  // must leave the source data lazy until a byte is actually loaded.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto allocate = [&] { return mem.allocate(t.bv(16, bits), 8, t.boolean(true), false); };
    Term src = allocate(), dst = allocate(), old = allocate(), now = allocate();
    mem.own(st, src);
    mem.own(st, dst);
    auto sort = (*solver)->mkBVSort(bits);
    unsigned reads = 0;
    Term data = t.lambda((*solver)->mkArraySort(sort, (*solver)->mkBVSort(8)), "source",
                         [&](Term) {
                           ++reads;
                           return t.bv(42, 8);
                         });
    auto set = [&](Term p, Term bytes, Term target) {
      uint64_t id = t.constant(mem.object(p))->getZExtValue();
      Term prov = t.store(t.constArray(sort, t.bv(-1, 32)), t.bv(0, bits), mem.object(target));
      st.separate.set({id, 0}, {bytes, prov});
    };
    set(src, data, now);
    set(dst, t.constArray(sort, t.bv(17, 8)), old);
    Term len = t.symbol("len", sort);
    mem.copy(st, dst, src, len, std::nullopt);
    auto targets = mem.loopCallObjects(st, {dst});
    assert(llvm::is_contained(targets, old));
    assert(llvm::is_contained(targets, now));
    assert(reads == 0);
    Term byte = mem.load(st, dst, llvm::Type::getInt8Ty(ctx));
    assert(reads > 0);
    Term expected = t.ite(t.eq(len, t.bv(0, bits)), t.bv(17, 8), t.bv(42, 8));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(byte, expected)))}) ==
           camada::CheckResult::UNSAT);
  }

  // One copy can update two owned arrays. At the same displacement
  // both read the old source, but only the selected destination changes.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto allocate = [&] {
      Term p = mem.allocate(t.bv(16, bits), 8, t.boolean(true), false);
      mem.own(st, p);
      return p;
    };
    Term src = allocate(), a = allocate(), b = allocate();
    Term x = allocate(), y = allocate(), z = allocate();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    mem.store(st, src, x, ptr);
    mem.store(st, a, y, ptr);
    mem.store(st, b, z, ptr);
    Term first = t.symbol("first", (*solver)->mkBoolSort());
    mem.copy(st, t.ite(first, a, b), src, t.bv(bits / 8, bits), std::nullopt);
    mem.store(st, src, y, ptr);
    auto check = [&](Term p, Term expected) {
      Term actual = mem.load(st, p, ptr);
      Term wrong = t.lnot(t.eq(actual, expected));
      assert((*solver)->checkSatAssuming({t.solverTerm(wrong)}) == camada::CheckResult::UNSAT);
    };
    check(a, t.ite(first, x, y));
    check(b, t.ite(first, z, x));
  }

  // The same full-pointer provenance array can feed multiple partitions.
  // Each owner must see its own edges, including a shared-memory owner
  // when the array also backs the unpartitioned state.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto allocate = [&] { return mem.allocate(t.bv(16, bits), 8, t.boolean(true)); };
    Term a = allocate(), b = allocate(), c = allocate();
    Term x = allocate(), y = allocate(), z = allocate();
    Term prov = t.store(st.prov, a, mem.object(x));
    prov = t.store(prov, b, mem.object(y));
    prov = t.store(prov, c, mem.object(z));
    for (Term owner : {a, b})
      st.separate.set({t.constant(mem.object(owner))->getZExtValue(), 0}, {st.data, prov});
    auto check = [&](Term owner, Term target) {
      auto reachable = mem.loopCallObjects(st, {owner});
      assert(reachable.size() == 2 && llvm::is_contained(reachable, target));
    };
    check(a, x);
    check(b, y);
    assert(mem.loopCallObjects(st, {c}).size() == 1);
    // Two copies share the snapshot. Replacing the live partitions
    // must leave each copy with exactly its own source's targets.
    Term first = allocate(), second = allocate();
    mem.own(st, first);
    mem.own(st, second);
    mem.copy(st, first, a, t.bv(16, bits), std::nullopt);
    mem.copy(st, second, b, t.bv(16, bits), std::nullopt);
    for (Term owner : {a, b})
      st.separate.set({t.constant(mem.object(owner))->getZExtValue(), 0}, {st.data, st.prov});
    check(first, x);
    check(second, y);
    st.prov = prov;
    check(c, z);
  }

  for (unsigned bits : {32u, 64u})
    for (unsigned shape = 0; shape < 6; ++shape) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      auto st = mem.initial();
      auto allocate = [&](bool exposed = true) {
        return mem.allocate(t.bv(16, bits), 8, t.boolean(true), exposed);
      };
      Term root = allocate(), a = allocate(shape != 3 && shape != 4), b = allocate(shape != 3 && shape != 4);
      Term unrelated = allocate(), privateUnrelated = allocate(false);
      Term filled = allocate();
      if (shape == 3) {
        mem.own(st, a);
        mem.own(st, b);
      }
      unsigned objBits = mem.object(a).width();
      auto indexSort = (*solver)->mkBVSort(bits);
      Term index = t.symbol("index", indexSort);
      Term intProv = t.bv(-1, objBits);
      Term array = t.constArray(indexSort, intProv);
      if (shape == 2 || shape == 5)
        array = t.symbol("unknown",
                         (*solver)->mkArraySort(indexSort, (*solver)->mkBVSort(objBits)));
      array = t.store(array, t.bv(0, bits), mem.object(a));
      array = t.store(array, t.bv(1, bits), mem.object(b));
      if (shape == 1)
        array = t.ite(t.symbol("choice", (*solver)->mkBoolSort()), array,
                      t.constArray(indexSort, mem.object(filled)));
      // On a cold miss the long prefix must contribute its own ID and
      // still reach both private IDs in shape 4. Only the unexplained
      // base in shape 5 needs the exposed-object fallback.
      if (shape >= 4)
        for (unsigned i = 2; i < (shape == 4 ? 65536u : 300u); ++i)
          array = t.store(array, t.bv(i, bits), mem.object(filled));
      Term provenance = t.select(array, index);
      uint64_t rootId = t.constant(mem.object(root))->getZExtValue();
      uint64_t unrelatedId = t.constant(mem.object(unrelated))->getZExtValue();
      uint64_t aId = t.constant(mem.object(a))->getZExtValue();
      uint64_t bId = t.constant(mem.object(b))->getZExtValue();
      st.known.set({aId, 0}, {t.bv(17, 8), intProv});
      st.known.set({bId, 0}, {t.bv(23, 8), intProv});
      st.known.set({rootId, 0}, {t.bv(0, 8), provenance});
      st.known.set({unrelatedId, 0}, {t.bv(42, 8), intProv});
      uint64_t filledId = t.constant(mem.object(filled))->getZExtValue();
      st.known.set({filledId, 0}, {t.bv(31, 8), intProv});
      uint64_t privateId = t.constant(mem.object(privateUnrelated))->getZExtValue();
      st.known.set({privateId, 0}, {t.bv(57, 8), intProv});
      mem.havocCall(st, {root}, {}, true);
      auto *byte = llvm::Type::getInt8Ty(ctx);
      for (auto [target, old] : {std::pair{a, 17u}, std::pair{b, 23u}}) {
        Term changed = t.lnot(t.eq(mem.load(st, target, byte), t.bv(old, 8)));
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) == camada::CheckResult::SAT);
      }
      if (shape == 1 || shape == 4) {
        Term changed = t.lnot(t.eq(mem.load(st, filled, byte), t.bv(31, 8)));
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) == camada::CheckResult::SAT);
      }
      Term loaded = mem.load(st, unrelated, byte);
      Term changed = t.lnot(t.eq(loaded, t.bv(42, 8)));
      if (shape < 2 || shape == 3 || shape == 4)
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) ==
               camada::CheckResult::UNSAT);
      else
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) ==
               camada::CheckResult::SAT);
      Term privateChanged = t.lnot(t.eq(mem.load(st, privateUnrelated, byte), t.bv(57, 8)));
      assert((*solver)->checkSatAssuming({t.solverTerm(privateChanged)}) ==
             camada::CheckResult::UNSAT);
    }
}
