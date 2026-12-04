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
