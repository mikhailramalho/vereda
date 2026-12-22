// Fresh IDs do not read the lifetime array; aliasing and joins remain exact.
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
    memory::Memory mem(t, dl);
    auto st = mem.initial();
    auto heap = [&] { return mem.allocate(t.bv(4, bits), 4, t.boolean(true),
                                         true, memory::Memory::Kind::Heap); };
    auto equivalent = [&](encode::Term a, encode::Term b) {
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(a, b)))}) ==
             camada::CheckResult::UNSAT);
    };
    auto c = t.symbol("alias", (*solver)->mkBoolSort());
    auto g = t.symbol("free-guard", (*solver)->mkBoolSort());
    // An untouched object below the lifetime bound stays live even when
    // the dead array contains a conditional store and a join.
    auto untouched = heap();
    auto local0 = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    auto first = heap();
    for (unsigned i = 0; i < 300; ++i) {
      auto p = heap();
      assert(t.isFalse(mem.freed(st, t.ite(c, p, mem.null()))));
      mem.free(st, p);
    }
    auto fresh = heap();
    auto before = st;
    assert(t.isFalse(mem.freed(st, fresh)));
    assert(t.isFalse(mem.freed(st, t.ite(c, fresh, mem.null()))));
    mem.free(st, t.ite(c, fresh, first));
    auto joined = mem.ite(g, st, before);
    assert(t.isFalse(mem.freed(joined, untouched)));
    std::vector<uint64_t> none;
    assert(t.isFalse(mem.expired(joined, local0, none)));
    assert(none.empty());
    // Replacing the array with arbitrary input invalidates the summary,
    // including through another store and a merge with a tracked path.
    auto arbitrary = before;
    arbitrary.dead = t.symbol("initial_dead", (*solver)->mkArraySort(
        (*solver)->mkBVSort(mem.object(untouched).width()), (*solver)->mkBoolSort()));
    auto dead = t.select(arbitrary.dead, mem.object(untouched));
    equivalent(mem.freed(arbitrary, untouched), dead);
    equivalent(mem.expired(arbitrary, local0, none), t.select(arbitrary.dead, mem.object(local0)));
    mem.free(arbitrary, fresh);
    equivalent(mem.freed(mem.ite(g, arbitrary, before), untouched), t.land(g, dead));
    equivalent(mem.freed(joined, fresh), t.land(g, c));
    equivalent(mem.freed(joined, first), t.land(g, t.lnot(c)));
    equivalent(mem.freed(joined, t.ite(c, fresh, first)), g);
    llvm::LLVMContext context;
    auto withBytes = st;
    mem.store(withBytes, fresh, t.bv(7, 32), llvm::Type::getInt32Ty(context));
    equivalent(mem.freed(mem.ite(g, withBytes, before), fresh), t.land(g, c));
    auto multi = mem.merge({{t.lnot(g), &before}, {t.land(g, c), &st},
                           {t.land(g, t.lnot(c)), &st}});
    equivalent(mem.freed(multi, fresh), t.land(g, c));
    assert(t.isFalse(mem.freed(before, fresh))); // snapshots retain the bound
    mem.free(joined, fresh);
    assert(t.isTrue(mem.freed(joined, fresh))); // a subsequent double free sees it
    auto mark = mem.markObjects();
    auto layout = mem.markLayout();
    auto constraints = t.markConstraints();
    auto speculative = joined;
    mem.free(speculative, heap());
    t.rollbackConstraints(constraints);
    mem.rollbackObjects(mark);
    mem.rollbackLayout(std::move(layout));
    auto local = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    std::vector<uint64_t> locals;
    assert(t.isFalse(mem.expired(joined, local, locals)));
    mem.setLive(joined, local, false);
    assert(t.isTrue(mem.expired(joined, local, locals)));
    mem.setLive(joined, local, true);
    assert(t.isFalse(mem.expired(joined, local, locals)));
    assert(t.isFalse(mem.freed(joined, heap())));
    // A pointer loaded at a symbolic index also lists the integer provenance
    // marker among its candidates; freeing it (a list node) must not raise the
    // bound past the objects it may be.
    auto table = mem.allocate(t.bv(8 * 8, bits), 8, t.boolean(true), true,
                              memory::Memory::Kind::Heap);
    auto i = t.symbol("store-index", (*solver)->mkBVSort(bits));
    auto j = t.symbol("load-index", (*solver)->mkBVSort(bits));
    auto slot = [&](encode::Term k) {
      return mem.ptr(mem.object(table), t.mul(k, t.bv(bits / 8, bits)));
    };
    auto *pointer = llvm::PointerType::get(context, 0);
    auto listed = mem.allocate(t.bv(4, bits), 4, t.boolean(true), true,
                               memory::Memory::Kind::Heap);
    mem.store(joined, slot(i), listed, pointer);
    mem.free(joined, mem.load(joined, slot(j), pointer));
    assert(t.isFalse(mem.freed(joined, heap())));
  }
}
