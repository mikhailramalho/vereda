// Concrete forwarding marks intersect at joins and exclude unrecorded writes.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/DerivedTypes.h>
#include <cassert>
using namespace vereda;
int main() {
  for (unsigned bits : {32u, 64u}) {
    auto solver = solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    encode::Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    llvm::LLVMContext ctx;
    memory::Memory mem(t, dl);
    auto st = mem.initial();
    auto p = mem.allocate(t.bv(8, bits), 4, t.boolean(true));
    auto q = mem.allocate(t.bv(8, bits), 4, t.boolean(true));
    mem.beginSCForwarding(st);
    assert(mem.scForwarding(st, p));
    assert(!mem.scForwarding(st, mem.null()));
    auto initial = st;
    auto fresh = mem.allocate(t.bv(8, bits), 4, t.boolean(true));
    assert(!mem.scForwarding(st, fresh));
    mem.copy(st, fresh, p, 8); // byval-style implicit copy
    assert(!mem.scForwarding(st, fresh));
    mem.store(st, p, t.bv(9, 32), llvm::Type::getInt32Ty(ctx));
    assert(!mem.scForwarding(st, p));
    assert(mem.scForwarding(st, q));
    auto branch = t.symbol("branch", (*solver)->mkBoolSort());
    auto joined = mem.ite(branch, st, initial);
    assert(!mem.scForwarding(joined, p));
    assert(mem.scForwarding(joined, q));
    auto wider = initial;
    mem.beginSCForwarding(wider);
    assert(mem.scForwarding(wider, fresh));
    auto intersected = mem.ite(branch, wider, initial);
    assert(!mem.scForwarding(intersected, fresh));
    assert(mem.scForwarding(intersected, p));
    auto index = t.symbol("object", (*solver)->mkBVSort(32));
    assert(!mem.scForwarding(initial, mem.ptr(index, t.bv(0, bits))));
    auto uncertain = initial;
    mem.invalidateSCForwarding(uncertain, mem.ptr(index, t.bv(0, bits)));
    assert(!mem.scForwarding(uncertain, q));
    for (unsigned op = 0; op < 6; ++op) {
      auto written = initial;
      if (op == 0) mem.copy(written, p, q, 8);
      if (op == 1) mem.set(written, p, t.bv(0, 8), uint64_t(8));
      if (op == 2) mem.fill(written, p, t.bv(0, 8));
      if (op == 3) mem.eventBytes(written, p, mem.eventBytes(written, q, 1));
      if (op == 4) mem.havoc(written, p, uint64_t(8));
      if (op == 5) mem.free(written, p);
      assert(!mem.scForwarding(written, p));
      assert(mem.scForwarding(initial, p));
    }
  }
}
