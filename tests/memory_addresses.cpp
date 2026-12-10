// Address recovery preserves object identity and offsets at every alignment boundary.
#undef NDEBUG
#include "encode/terms.h"
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Type.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  // Nested projected choices fold only when every possible object agrees.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term four = t.bv(4, bits);
    Term p = mem.allocate(four, 4, t.boolean(true));
    for (unsigned i = 1; i < 128; ++i) {
      Term q = mem.allocate(four, 4, t.boolean(true));
      p = t.ite(t.symbol("pick" + std::to_string(i), (*solver)->mkBoolSort()), p, q);
    }
    assert(mem.size(mem.object(p)) == four);
    Term choose = t.symbol("different", (*solver)->mkBoolSort());
    Term larger = mem.allocate(t.bv(8, bits), 4, t.boolean(true));
    Term mixed = mem.size(mem.object(t.ite(choose, p, larger)));
    Term expected = t.ite(choose, four, t.bv(8, bits));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(mixed, expected)))}) ==
           camada::CheckResult::UNSAT);
    Term unknown = t.symbol("unknown_object", (*solver)->mkBVSort(mem.object(p).width()));
    assert(!t.constant(mem.size(unknown)));

    // Unknown constant provenance keeps its array row, without preventing
    // the real constant-size leaves of the surrounding choice from folding.
    Term foreign = t.bv(-1, 32);
    Term foreignSize = mem.size(foreign);
    Term withForeign = t.ite(choose, mem.object(larger), foreign);
    assert(mem.size(withForeign) == t.ite(choose, t.bv(8, bits), foreignSize));
    Term withNull = t.ite(choose, mem.object(larger), t.bv(0, 32));
    assert(mem.size(withNull) == t.ite(choose, t.bv(8, bits), t.bv(0, bits)));

    // A real symbolic allocation retains the shared array read instead of
    // distributing its size into every pointer choice.
    Term symbolicSize = t.symbol("symbolic_size", (*solver)->mkBVSort(bits));
    Term dynamic = mem.allocate(symbolicSize, 4, t.boolean(true));
    Term withDynamic = t.ite(choose, mem.object(dynamic), mem.object(larger));
    Term array, index;
    assert(t.selected(mem.size(withDynamic), array, index));
    assert(index == withDynamic);
    Term expectedDynamic = t.ite(choose, symbolicSize, t.bv(8, bits));
    assert((*solver)->checkSatAssuming({t.solverTerm(
        t.lnot(t.eq(mem.size(withDynamic), expectedDynamic)))}) == camada::CheckResult::UNSAT);

    // A row outside the current object table can be published later. Its
    // earlier choice must still see that constraint through the same array.
    Term future = t.bv(mem.objectCount(), 32);
    Term before = mem.size(t.ite(choose, future, mem.object(larger)));
    mem.allocate(t.bv(16, bits), 4, t.boolean(true));
    Term after = t.ite(choose, t.bv(16, bits), t.bv(8, bits));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(before, after)))}) ==
           camada::CheckResult::UNSAT);
  }
  for (unsigned bits : {32u, 64u})
    for (uint64_t align : {1u, 2u, 4u, 16u, 64u})
      for (uint64_t size : {uint64_t(0), uint64_t(1), align - 1, align, align + 1}) {
        auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
        assert(solver);
        Terms t(**solver);
        llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
        vereda::memory::Memory mem(t, dl);
        Term exists = t.symbol("exists", (*solver)->mkBoolSort());
        Term p = mem.allocate(t.bv(size, bits), align, exists);
        Term base = mem.address(p);
        Term a = t.symbol("address", (*solver)->mkBVSort(bits));
        Term recovered = mem.fromAddress(a);
        Term offset = t.sub(a, base);
        Term inside = t.land(exists, t.ule(offset, t.bv(size, bits)));
        Term expected = t.ite(inside, mem.ptr(mem.object(p), offset),
                             mem.ptr(t.bv(0, mem.object(p).width()), a));
        assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(recovered, expected)))}) ==
               camada::CheckResult::UNSAT);
      }

  // Unknown external code addresses and invalid object provenance differ.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    unsigned objBits = mem.object(mem.null()).width();
    Term external = mem.ptr(t.bv(0, objBits), t.bv(1234, bits));
    Term invalid = mem.ptr(t.bv(-2, objBits), t.bv(0, bits));
    auto unknownCode = mem.invalidCode(external), badCode = mem.invalidCode(invalid);
    assert(t.isFalse(unknownCode.data) && t.isFalse(unknownCode.offset) &&
           t.isFalse(unknownCode.invalid));
    assert(t.isTrue(badCode.invalid));
    Term g = t.symbol("invalid_choice", (*solver)->mkBoolSort());
    auto chosen = mem.invalidCode(t.ite(g, invalid, external));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(chosen.invalid, g)))}) ==
           camada::CheckResult::UNSAT);
    // The same raw address may now overlap an object allocated later.
    auto before = mem.markObjects();
    Term data = mem.allocate(t.bv(8, bits), 8, t.boolean(true));
    Term inside = t.ule(t.sub(t.bv(1234, bits), mem.address(data)), t.bv(8, bits));
    auto after = mem.invalidCode(external);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(after.data, inside)))}) ==
           camada::CheckResult::UNSAT);
    mem.rollbackObjects(before);
    Term next = mem.allocate(t.bv(8, bits), 8, t.boolean(true));
    Term nextInside = t.ule(t.sub(t.bv(1234, bits), mem.address(next)), t.bv(8, bits));
    auto rolled = mem.invalidCode(external);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(rolled.data, nextInside)))}) ==
           camada::CheckResult::UNSAT);
  }

  // Deep pointer-choice chains must not overflow the stack in aligned, isNull,
  // or fromAddress.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto boolSort = (*solver)->mkBoolSort();
    Term p0 = mem.allocate(t.bv(512, 64), 8, t.boolean(true));
    Term symAddr = t.symbol("sym_addr", (*solver)->mkBVSort(64));
    Term leaf = mem.fromAddress(symAddr);
    Term c = t.symbol("deep_c", boolSort);
    Term alignedChain = p0;
    Term nullChain = leaf;
    Term addrChain = t.bv(0, 64);
    Term base0 = mem.address(p0);
    constexpr unsigned Depth = 200000;
    for (unsigned i = 0; i < Depth; ++i) {
      Term off = t.bv(((i % 63) + 1) * 8, 64);
      alignedChain = t.ite(c, mem.advance(p0, off), alignedChain);
      nullChain = t.ite(c, mem.advance(p0, off), nullChain);
      addrChain = t.ite(c, t.add(base0, off), addrChain);
    }
    // Every arm of alignedChain is 8-byte aligned, so aligned() folds to true.
    assert(t.isTrue(mem.aligned(alignedChain, 8)));

    // Under !c, nullChain selects leaf (fromAddress(symAddr)), which is null
    // iff symAddr == 0.
    Term nu = mem.equal(nullChain, mem.null());
    Term symZero = t.eq(symAddr, t.bv(0, 64));
    assert((*solver)->checkSatAssuming(
               {t.solverTerm(t.lnot(c)), t.solverTerm(t.lnot(t.eq(nu, symZero)))}) ==
           camada::CheckResult::UNSAT);

    // With context !c, side(c) == 0 at every level so fromAddress follows all
    // 200,000 levels down to address 0 (null) without hitting the 32-split cap.
    mem.setContext(t.lnot(c));
    assert(mem.fromAddress(addrChain) == mem.null());
  }

  // A load through a pointer advanced once per loop iteration drops the null
  // sides of a choice per iteration without overflowing the stack (#852).
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto boolSort = (*solver)->mkBoolSort();
    Term p0 = mem.allocate(t.bv(512, 64), 8, t.boolean(true));
    Term chain = p0;
    for (unsigned i = 0; i < 500000; ++i)
      chain = t.ite(t.symbol("c" + std::to_string(i), boolSort),
                    mem.advance(p0, t.bv(i % 512, 64)), chain);
    llvm::LLVMContext ctx;
    vereda::memory::State st = mem.initial();
    mem.load(st, chain, llvm::Type::getInt8Ty(ctx));
  }
}
