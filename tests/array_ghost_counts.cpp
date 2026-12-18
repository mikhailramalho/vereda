// Exact ghost updates and conservative loss of certificates.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>

int main() {
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    vereda::encode::Terms t(**solver);
    llvm::LLVMContext context;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto st = mem.initial();
    auto *word = llvm::Type::getInt32Ty(context);
    auto base = mem.allocate(t.bv(16, bits), 4, t.boolean(true), false);
    auto certify = [&] {
      vereda::memory::State::PredicateCount g{
          1, base, t.bv(0, bits), t.bv(0, 32), t.boolean(true), word, {17}};
      g.refresh(st);
      st.predicateCounts = {g};
    };
    auto equal = [&](auto x, auto y) {
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(x, y)))}) ==
             camada::CheckResult::UNSAT);
    };
    certify();
    mem.store(st, base, t.bv(0, 32), word, 17);
    assert(st.predicateCounts.size() == 1);
    equal(st.predicateCounts[0].count, t.bv(1, 32));
    equal(st.predicateCounts[0].end, t.bv(4, bits));
    // Replacing a counted zero subtracts its previous contribution.
    mem.store(st, base, t.bv(5, 32), word, 17);
    equal(st.predicateCounts[0].count, t.bv(0, 32));
    auto left = st, right = st;
    mem.store(left, mem.advance(base, t.bv(4, bits)), t.bv(0, 32), word, 17);
    mem.store(right, mem.advance(base, t.bv(4, bits)), t.bv(3, 32), word, 17);
    auto choose = t.symbol("ghost.choose", (*solver)->mkBoolSort());
    st = mem.ite(choose, left, right);
    assert(st.predicateCounts.size() == 1);
    equal(st.predicateCounts[0].count, t.ite(choose, t.bv(1, 32), t.bv(0, 32)));
    // An unregistered store drops the certificate even at a known address.
    mem.store(st, base, t.bv(0, 32), word);
    assert(st.predicateCounts.empty());
    st = mem.ite(choose, st, right);
    assert(st.predicateCounts.empty());
    certify();
    // A hole cannot silently extend the counted prefix.
    mem.store(st, mem.advance(base, t.bv(8, bits)), t.bv(0, 32), word, 17);
    equal(st.predicateCounts[0].valid, t.boolean(false));
    certify();
    mem.havocHeader(st, {base}, false, 0, false);
    assert(st.predicateCounts.empty());
  }
}
