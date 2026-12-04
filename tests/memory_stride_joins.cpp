// Shared stride guards stay byte cached and preserve pointer provenance.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>
using vereda::encode::Term;
using vereda::encode::Terms;
int main() {
  for (unsigned width : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(width == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto initial = mem.initial();
    Term slot = mem.allocate(t.bv(width / 8, width), 8, t.boolean(true));
    Term target = mem.allocate(t.bv(128, width), 8, t.boolean(true));
    Term second = mem.allocate(t.bv(128, width), 8, t.boolean(true));
    uint64_t object = t.constant(mem.object(slot))->getZExtValue();
    Term index = t.symbol("index", (*solver)->mkBVSort(width));
    Term choose = t.ult(t.mul(index, t.bv(8, width)), t.bv(72, width));
    Term stride = t.ite(choose, target, mem.advance(target, t.bv(12, width)));
    Term other = mem.advance(second, t.bv(5, width));
    Term g = t.symbol("g", (*solver)->mkBoolSort());
    Term h = t.symbol("h", (*solver)->mkBoolSort());
    // Classify first so arithmetic() must use the newly populated memo.
    auto sort = (*solver)->mkBVSort(width);
    Term array = t.symbol("array", (*solver)->mkArraySort(sort, sort));
    Term complex = t.ite(g, index, t.add(index, t.bv(1, width)));
    std::pair<Term, bool> cases[] = {
        {t.bv(0, width), false}, {index, false},
        {t.mul(index, t.bv(8, width)), true}, {t.mul(index, index), true},
        {choose, true}, {stride, true}, {complex, false},
        {t.select(array, t.mul(index, index)), false}};
    for (auto [e, expected] : cases) {
      bool actual;
      t.guardStrides(e, false, &actual);
      assert(actual == expected);
      assert(t.arithmetic(e) == expected);
      t.guardStrides(e, true, &actual);
      assert(actual == expected);
      assert(t.arithmetic(e) == expected);
    }
    auto a = initial, b = initial;
    mem.store(a, slot, stride, ptr);
    mem.store(b, slot, other, ptr);
    auto joined = mem.ite(g, a, b);
    assert(joined.known.hasObject(object));
    auto saved = joined;
    auto final = mem.ite(h, joined, b);
    assert(!final.known.hasObject(object));
    auto prove = [&](vereda::memory::State st, Term expected) {
      Term actual = mem.load(st, slot, ptr);
      auto different = (*solver)->mkNot((*solver)->mkEqual(t.solverTerm(actual),
                                                          t.solverTerm(expected)));
      assert((*solver)->checkSatAssuming({different}) == camada::CheckResult::UNSAT);
    };
    prove(joined, t.ite(g, stride, other));
    prove(final, t.ite(h, t.ite(g, stride, other), other));
    prove(saved, t.ite(g, stride, other));
    // Strides in data arms still flush, preserving the original policy.
    auto raw = initial;
    Term rawStride = mem.advance(target, t.mul(index, t.bv(8, width)));
    mem.store(raw, slot, rawStride, ptr);
    auto rawJoined = mem.ite(g, raw, b);
    assert(!rawJoined.known.hasObject(object));
    prove(rawJoined, t.ite(g, rawStride, other));
    // Expensive guards stay in arrays even at the first data join.
    Term costly = t.eq(t.mul(index, index), t.bv(25, width));
    auto guarded = mem.ite(costly, a, b);
    assert(!guarded.known.hasObject(object));
    prove(guarded, t.ite(costly, stride, other));
  }
}
