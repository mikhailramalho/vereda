#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <cassert>
#include <llvm/IR/DerivedTypes.h>
using vereda::encode::Term;
using vereda::encode::Terms;
int main() {
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    using vereda::memory::Memory;
    Memory mem(t, dl);
    auto st = mem.initial();
    llvm::LLVMContext ctx;
    auto *word = llvm::Type::getIntNTy(ctx, bits);
    auto *ptr = llvm::PointerType::getUnqual(ctx);
    auto base = mem.allocate(t.bv(32, bits), 8, t.boolean(true));
    auto orig = mem.allocate(t.bv(64, bits), 8, t.boolean(true));
    unsigned stride = bits / 8;
    for (unsigned i = 0; i < 3; i++)
      mem.store(st, mem.advance(base, t.bv(stride * i, bits)), orig, ptr);
    auto before = mem.eventBytes(st, base, 3 * stride);
    // Replace word 0, copy word 1 back to itself and leave word 2 untouched.
    mem.summarise(
        st, base, stride, word, t.bv(3, bits),
        [&](Term j) {
          return std::pair{t.eq(j, t.bv(0, bits)), t.bv(0, bits)};
        },
        Memory::ProvenanceWrites::Stored,
        [&](Term j) { return t.ult(j, t.bv(2, bits)); });
    auto after = mem.eventBytes(st, base, 3 * stride);
    for (unsigned i = 0; i < 3 * stride; i++) {
      assert(t.isTrue(
          t.eq(after[i].data, i < stride ? t.bv(0, 8) : before[i].data)));
      assert(t.isTrue(t.eq(before[i].prov, mem.object(orig))));
      assert(t.isTrue(t.eq(after[i].prov, i < 2 * stride
                                              ? t.bv(-1, before[i].prov.width())
                                              : before[i].prov)));
    }
  }
}
