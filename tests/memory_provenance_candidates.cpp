// Bodyless calls follow values stored in provenance arrays, with a bounded fallback.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;
using vereda::memory::Memory;

int main() {
  for (unsigned bits : {32u, 64u})
    for (unsigned shape = 0; shape < 4; ++shape) {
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
      Term root = allocate(), a = allocate(shape != 3), b = allocate(shape != 3);
      Term unrelated = allocate();
      if (shape == 3) {
        mem.own(st, a);
        mem.own(st, b);
      }
      unsigned objBits = mem.object(a).width();
      auto indexSort = (*solver)->mkBVSort(bits);
      Term index = t.symbol("index", indexSort);
      Term intProv = t.bv(-1, objBits);
      Term array = t.constArray(indexSort, intProv);
      if (shape == 2)
        array = t.symbol("unknown",
                         (*solver)->mkArraySort(indexSort, (*solver)->mkBVSort(objBits)));
      array = t.store(array, t.bv(0, bits), mem.object(a));
      array = t.store(array, t.bv(1, bits), mem.object(b));
      if (shape == 1)
        array = t.ite(t.symbol("choice", (*solver)->mkBoolSort()), array,
                      t.constArray(indexSort, mem.object(b)));
      if (shape == 3)
        for (unsigned i = 2; i < 300; ++i)
          array = t.store(array, t.bv(i, bits), mem.object(a));
      Term provenance = t.select(array, index);
      uint64_t rootId = t.constant(mem.object(root))->getZExtValue();
      uint64_t unrelatedId = t.constant(mem.object(unrelated))->getZExtValue();
      uint64_t aId = t.constant(mem.object(a))->getZExtValue();
      uint64_t bId = t.constant(mem.object(b))->getZExtValue();
      st.known.set({aId, 0}, {t.bv(17, 8), intProv});
      st.known.set({bId, 0}, {t.bv(23, 8), intProv});
      st.known.set({rootId, 0}, {t.bv(0, 8), provenance});
      st.known.set({unrelatedId, 0}, {t.bv(42, 8), intProv});
      mem.havocCall(st, {root}, {}, true);
      auto *byte = llvm::Type::getInt8Ty(ctx);
      for (auto [target, old] : {std::pair{a, 17u}, std::pair{b, 23u}}) {
        Term changed = t.lnot(t.eq(mem.load(st, target, byte), t.bv(old, 8)));
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) == camada::CheckResult::SAT);
      }
      Term loaded = mem.load(st, unrelated, byte);
      Term changed = t.lnot(t.eq(loaded, t.bv(42, 8)));
      if (shape < 2)
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) ==
               camada::CheckResult::UNSAT);
      else if (shape == 2)
        assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) ==
               camada::CheckResult::SAT);
    }
  // Exposure proofs survive unrelated allocations but not reused object IDs.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto allocate = [&](bool exposed = true) {
      return mem.allocate(t.bv(16, bits), 8, t.boolean(true), exposed);
    };
    Term root = allocate(), visible = allocate();
    auto mark = mem.markObjects();
    uint64_t epoch = t.constraintsEpoch();
    Term tail = allocate();
    unsigned objBits = mem.object(tail).width();
    auto indexSort = (*solver)->mkBVSort(bits);
    Term array = t.constArray(indexSort, t.bv(-1, objBits));
    array = t.store(array, t.bv(0, bits), mem.object(tail));
    for (unsigned i = 1; i < 300; ++i)
      array = t.store(array, t.bv(i, bits), mem.object(visible));
    Term prov = t.select(array, t.symbol("rollback_index", indexSort));
    uint64_t rootId = t.constant(mem.object(root))->getZExtValue();
    auto initial = [&] {
      auto st = mem.initial();
      st.known.set({rootId, 0}, {t.bv(0, 8), prov});
      return st;
    };
    auto old = initial();
    mem.havocCall(old, {root}, {}, true); // cache the all-exposed tail
    Term unrelated = allocate(false);
    auto st = initial();
    uint64_t unrelatedId = t.constant(mem.object(unrelated))->getZExtValue();
    st.known.set({unrelatedId, 0}, {t.bv(42, 8), t.bv(-1, objBits)});
    mem.havocCall(st, {root}, {}, true);
    auto *byte = llvm::Type::getInt8Ty(ctx);
    assert((*solver)->checkSatAssuming({t.solverTerm(
               t.lnot(t.eq(mem.load(st, unrelated, byte), t.bv(42, 8))))}) ==
           camada::CheckResult::UNSAT);
    assert(t.constraintsEpoch() == epoch);
    mem.rollbackObjects(mark);
    Term reused = allocate(false);
    assert(mem.object(reused) == mem.object(tail));
    auto again = initial();
    mem.own(again, reused);
    uint64_t reusedId = t.constant(mem.object(reused))->getZExtValue();
    again.known.set({reusedId, 0}, {t.bv(23, 8), t.bv(-1, objBits)});
    mem.havocCall(again, {root}, {}, true);
    assert((*solver)->checkSatAssuming({t.solverTerm(
               t.lnot(t.eq(mem.load(again, reused, byte), t.bv(23, 8))))}) ==
           camada::CheckResult::SAT);
  }

}
