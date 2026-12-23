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
    auto q = mem.allocate(t.bv(8, bits), 4, t.boolean(true));
    auto h = t.symbol("other", (*solver)->mkBoolSort());
    auto sameSize = t.ite(g, p, q);
    assert(t.isTrue(mem.readable(st, sameSize, 8)));
    equivalent(mem.readable(st, t.ite(h, sameSize, mem.null()), 8), h);
    equivalent(mem.readable(st, t.ite(g, p, absent), 8), g);
    // An opaque id may also name something outside the exposed set.
    auto id = t.symbol("unknown", (*solver)->mkBVSort(32));
    auto unknown = mem.ptr(id, t.bv(0, bits));
    equivalent(mem.readable(st, unknown, 8),
               t.lor(t.eq(id, mem.object(p)), t.eq(id, mem.object(q))));
    // A common size bound can be valid only on the current path. An
    // unresolved size or offset on a later path must restore the choice.
    auto len = t.symbol("length", (*solver)->mkBVSort(bits));
    auto dynamic = mem.allocate(len, 4, t.boolean(true));
    auto varying = mem.advance(t.ite(g, p, dynamic), off);
    auto at = mem.offset(varying);
    mem.known = [&](const encode::Term &x) -> std::optional<encode::Terms::Bounds> {
      if (x == len)
        return encode::Terms::Bounds{12, 16, 12, 16};
      if (x == at)
        return encode::Terms::Bounds{0, 4, 0, 4};
      return {};
    };
    assert(mem.readable(st, varying, 4) == t.ule(at, t.bv(4, bits)));
    mem.known = {};
    auto fits = t.land(t.ule(t.bv(4, bits), len), t.ule(at, t.sub(len, t.bv(4, bits))));
    equivalent(mem.readable(st, varying, 4), t.ite(g, t.ule(at, t.bv(4, bits)), fits));
    auto raw = mem.fromAddress(t.bv(4096, bits));
    assert(t.isFalse(mem.readable(st, raw, 4)));
    mem.free(st, p);
    assert(t.isFalse(mem.readable(st, p, 4)));
    assert(t.isTrue(mem.readable(before, p, 4)));
    auto joined = mem.ite(g, st, before);
    equivalent(mem.readable(joined, p, 4), t.lnot(g));
    auto local = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    equivalent(mem.readable(st, sameSize, 8), t.lnot(g));
    equivalent(mem.readable(st, t.ite(g, local, q), 8), t.lnot(g));
    auto alive = st;
    mem.setLive(st, local, false);
    assert(t.isFalse(mem.readable(st, local, 4)));
    assert(t.isTrue(mem.readable(alive, local, 4)));
    mem.setLive(st, local, true);
    assert(t.isTrue(mem.readable(st, local, 4)));
  }
}
