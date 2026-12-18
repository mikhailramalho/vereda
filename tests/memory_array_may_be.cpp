// Whether a provenance array may hold a value, through choices nested once
// per unrolled iteration: deeper than the call stack allows recursion.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

namespace vereda::memory {
struct MemoryArrayMayBeTest {
  static void run(unsigned depth) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    Memory mem(t, dl);
    // memory.cpp's 32-bit object ids; 7 is stored once, at the bottom.
    Term at = t.symbol("at", mem.pointerSort());
    Term array = t.store(t.constArray(mem.pointerSort(), t.bv(-1, 32)), at, t.bv(7, 32));
    for (unsigned i = 0; i < depth; ++i) {
      Term c = t.symbol("c" + std::to_string(i), (*solver)->mkBoolSort());
      Term a = t.symbol("a" + std::to_string(i), mem.pointerSort());
      array = t.ite(c, t.store(array, a, t.bv(3, 32)), array);
    }
    assert(mem.arrayMayBe(array, 7));
    assert(mem.arrayMayBe(array, 3));
    assert(!mem.arrayMayBe(array, 9));
  }
};
}
int main() { vereda::memory::MemoryArrayMayBeTest::run(200000); }
