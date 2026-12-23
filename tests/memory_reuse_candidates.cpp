// Reuse pruning must retain conditional frees while blocking occupied starts.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <cassert>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/DerivedTypes.h>
using namespace vereda;
static void aliasesAndJoins(unsigned bits) {
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  encode::Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  memory::Memory mem(t, dl);
  mem.reuseFreed = true;
  auto st = mem.initial();
  auto heap = [&](memory::State &state) {
    return mem.allocate(t.bv(8, bits), 4, t.boolean(true), true,
                        memory::Memory::Kind::Heap, &state);
  };
  auto a = heap(st), b = heap(st);
  auto g = t.symbol("alias", (*solver)->mkBoolSort());
  auto h = t.symbol("joined-free", (*solver)->mkBoolSort());
  auto before = st;
  llvm::LLVMContext context;
  mem.store(st, a, t.bv(7, 32), llvm::Type::getInt32Ty(context));
  mem.free(st, t.ite(g, a, b));
  auto joined = mem.merge({{t.land(h, g), &st},
                          {t.land(h, t.lnot(g)), &st},
                          {t.lnot(h), &before}});
  auto c = heap(joined);
  auto check = [&](encode::Term condition, camada::CheckResult expected) {
    assert((*solver)->checkSatAssuming({t.solverTerm(condition)}) == expected);
  };
  auto atA = t.eq(mem.address(c), mem.address(a));
  auto atB = t.eq(mem.address(c), mem.address(b));
  check(t.land(h, t.land(g, atA)), camada::CheckResult::SAT);
  check(t.land(h, t.land(t.lnot(g), atB)), camada::CheckResult::SAT);
  check(t.land(t.lnot(h), t.lor(atA, atB)), camada::CheckResult::UNSAT);
  check(t.land(t.lnot(g), atA), camada::CheckResult::UNSAT);
  check(t.land(g, atB), camada::CheckResult::UNSAT);
  // A restarted lifetime may coexist with a taker in the raw memory API.
  // Ending the taker's lifetime must still leave the restarted one live.
  mem.setLive(joined, a, true);
  mem.free(joined, c);
  auto d = heap(joined);
  auto tookA = t.land(h, t.land(g, atA));
  check(t.land(tookA, t.eq(mem.address(d), mem.address(a))),
        camada::CheckResult::UNSAT);
  mem.free(joined, a);
  auto e = heap(joined);
  check(t.land(tookA, t.eq(mem.address(e), mem.address(a))),
        camada::CheckResult::SAT);
}
static void zeroRequest(unsigned bits) {
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  encode::Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  memory::Memory mem(t, dl);
  mem.reuseFreed = true;
  auto st = mem.initial();
  auto heap = [&](unsigned size) {
    return mem.allocate(t.bv(size, bits), 4, t.boolean(true), true,
                        memory::Memory::Kind::Heap, &st);
  };
  // Invalid IDs can occur in provenance candidates after an invalid free.
  // They still reach the lifetime store, but cannot index the object table
  // or contribute a reusable heap start.
  mem.free(st, mem.ptr(t.bv(~0u, mem.object(mem.null()).width()), t.bv(0, bits)));
  auto zero = heap(0);
  mem.free(st, zero);
  auto larger = heap(4);
  auto same = [&](encode::Term p) {
    return t.solverTerm(t.eq(mem.address(p), mem.address(zero)));
  };
  assert((*solver)->checkSatAssuming({same(larger)}) == camada::CheckResult::SAT);
  auto reused = heap(0);
  assert((*solver)->checkSatAssuming({same(reused)}) == camada::CheckResult::SAT);
  auto next = heap(0);
  assert((*solver)->checkSatAssuming({t.solverTerm(
      t.eq(mem.address(next), mem.address(reused)))}) == camada::CheckResult::UNSAT);
}
static void growAcrossNeighbor(unsigned bits) {
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  encode::Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  memory::Memory mem(t, dl);
  mem.reuseFreed = true;
  auto st = mem.initial();
  auto heap = [&](unsigned size) {
    return mem.allocate(t.bv(size, bits), 16, t.boolean(true), true,
                        memory::Memory::Kind::Heap, &st);
  };
  auto first = heap(16), neighbor = heap(16);
  mem.free(st, first);
  auto live = st;
  auto release = t.symbol("release", (*solver)->mkBoolSort());
  mem.free(st, neighbor);
  st = mem.ite(release, st, live);
  auto larger = heap(64);
  auto near = t.eq(mem.address(neighbor), t.add(mem.address(first), t.bv(32, bits)));
  auto grew = t.land(near, t.eq(mem.address(first), mem.address(larger)));
  auto check = [&](encode::Term guard, camada::CheckResult expected) {
    assert((*solver)->checkSatAssuming({t.solverTerm(t.land(grew, guard))}) == expected);
  };
  check(t.lnot(release), camada::CheckResult::UNSAT);
  check(release, camada::CheckResult::SAT);
  auto next = heap(8);
  check(t.eq(mem.address(next), mem.address(neighbor)), camada::CheckResult::UNSAT);
}
// The first ordinary object can occur on either side of a low heap
// allocation, depending on which earlier allocations actually existed.
static void firstOrdinary(unsigned bits) {
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  encode::Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  memory::Memory mem(t, dl);
  auto present = t.symbol("present", (*solver)->mkBoolSort());
  using Kind = memory::Memory::Kind;
  auto first = mem.address(mem.allocate(t.bv(4, bits), 4, present, true, Kind::Stack));
  auto low = mem.address(mem.allocate(t.bv(4096, bits), 4, t.boolean(true), true, Kind::Heap));
  auto smallPresent = t.symbol("small-present", (*solver)->mkBoolSort());
  auto small = mem.address(mem.allocate(t.bv(4, bits), 16, smallPresent, true, Kind::Heap));
  auto last = mem.address(mem.allocate(t.bv(4, bits), 4, t.boolean(true), true, Kind::Stack));
  auto check = [&](encode::Term guard, encode::Term ordinary, unsigned address,
                   camada::CheckResult expected) {
    auto layout = t.land(t.eq(low, t.bv(16, bits)), t.eq(ordinary, t.bv(address, bits)));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.land(guard, layout))}) == expected);
  };
  // A small heap object can itself be the first ordinary placement.
  // In that case it still has to clear the previous crossing allocation.
  auto firstSmall = t.land(t.lnot(present), smallPresent);
  check(firstSmall, small, 4112, camada::CheckResult::UNSAT);
  check(firstSmall, small, 4128, camada::CheckResult::SAT);
  for (bool exists : {false, true}) {
    auto guard = exists ? present : t.lnot(present);
    auto ordinary = exists ? first : last;
    check(guard, ordinary, 4112, camada::CheckResult::UNSAT);
    check(guard, ordinary, 4116, camada::CheckResult::SAT);
  }
}

