// Pointer loads use only choices settled by their own path, within a fixed budget.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>
#include <cstdio>

using vereda::encode::Term;
using vereda::encode::Terms;
using vereda::memory::Memory;

int main() {
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term a = mem.allocate(t.bv(32, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    Term b = mem.allocate(t.bv(64, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    Term slot = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true));
    Term p = mem.advance(a, t.bv(4, bits));
    Term q = mem.advance(b, t.bv(12, bits));
    Term g = t.symbol("g", (*solver)->mkBoolSort());
    Term h = t.symbol("h", (*solver)->mkBoolSort());
    unsigned caseNo = 0;
    auto check = [&](Term value, Term guard, Term expected = {}, bool preserve = false) {
      ++caseNo;
      mem.setContext(t.boolean(true));
      mem.store(st, slot, value, ptr);
      Term original = preserve ? mem.load(st, slot, ptr) : Term();
      auto saved = st;
      mem.setContext(guard);
      Term loaded = mem.load(st, slot, ptr);
      if (preserve)
        assert(loaded == original);
      if (expected && loaded != expected) {
        std::fprintf(stderr, "Pointer case %u width %u did not fold\n", caseNo, bits);
        assert(loaded == expected);
      }
      auto differs = (*solver)->mkNot(
          (*solver)->mkEqual(t.solverTerm(loaded), t.solverTerm(value)));
      assert((*solver)->checkSatAssuming({t.solverTerm(guard), differs}) ==
             camada::CheckResult::UNSAT);
      // Returning to an unconditioned snapshot must not reuse a path-local result.
      mem.setContext(t.boolean(true));
      Term again = mem.load(saved, slot, ptr);
      assert((*solver)->checkSatAssuming({(*solver)->mkNot(
                 (*solver)->mkEqual(t.solverTerm(again), t.solverTerm(value)))}) ==
             camada::CheckResult::UNSAT);
    };
    Term choice = t.ite(g, p, q);
    check(choice, g);
    check(choice, t.lnot(g));
    check(choice, h);
    check(t.ite(g, p, mem.null()), g, p);
    check(t.ite(g, p, mem.null()), t.lnot(g), mem.null());
    Term nested = t.ite(g, t.ite(h, p, q), mem.null());
    check(nested, t.land(g, h));
    check(nested, t.land(g, t.lnot(h)));
    check(nested, t.lnot(g));
    // Joins of different objects keep their terms, including an offset's guard.
    Term off = t.ite(h, t.bv(4, bits), t.bv(12, bits));
    check(mem.advance(t.ite(g, a, b), off), t.land(g, h), {}, true);
    check(t.ite(g, mem.advance(a, off), mem.null()), t.land(g, h));
    for (auto kind : {Memory::Kind::Static, Memory::Kind::Stack}) {
      Term local = mem.allocate(t.bv(32, bits), 8, t.boolean(true), true, kind);
      check(t.ite(g, local, mem.null()), g, local);
    }
    // Distinct offsets keep this chain longer than the provenance recovery limit.
    Term deep = p, guard = t.boolean(true);
    for (unsigned i = 0; i < 40; ++i) {
      Term c = t.symbol("c" + std::to_string(i), (*solver)->mkBoolSort());
      deep = t.ite(c, deep, mem.advance(b, t.bv(i, bits)));
      guard = t.land(guard, c);
    }
    check(deep, guard);
  }
}
