// Cache pressure flushes older objects while preserving snapshots and provenance.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>
using vereda::encode::Terms;
using vereda::encode::Term;
// A partial memmove may target an integer array or an ordinary byte
// array. Even on the overlapping arm every byte comes from the snapshot.
static void copyElements(unsigned bits, unsigned width) {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::LLVMContext ctx;
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  vereda::memory::Memory mem(t, dl);
  auto st = mem.initial();
  auto *byte = llvm::Type::getInt8Ty(ctx);
  Term a = mem.allocate(t.bv(16, bits), 8, t.boolean(true));
  Term b = mem.allocate(t.bv(16, bits), 8, t.boolean(true));
  mem.own(st, a, width);
  auto at = [&](Term p, unsigned i) { return mem.advance(p, t.bv(i, bits)); };
  for (unsigned i = 0; i < 16; ++i) {
    mem.store(st, at(a, i), t.bv(i, 8), byte);
    mem.store(st, at(b, i), t.bv(32 + i, 8), byte);
  }
  Term choose = t.symbol("choose", (*solver)->mkBoolSort());
  Term len = t.symbol("len", (*solver)->mkBVSort(bits));
  Term dst = at(t.ite(choose, a, b), 3);
  assert(mem.canSkipLengthQuery(dst, std::nullopt, a));
  assert(!mem.canSkipLengthQuery(dst, std::nullopt, a, true));
  mem.copy(st, dst, a, len, std::nullopt);
  Term wrong = t.boolean(false);
  for (Term p : {a, b})
    for (unsigned i = 0; i < 16; ++i) {
      Term expected = t.bv((p == a ? 0 : 32) + i, 8);
      if (i >= 3) {
        Term take = t.land(p == a ? choose : t.lnot(choose), t.ult(t.bv(i - 3, bits), len));
        expected = t.ite(take, t.bv(i - 3, 8), expected);
      }
      wrong = t.lor(wrong, t.lnot(t.eq(mem.load(st, at(p, i), byte), expected)));
    }
  wrong = t.land(wrong, t.ule(len, t.bv(13, bits)));
  assert((*solver)->checkSatAssuming({t.solverTerm(wrong)}) == camada::CheckResult::UNSAT);
}

int main() {
  copyElements(32, 16);
  copyElements(64, 64);
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::LLVMContext ctx;
  llvm::DataLayout dl("e-p:64:64");
  vereda::memory::Memory mem(t, dl);
  auto st = mem.initial();
  constexpr uint64_t Half = 1 << 19;
  Term old = mem.allocate(t.bv(Half, 64), 8, t.boolean(true));
  Term newer = mem.allocate(t.bv(Half + 1, 64), 8, t.boolean(true));
  uint64_t a = t.constant(mem.object(old))->getZExtValue();
  uint64_t b = t.constant(mem.object(newer))->getZExtValue();
  mem.own(st, old); mem.own(st, newer);
  for (uint64_t i = 0; i < Half; ++i) {
    st.known.set({a, i}, {t.bv(42, 8), t.bv(-1, 32)});
    st.known.set({b, i}, {t.bv(17, 8), t.bv(-1, 32)});
  }
  auto *ptr = llvm::PointerType::get(ctx, 0);
  auto *byte = llvm::Type::getInt8Ty(ctx);
  mem.store(st, old, newer, ptr);
  auto saved = st;
  mem.store(st, mem.advance(newer, t.bv(Half, 64)), t.bv(23, 8), byte);
  assert(!st.known.hasObject(a));
  assert(st.known.hasObject(b)); // parent flushes every object here
  assert(st.known.size() == Half + 1);
  assert(saved.known.size() == 2 * Half);
  assert(saved.known.hasObject(a) && saved.known.hasObject(b));
  assert(mem.load(st, old, ptr) == newer);
  assert(mem.load(saved, old, ptr) == newer);
  assert(t.constant(mem.load(st, mem.advance(old, t.bv(Half - 1, 64)), byte))->getZExtValue() == 42);
  assert(t.constant(mem.load(st, newer, byte))->getZExtValue() == 17);
  assert(t.constant(mem.load(st, mem.advance(newer, t.bv(Half, 64)), byte))->getZExtValue() == 23);
  mem.store(st, old, t.bv(99, 8), byte);
  assert(t.constant(mem.load(st, old, byte))->getZExtValue() == 99);
  // A symbolic read must flush the retained object before using its arrays.
  Term index = t.symbol("index", (*solver)->mkBVSort(64));
  Term got = mem.load(st, mem.advance(newer, index), byte);
  Term expected = t.ite(t.eq(index, t.bv(Half, 64)), t.bv(23, 8), t.bv(17, 8));
  Term wrong = t.land(t.ule(index, t.bv(Half, 64)), t.lnot(t.eq(got, expected)));
  assert((*solver)->checkSatAssuming({t.solverTerm(wrong)}) == camada::CheckResult::UNSAT);
  assert(saved.known.size() == 2 * Half);
}
