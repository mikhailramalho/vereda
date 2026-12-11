// PersistentArray (util/persistent_array.h) against std::vector, structural
// sharing / O(1) subtree skipping in combine and allOf, and intervalCandidates
// scaling and exactness on n globals written under n branches.
#undef NDEBUG // the checks are the test
#include "analysis/intervals.h"
#include "util/persistent_array.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

using namespace llvm;
using vereda::util::PersistentArray;

static void checkArray(const PersistentArray<int> &a, const std::vector<int> &ref) {
  assert(a.size() == ref.size());
  assert(a.empty() == ref.empty());
  for (uint32_t i = 0; i < ref.size(); ++i)
    assert(a.get(i) == ref[i]);
  uint32_t seen = 0;
  a.forEach([&](uint32_t i, int v) {
    assert(i == seen && v == ref[i]);
    ++seen;
  });
  assert(seen == ref.size());
}

static void testPersistentArrayRandomized() {
  std::mt19937 rng(1317);
  for (uint32_t n : {0u, 1u, 2u, 3u, 7u, 16u, 63u, 64u, 65u}) {
    std::vector<int> ref(n);
    for (uint32_t i = 0; i < n; ++i)
      ref[i] = static_cast<int>(rng() % 5);
    auto cur = PersistentArray<int>::build(n, [&](uint32_t i) { return ref[i]; });
    checkArray(cur, ref);

    std::vector<std::pair<PersistentArray<int>, std::vector<int>>> snaps;
    snaps.emplace_back(cur, ref);
    for (int step = 0; step < 120; ++step) {
      if (n > 0 && rng() % 4 != 0) {
        uint32_t idx = rng() % n;
        int val = static_cast<int>(rng() % 8);
        cur.set(idx, val);
        ref[idx] = val;
        assert(cur.get(idx) == val);
      } else {
        snaps.emplace_back(cur, ref);
        assert(snaps.back().first.same(cur));
      }
      if (step % 15 == 0) {
        checkArray(cur, ref);
        const auto &[snap, sref] = snaps[rng() % snaps.size()];
        assert((cur == snap) == (ref == sref));
        bool refLe = true;
        for (uint32_t i = 0; i < n; ++i)
          refLe &= (ref[i] <= sref[i]);
        assert(cur.allOf(snap, [](int x, int y) { return x <= y; }) == refLe);

        auto joined = PersistentArray<int>::combine(
            cur, snap, [](uint32_t, int x, int y) { return std::max(x, y); });
        std::vector<int> jref(n);
        for (uint32_t i = 0; i < n; ++i)
          jref[i] = std::max(ref[i], sref[i]);
        checkArray(joined, jref);
        if (jref == ref)
          assert(joined.same(cur));
        if (jref == sref)
          assert(joined == snap);
      }
    }
    for (const auto &[snap, sref] : snaps)
      checkArray(snap, sref);
  }
}

static void testStructuralSharing() {
  constexpr uint32_t N = 4096;
  auto base = PersistentArray<int>::build(N, [](uint32_t i) { return static_cast<int>(i % 10); });
  auto mod = base;
  mod.set(1317, 99);
  assert(!mod.same(base));
  assert(base.get(1317) == 1317 % 10);
  assert(mod.get(1317) == 99);

  // Idempotent combine and reflexive allOf must visit only the single differing leaf.
  uint32_t visits = 0;
  auto joined = PersistentArray<int>::combine(base, mod, [&](uint32_t i, int a, int b) {
    ++visits;
    assert(i == 1317);
    return std::max(a, b);
  });
  assert(visits == 1);
  assert(joined.same(mod));

  uint32_t predVisits = 0;
  bool covered = mod.allOf(base, [&](int a, int b) {
    ++predVisits;
    return a >= b;
  });
  assert(covered);
  assert(predVisits == 1);

  // Setting a key to its existing value must preserve pointer identity.
  auto copy = mod;
  copy.set(1317, 99);
  assert(copy.same(mod));
}

