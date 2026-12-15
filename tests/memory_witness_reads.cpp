// Witness reads need positive evidence of live storage in their own snapshot.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <cassert>
using namespace vereda;
int main() {
  for (unsigned bits : {32u, 64u}) {
    auto solver = solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    encode::Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    memory::Memory mem(t, dl);
    auto st = mem.initial();
    auto equivalent = [&](encode::Term a, encode::Term b) {
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(a, b)))}) ==
             camada::CheckResult::UNSAT);
    };
    auto p = mem.allocate(t.bv(8, bits), 4, t.boolean(true), true,
                          memory::Memory::Kind::Heap);
    auto before = st;
    assert(t.isTrue(mem.readable(st, p, 8)));
    assert(t.isFalse(mem.readable(st, mem.null(), 4)));
    assert(t.isFalse(mem.readable(st, mem.advance(p, t.bv(8, bits)), 4)));
    assert(t.isFalse(mem.readable(st, mem.advance(p, t.bv(-1, bits)), 4)));
    assert(t.isFalse(mem.readable(st, p, 9)));
    if (bits == 32)
      assert(t.isFalse(mem.readable(st, p, uint64_t(1) << 32)));
    auto off = t.symbol("offset", (*solver)->mkBVSort(bits));
    equivalent(mem.readable(st, mem.advance(p, off), 4), t.ule(off, t.bv(4, bits)));
    auto g = t.symbol("path", (*solver)->mkBoolSort());
    equivalent(mem.readable(st, t.ite(g, p, mem.null()), 4), g);
    auto absent = mem.allocate(t.bv(8, bits), 4, t.boolean(false));
    assert(t.isFalse(mem.readable(st, absent, 4)));
    auto raw = mem.fromAddress(t.bv(4096, bits));
    assert(t.isFalse(mem.readable(st, raw, 4)));
    mem.free(st, p);
    assert(t.isFalse(mem.readable(st, p, 4)));
    assert(t.isTrue(mem.readable(before, p, 4)));
    auto joined = mem.ite(g, st, before);
    equivalent(mem.readable(joined, p, 4), t.lnot(g));
    auto local = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    auto alive = st;
    mem.setLive(st, local, false);
    assert(t.isFalse(mem.readable(st, local, 4)));
    assert(t.isTrue(mem.readable(alive, local, 4)));
    mem.setLive(st, local, true);
    assert(t.isTrue(mem.readable(st, local, 4)));
  }
}