static void heterogeneous(unsigned bits) {
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  encode::Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  memory::Memory mem(t, dl);
  auto st = mem.initial();
  auto allocate = [&](unsigned n) {
    return mem.allocate(t.bv(n, bits), 4, t.boolean(true), true,
                        memory::Memory::Kind::Heap, &st);
  };
  auto a = allocate(4), b = allocate(8);
  auto g = t.symbol("small", (*solver)->mkBoolSort());
  auto p = t.ite(g, a, b);
  bool heap, scalar;
  auto same = [&](encode::Term x, encode::Term y) {
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(x, y)))}) ==
           camada::CheckResult::UNSAT);
  };
  for (unsigned n : {4, 5, 8, 9}) {
    auto bad = n <= 4 ? t.boolean(false) : n <= 8 ? g : t.boolean(true);
    same(mem.outOfBounds(p, n, heap, scalar), bad);
    same(mem.readable(st, p, n), t.lnot(bad));
  }
  mem.free(st, a);
  same(mem.freed(st, p), g);
  mem.setLive(st, a, true);
  same(mem.freed(st, p), t.boolean(false));
  mem.free(st, b);
  same(mem.freed(st, p), t.lnot(g));
}

int main() {
  for (unsigned bits : {32u, 64u}) {
    heterogeneous(bits);
    firstOrdinary(bits);
    aliasesAndJoins(bits);
    zeroRequest(bits);
    growAcrossNeighbor(bits);
    auto solver = solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    encode::Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    memory::Memory mem(t, dl);
    mem.reuseFreed = true;
    auto st = mem.initial();
    auto heap = [&](unsigned size, memory::State &state) {
      return mem.allocate(t.bv(size, bits), 4, t.boolean(true), true,
                          memory::Memory::Kind::Heap, &state);
    };
    auto small = heap(4, st);
    mem.free(st, small);
    auto large = heap(8, st);
    auto before = st;
    auto g = t.symbol("free-guard", (*solver)->mkBoolSort());
    mem.free(st, large);
    auto joined = mem.ite(g, st, before);
    auto next = heap(8, joined);
    auto same = t.eq(mem.address(next), mem.address(large));
    auto check = [&](encode::Term condition, camada::CheckResult expected) {
      assert((*solver)->checkSatAssuming({t.solverTerm(condition)}) == expected);
    };
    check(t.land(g, same), camada::CheckResult::SAT);
    check(t.land(t.lnot(g), same), camada::CheckResult::UNSAT);
    // The joined branch retains the old free, including after newer IDs
    // have been allocated, but a live taker blocks the start.
    mem.free(joined, next);
    auto again = heap(4, joined);
    check(t.land(g, t.eq(mem.address(again), mem.address(large))),
          camada::CheckResult::SAT);
    auto live = heap(4, joined);
    check(t.eq(mem.address(live), mem.address(again)), camada::CheckResult::UNSAT);
    check(t.eq(mem.address(live), mem.address(small)), camada::CheckResult::SAT);
    // Re-freeing an old handle cannot vacate either live taker.
    mem.free(joined, small);
    auto extra = heap(4, joined);
    check(t.eq(mem.address(extra), mem.address(live)), camada::CheckResult::UNSAT);
    check(t.eq(mem.address(extra), mem.address(again)), camada::CheckResult::UNSAT);
    // A smaller occupant and a later release still allow another reuse.
    auto vacant = joined;
    mem.free(vacant, extra);
    auto smaller = heap(4, vacant);
    auto largeAddress = mem.address(large);
    mem.free(vacant, smaller);
    auto largerAgain = heap(8, vacant);
    check(t.land(g, t.land(t.eq(mem.address(smaller), largeAddress),
                          t.eq(mem.address(largerAgain), largeAddress))),
          camada::CheckResult::SAT);
    mem.free(vacant, again);
    mem.free(vacant, live);
    mem.free(vacant, largerAgain);
    auto final = heap(8, vacant);
    check(t.land(g, t.eq(mem.address(final), largeAddress)), camada::CheckResult::SAT);
  }
}
