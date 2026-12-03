// Pointer loads use only choices settled by their own path, within a fixed budget.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>
#include <cstdio>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term a = mem.allocate(t.bv(32, bits), 8, t.boolean(true));
    Term b = mem.allocate(t.bv(32, bits), 8, t.boolean(true));
    Term slot = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true));
    Term p = mem.advance(a, t.bv(4, bits));
    Term q = mem.advance(b, t.bv(12, bits));
    Term g = t.symbol("g", (*solver)->mkBoolSort());
    Term h = t.symbol("h", (*solver)->mkBoolSort());
    unsigned caseNo = 0;
    auto check = [&](Term value, Term guard, Term expected = {}) {
      ++caseNo;
      mem.setContext(t.boolean(true));
      mem.store(st, slot, value, ptr);
      auto saved = st;
      mem.setContext(guard);
      Term loaded = mem.load(st, slot, ptr);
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
    check(choice, g, p);
    check(choice, t.lnot(g), q);
    check(choice, h);
    check(t.ite(g, p, mem.null()), g, p);
    check(t.ite(g, p, mem.null()), t.lnot(g), mem.null());
    Term nested = t.ite(g, t.ite(h, p, q), mem.null());
    check(nested, t.land(g, h));
    check(nested, t.land(g, t.lnot(h)));
    check(nested, t.lnot(g));
    // Recovering g's object must not also reshape offsets chosen by h.
    Term off = t.ite(h, t.bv(4, bits), t.bv(12, bits));
    check(mem.advance(t.ite(g, a, b), off), t.land(g, h), mem.advance(a, off));
    // An exhausted traversal budget loses folding, never a possible value.
    Term deep = p, guard = t.boolean(true);
    for (unsigned i = 0; i < 40; ++i) {
      Term c = t.symbol("c" + std::to_string(i), (*solver)->mkBoolSort());
      deep = t.ite(c, deep, q);
      guard = t.land(guard, c);
    }
    check(deep, guard);
  }
}