static void testLargeGlobalsBranchesIntervals() {
  constexpr uint32_t N = 1000;
  LLVMContext ctx;
  Module mod("persistent_intervals", ctx);
  Type *i32 = Type::getInt32Ty(ctx);
  FunctionType *nondetTy = FunctionType::get(i32, false);
  Function *nondet = Function::Create(nondetTy, Function::ExternalLinkage,
                                      "__VERIFIER_nondet_int", mod);

  std::vector<GlobalVariable *> globals;
  globals.reserve(N);
  for (uint32_t i = 0; i < N; ++i) {
    globals.push_back(new GlobalVariable(mod, i32, false, GlobalValue::ExternalLinkage,
                                         ConstantInt::get(i32, 0), "g" + std::to_string(i)));
  }

  // Reader function keeps every global live.
  Function *reader = Function::Create(FunctionType::get(i32, false), Function::ExternalLinkage,
                                      "read_all", mod);
  {
    BasicBlock *bb = BasicBlock::Create(ctx, "entry", reader);
    IRBuilder<> b(bb);
    Value *sum = ConstantInt::get(i32, 0);
    for (uint32_t i = 0; i < N; ++i)
      sum = b.CreateAdd(sum, b.CreateLoad(i32, globals[i]));
    b.CreateRet(sum);
  }

  // main: n branches each setting one global, followed by a loop with a counter
  // and a global update (exercising join, widening, narrowing, and callee summary).
  Function *mainFn = Function::Create(FunctionType::get(i32, false), Function::ExternalLinkage,
                                      "main", mod);
  BasicBlock *cur = BasicBlock::Create(ctx, "entry", mainFn);
  IRBuilder<> b(cur);
  for (uint32_t i = 0; i < N; ++i) {
    Value *cond = b.CreateICmpNE(b.CreateCall(nondet), ConstantInt::get(i32, 0));
    BasicBlock *thenBB = BasicBlock::Create(ctx, "then", mainFn);
    BasicBlock *mergeBB = BasicBlock::Create(ctx, "merge", mainFn);
    b.CreateCondBr(cond, thenBB, mergeBB);
    b.SetInsertPoint(thenBB);
    b.CreateStore(ConstantInt::get(i32, static_cast<uint64_t>((i % 7) + 1)), globals[i]);
    b.CreateBr(mergeBB);
    b.SetInsertPoint(mergeBB);
    cur = mergeBB;
  }

  BasicBlock *header = BasicBlock::Create(ctx, "loop.header", mainFn);
  BasicBlock *body = BasicBlock::Create(ctx, "loop.body", mainFn);
  BasicBlock *exit = BasicBlock::Create(ctx, "loop.exit", mainFn);
  b.CreateBr(header);

  b.SetInsertPoint(header);
  PHINode *x = b.CreatePHI(i32, 2, "x");
  x->addIncoming(ConstantInt::get(i32, 0), cur);
  Value *cont = b.CreateICmpSLT(x, ConstantInt::get(i32, 10));
  b.CreateCondBr(cont, body, exit);

  b.SetInsertPoint(body);
  Value *next = b.CreateAdd(x, ConstantInt::get(i32, 1));
  x->addIncoming(next, body);
  b.CreateBr(header);

  b.SetInsertPoint(exit);
  b.CreateRet(b.CreateCall(reader));

  std::vector<vereda::analysis::Candidate> cands = vereda::analysis::intervalCandidates(*mainFn);
  std::unordered_map<const Value *, ConstantRange> got;
  for (const auto &c : cands) {
    assert(c.header == header);
    assert(c.terms.size() == 1);
    assert(c.allowed.size() == 1);
    got.emplace(c.terms[0].first, c.allowed[0]);
  }
  assert(got.size() == N + 1);
  for (uint32_t i = 0; i < N; ++i) {
    auto it = got.find(globals[i]);
    assert(it != got.end());
    ConstantRange want(APInt(32, 0), APInt(32, static_cast<uint64_t>((i % 7) + 2)));
    assert(it->second == want);
  }
  auto xIt = got.find(x);
  assert(xIt != got.end());
  assert(xIt->second == ConstantRange(APInt(32, 0), APInt(32, 11)));
}

int main() {
  testPersistentArrayRandomized();
  testStructuralSharing();
  testLargeGlobalsBranchesIntervals();
  return 0;
}
