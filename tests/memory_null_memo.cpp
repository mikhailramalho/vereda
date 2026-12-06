// One nonNull invocation shares null identities across overlapping suffixes.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

namespace vereda::memory {
struct MemoryNullMemoTest {
  static void run(unsigned bits, unsigned depth) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    Term a = t.symbol("address", (*solver)->mkBVSort(bits));
    Term special = mem.fromAddress(a);
    assert(mem.nullEq.count(special.id()));
    Term plain = t.symbol("pointer", mem.pointerSort());
    llvm::SmallVector<Term, 16> suffixes{special};
    for (unsigned i = 0; i < depth; ++i) {
      Term c = t.symbol("choice" + std::to_string(i), (*solver)->mkBoolSort());
      suffixes.push_back(t.ite(c, plain, suffixes.back()));
    }
    llvm::DenseMap<const void *, Term> memo;
    // Query longest first, just as nonNull does. All subsequent suffixes
    // reuse the entries, including the empty entry for the ordinary leaf.
    for (unsigned i = depth; i > 0; --i) {
      assert(mem.isNull(suffixes[i], memo) == mem.isNull(suffixes[i]));
      assert(memo.size() == depth + 2);
      assert(memo.contains(plain.id()) && !memo.lookup(plain.id()));
    }
    assert(mem.nonNull(suffixes.back()) == suffixes.back());
    assert(mem.nonNull(t.ite(t.symbol("nullable", (*solver)->mkBoolSort()),
                             suffixes.back(), mem.null())) == suffixes.back());
    // A present false identity differs from no special identity.
    mem.nullEq[plain.id()] = {plain, t.boolean(false)};
    memo.clear();
    assert(t.isFalse(mem.isNull(plain, memo)));
    // A later access must observe identities installed after the last one.
    mem.nullEq[plain.id()] = {plain, t.boolean(true)};
    assert(mem.nonNull(suffixes.back()) == special);
  }
};
}
int main() {
  for (unsigned bits : {32u, 64u})
    for (unsigned depth : {16u, 32u, 64u})
      vereda::memory::MemoryNullMemoTest::run(bits, depth);
}
