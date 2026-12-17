// Address recovery preserves object identity and offsets at every alignment boundary.
#undef NDEBUG
#include "encode/terms.h"
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

// Sampling a global never fills gaps from a backing array. It consults
// the model only after finding a complete set of bytes at this visit.
static void knownGlobal(unsigned bits) {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::LLVMContext ctx;
  llvm::Module m("sample", ctx);
  m.setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  vereda::memory::Memory mem(t, m.getDataLayout());
  auto add = [&](unsigned w) {
    auto *type = llvm::IntegerType::get(ctx, w);
    return new llvm::GlobalVariable(m, type, false, llvm::GlobalValue::ExternalLinkage,
                                    llvm::ConstantInt::get(type, 0));
  };
  auto *flag = add(1), *odd = add(13), *word = add(64), *wide = add(65);
  mem.allocateGlobals(m, [](const auto *) { return false; });
  auto *unbound = add(8);
  vereda::memory::CellMap known;
  unsigned calls = 0;
  auto sample = [&](auto *g) {
    return mem.knownGlobal(known, *g, [&](Term x) {
      ++calls;
      return t.constant(x);
    });
  };
  auto byte = [&](auto *g, unsigned index, Term value) {
    uint64_t id = t.constant(mem.object(mem.global(g)))->getZExtValue();
    known.set({id, index}, {value, {}});
  };
  assert(!sample(unbound) && !sample(wide));
  byte(odd, 0, t.bv(0x34, 8));
  assert(!sample(odd));
  byte(odd, 1, {});
  assert(!sample(odd));
  byte(odd, 1, t.bv(1, 1));
  assert(!sample(odd) && calls == 0);
  byte(odd, 1, t.symbol("absent", (*solver)->mkBVSort(8)));
  assert(!sample(odd));
  byte(odd, 1, t.bv(0xf2, 8));
  assert(sample(odd) == llvm::APInt(13, 0x1234));
  byte(flag, 0, t.bv(0xff, 8));
  assert(sample(flag) == llvm::APInt(1, 1));
  for (unsigned i = 0; i < 8; ++i)
    byte(word, i, t.bv(0xf0 + i, 8));
  assert(sample(word) == llvm::APInt(64, 0xf7f6f5f4f3f2f1f0ULL));
}

int main() {
  knownGlobal(32);
  knownGlobal(64);

  // A query independent of addresses can omit the whole bounded chain.
  // Reading its first base makes even the last guarded placement observable.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    t.delayLayout();
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term one = t.bv(1, bits);
    Term first = mem.address(mem.allocate(one, 1, t.boolean(true)));
    Term guard = t.symbol("exists", (*solver)->mkBoolSort());
    mem.allocate(one, 1, guard);
    assert((*solver)->checkSatAssuming({t.queryTerm(guard)}) == camada::CheckResult::SAT);
    std::string formula;
    (*solver)->dump(formula);
    assert(formula.find("base#") == std::string::npos);
    Term last = t.eq(first, t.bv(-2, bits));
    assert((*solver)->checkSatAssuming({t.queryTerm(last), t.queryTerm(guard)}) ==
           camada::CheckResult::UNSAT);
    t.renew();
    assert((*solver)->checkSatAssuming({t.queryTerm(last), t.queryTerm(t.lnot(guard))}) ==
           camada::CheckResult::SAT);
  }

  // Compare the packed candidate and the full query, including the
  // fallback when an address or a size cannot use this placement.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.trackPlacements();
    auto word = [&](uint64_t v) { return t.bv(v, bits); };
    Term a = mem.allocate(word(0), 16, t.boolean(true));
    Term addr = mem.address(a);
    Term size = t.symbol("size", (*solver)->mkBVSort(bits));
    Term select = t.symbol("select", (*solver)->mkBVSort(bits));
    Term active = t.eq(select, word(1));
    Term guard = active;
    for (unsigned i = 0; i < 300; ++i)
      guard = t.land(guard, t.symbol("g" + std::to_string(i), (*solver)->mkBoolSort()));
    Term b = mem.allocate(size, 32, guard);
    Term later = mem.address(mem.allocate(word(1), 8, t.boolean(true)));
    Term other = t.eq(select, word(2));
    t.addConstraint(t.implies(other, t.eq(size, word(7))));
    auto compare = [&](Term root, bool candidate, bool full) {
      t.preparePlacement(root);
      assert(t.tryPlacement(root));
      using Result = camada::CheckResult;
      assert((*solver)->check() == (candidate ? Result::SAT : Result::UNSAT));
      t.renew();
      assert((*solver)->checkSatAssuming({t.queryTerm(root)}) ==
             (full ? Result::SAT : Result::UNSAT));
    };
    Term end = t.add(mem.address(b), size);
    compare(t.land(guard, t.ult(end, later)), true, true);
    compare(t.land(guard, t.uge(end, later)), false, false);
    compare(t.land(other, t.eq(size, word(8))), false, false);
    compare(t.land(other, t.eq(size, word(7))), true, true);
    compare(t.land(guard, t.eq(size, word(8192))), false, true);
    compare(t.eq(addr, word(8192)), false, true);
    compare(t.lor(guard, t.land(other, t.eq(size, word(8)))), false, true);
  }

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
        // Repeated CIL ptrtoint/inttoptr field accesses must not rebuild the
        // base-table lookup and all object-range tests at every conversion.
        assert(mem.address(recovered) == a);
        Term expanded = t.add(mem.address(mem.ptr(mem.object(recovered), t.bv(0, bits))), mem.offset(recovered));
        assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(expanded, a)))}) ==
               camada::CheckResult::UNSAT);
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

  // Reused heaps retain modular containment and latest-object priority,
  // including when the earlier allocation was conditional or freed.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.reuseFreed = true;
    auto state = mem.initial();
    Term exists = t.symbol("heap_exists", (*solver)->mkBoolSort());
    Term p = mem.allocate(t.bv(8, bits), 8, exists, true,
                          vereda::memory::Memory::Kind::Heap, &state);
    mem.free(state, t.ite(exists, p, mem.null()));
    Term q = mem.allocate(t.bv(4, bits), 4, t.boolean(true), true,
                          vereda::memory::Memory::Kind::Heap, &state);
    Term a = t.symbol("heap_address", (*solver)->mkBVSort(bits));
    Term dp = t.sub(a, mem.address(p)), dq = t.sub(a, mem.address(q));
    Term expected = t.ite(t.land(exists, t.ule(dp, t.bv(8, bits))),
                         mem.advance(p, dp), mem.ptr(mem.object(mem.null()), a));
    expected = t.ite(t.ule(dq, t.bv(4, bits)), mem.advance(q, dq), expected);
    Term recovered = mem.fromAddress(a);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(recovered, expected)))}) ==
           camada::CheckResult::UNSAT);
    assert(mem.address(recovered) == a);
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
