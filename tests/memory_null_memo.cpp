// One nonNull invocation shares null identities across overlapping suffixes.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

namespace vereda::memory {
struct MemoryNullMemoTest {
  // A shared pair of arms, each referring to the previous pair, takes
  // linear work and no recursion. Exercise pointer and projected choices.
  static void deep(unsigned bits) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    llvm::LLVMContext ctx;
    auto *word = llvm::Type::getInt32Ty(ctx);
    Term size = t.bv(16, bits), value = t.bv(42, 32);
    Term x = mem.allocate(size, 8, t.boolean(true));
    Term y = mem.allocate(size, 8, t.boolean(true));
    mem.store(st, x, value, word);
    mem.store(st, y, value, word);
    constexpr unsigned depth = 16384;
    for (unsigned i = 0; i < depth; ++i) {
      Term c = t.symbol("branch" + std::to_string(i), (*solver)->mkBoolSort());
      Term next = t.ite(c, x, y);
      x = y;
      y = next;
    }
    mem.trackGarbage = true;
    assert(mem.size(mem.object(y)) == size);
    assert(t.isTrue(mem.aligned(y, 8)));
    assert(t.isFalse(mem.garbage(y)));
    llvm::DenseMap<const void *, Term> memo;
    assert(!mem.isNullMemo(y, memo));
    assert(memo.size() >= depth);
    assert(mem.load(st, y, word) == value);
  }
  static void run(unsigned bits, unsigned depth) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    Term x = mem.allocate(t.bv(16, bits), 8, t.boolean(true));
    Term y = mem.allocate(t.bv(16, bits), 8, t.boolean(true));
    Term c = t.symbol("guard", (*solver)->mkBoolSort());
    Term d = t.symbol("other", (*solver)->mkBoolSort());
    Term ids = t.ite(c, mem.object(x), mem.object(y));
    assert(mem.matchingBases(ids, t.ite(c, mem.address(x), mem.address(y))));
    assert(!mem.matchingBases(ids, t.ite(d, mem.address(x), mem.address(y))));
    assert(!mem.matchingBases(ids, t.ite(c, mem.address(y), mem.address(x))));
    // The nonzero offset on the discarded null arm must not turn a
    // guarded store into a possible integer address.
    llvm::LLVMContext ctx;
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto st = mem.initial();
    Term delta = t.bv(4, bits);
    Term v = mem.ptr(t.ite(c, mem.object(y), mem.object(mem.null())), delta);
    mem.setContext(c);
    mem.store(st, x, v, ptr);
    mem.setContext({});
    assert(mem.load(st, x, ptr) == mem.advance(y, delta));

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
    vereda::memory::MemoryNullMemoTest::deep(bits);
  for (unsigned bits : {32u, 64u})
    for (unsigned depth : {16u, 32u, 64u})
      vereda::memory::MemoryNullMemoTest::run(bits, depth);
}
