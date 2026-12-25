// PersistentArray (util/persistent_array.h) against std::vector, structural
// sharing / O(1) subtree skipping in combine and allOf, and intervalCandidates
// scaling and exactness on n globals written under n branches.
#undef NDEBUG // the checks are the test
// Include the implementation to exercise summary replacement with a controlled
// second input, without exposing analysis internals in the public API.
#include "../src/analysis/intervals.cpp"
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

        uint32_t from = rng() % (n + 1), to = rng() % (n + 1);
        std::vector<int> spliced = ref;
        for (uint32_t i = from; i < to; ++i)
          spliced[i] = sref[i];
        checkArray(PersistentArray<int>::splice(cur, snap, from, to), spliced);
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
  b.CreateStore(next, globals[0]);
  x->addIncoming(next, body);
  b.CreateBr(header);

  b.SetInsertPoint(exit);
  b.CreateRet(b.CreateCall(reader));

  std::vector<vereda::analysis::Candidate> cands = vereda::analysis::intervalCandidates(*mainFn);
  std::unordered_map<const Value *, ConstantRange> got;
  std::unordered_map<const Value *, ConstantRange> sparse;
  for (const auto &c : cands) {
    assert(c.header == header);
    assert(c.terms.size() == 1);
    if (c.allowed.size() == 2) {
      assert(c.allowed[0] == ConstantRange(APInt(32, 0)));
      assert(sparse.emplace(c.terms[0].first, c.allowed[1]).second);
    } else {
      assert(c.allowed.size() == 1);
      assert(got.emplace(c.terms[0].first, c.allowed[0]).second);
    }
  }
  assert(got.size() == N + 1);
  for (uint32_t i = 0; i < N; ++i) {
    auto it = got.find(globals[i]);
    assert(it != got.end());
    ConstantRange want(APInt(32, 0),
                       APInt(32, i == 0 ? 11 : static_cast<uint64_t>((i % 7) + 2)));
    assert(it->second == want);
    if (i % 7 != 0) {
      assert(sparse.at(globals[i]) == ConstantRange(APInt(32, (i % 7) + 1)));
      sparse.erase(globals[i]);
    }
  }
  assert(sparse.empty());
  auto xIt = got.find(x);
  assert(xIt != got.end());
  assert(xIt->second == ConstantRange(APInt(32, 0), APInt(32, 11)));
}

// A small loop after each call makes the returned global state observable in
// candidates. Unknown calls must clobber both globals; a later store and a
// recursive summary must recover precise ranges rather than losing all globals.
static void testCalls(bool recursive) {
  LLVMContext ctx;
  Module mod("calls", ctx);
  auto *i32 = Type::getInt32Ty(ctx);
  auto *g = new GlobalVariable(mod, i32, false, GlobalValue::ExternalLinkage,
                               ConstantInt::get(i32, 0), "g");
  auto *h = new GlobalVariable(mod, i32, false, GlobalValue::ExternalLinkage,
                               ConstantInt::get(i32, 0), "h");
  auto *calleeTy = FunctionType::get(Type::getVoidTy(ctx), {i32}, false);
  Function *callee = nullptr;
  if (recursive) {
    callee = Function::Create(calleeTy, Function::ExternalLinkage, "callee", mod);
    auto *entry = BasicBlock::Create(ctx, "entry", callee);
    auto *base = BasicBlock::Create(ctx, "base", callee);
    auto *step = BasicBlock::Create(ctx, "step", callee);
    IRBuilder<> b(entry);
    b.CreateCondBr(b.CreateICmpEQ(callee->getArg(0), b.getInt32(0)), base, step);
    b.SetInsertPoint(base);
    b.CreateStore(b.getInt32(7), g);
    b.CreateRetVoid();
    b.SetInsertPoint(step);
    b.CreateCall(callee, {b.CreateSub(callee->getArg(0), b.getInt32(1))});
    b.CreateRetVoid();
  }
  auto *fn = Function::Create(FunctionType::get(i32, {PointerType::getUnqual(ctx)}, false),
                              Function::ExternalLinkage, "main", mod);
  auto *entry = BasicBlock::Create(ctx, "entry", fn);
  auto *header = BasicBlock::Create(ctx, "header", fn);
  auto *body = BasicBlock::Create(ctx, "body", fn);
  auto *exit = BasicBlock::Create(ctx, "exit", fn);
  IRBuilder<> b(entry);
  if (recursive)
    b.CreateCall(callee, {b.getInt32(2)});
  else
    b.CreateCall(calleeTy, fn->getArg(0), {b.getInt32(2)});
  b.CreateStore(b.getInt32(9), h);
  b.CreateBr(header);
  b.SetInsertPoint(header);
  auto *x = b.CreatePHI(i32, 2, "x");
  x->addIncoming(b.getInt32(0), entry);
  b.CreateCondBr(b.CreateICmpSLT(x, b.getInt32(3)), body, exit);
  b.SetInsertPoint(body);
  x->addIncoming(b.CreateAdd(x, b.getInt32(1)), body);
  b.CreateBr(header);
  b.SetInsertPoint(exit);
  b.CreateRet(b.CreateAdd(b.CreateLoad(i32, g), b.CreateLoad(i32, h)));
  auto candidates = vereda::analysis::intervalCandidates(*fn);
  bool sawG = false, sawH = false, sawX = false;
  for (const auto &c : candidates) {
    assert(c.header == header && c.terms.size() == 1 && c.allowed.size() == 1);
    const Value *v = c.terms[0].first;
    if (v == g) {
      sawG = true;
      assert(c.allowed[0] == ConstantRange(APInt(32, 7)));
    } else if (v == h) {
      sawH = true;
      assert(c.allowed[0] == ConstantRange(APInt(32, 9)));
    } else {
      assert(v == x);
      sawX = true;
      assert(c.allowed[0] == ConstantRange(APInt(32, 0), APInt(32, 4)));
    }
  }
  assert(sawG == recursive && sawH && sawX);
}

static void testReturnBecomesUnreachable(bool recursive) {
  using namespace vereda::analysis;
  LLVMContext ctx;
  Module mod("unreachable_return", ctx);
  auto *i32 = Type::getInt32Ty(ctx);
  auto *g = new GlobalVariable(mod, i32, false, GlobalValue::ExternalLinkage,
                               ConstantInt::get(i32, 0), "g");
  auto *h = new GlobalVariable(mod, i32, false, GlobalValue::ExternalLinkage,
                               ConstantInt::get(i32, 0), "h");
  auto *fn = Function::Create(FunctionType::get(i32, {i32}, false),
                              Function::ExternalLinkage, "f", mod);
  auto *entry = BasicBlock::Create(ctx, "entry", fn);
  auto *ret = BasicBlock::Create(ctx, "return", fn);
  auto *spin = BasicBlock::Create(ctx, "spin", fn);
  IRBuilder<> b(entry);
  b.CreateCondBr(b.CreateICmpEQ(fn->getArg(0), b.getInt32(0)), ret, spin);
  b.SetInsertPoint(ret);
  b.CreateStore(b.getInt32(7), g);
  b.CreateRet(b.getInt32(3));
  b.SetInsertPoint(spin);
  b.CreateBr(spin);

  Program program(mod);
  program.recursive = recursive;
  Env seed;
  seed.globals = program.fullGlobals;
  seed.locals.try_emplace(fn->getArg(0), ConstantRange(APInt(32, 0)));
  const auto &first = program.analyse(*fn, seed);
  assert(first.returns && first.returned.globals.size() == 2);
  assert(first.returned.globals.get(*program.indexOf(g)) == ConstantRange(APInt(32, 7)));
  assert(first.returned.locals.find(fn)->second == ConstantRange(APInt(32, 3)));

  // Normal call inputs are accumulated, so a second disjoint seed alone does
  // not force this case. Control the cached input to test the no-return run
  // after a returning run, independently of transfer-function precision.
  seed.locals.find(fn->getArg(0))->second = ConstantRange(APInt(32, 1));
  auto &state = *program.functions.find(fn)->second;
  state.input = seed;
  state.ready = false;
  const auto &second = program.analyse(*fn, seed);
  assert(second.returns); // the flag is monotone, even though this run cannot return
  assert(second.returned.globals.size() == 2);
  assert(second.returned.globals.get(*program.indexOf(g)) ==
         (recursive ? ConstantRange(APInt(32, 7)) : ConstantRange::getFull(32)));
  assert(second.returned.globals.get(*program.indexOf(h)).isFullSet());
  assert(recursive ? second.returned.locals.count(fn) == 1 : second.returned.locals.empty());
  // Exercise both combine operand orders and a caller's subsequent get/set.
  auto joined = GlobalMap::combine(program.fullGlobals, second.returned.globals,
      [](uint32_t, const ConstantRange &a, const ConstantRange &b) { return a.unionWith(b); });
  joined = GlobalMap::combine(second.returned.globals, joined,
      [](uint32_t, const ConstantRange &a, const ConstantRange &b) { return a.unionWith(b); });
  joined.set(*program.indexOf(g), ConstantRange(APInt(32, 11)));
  assert(joined.get(*program.indexOf(g)) == ConstantRange(APInt(32, 11)));

  // An unseen non-returning recursive function must also have a full-sized
  // return environment, even though callers will not consume it yet.
  Program fresh(mod);
  fresh.recursive = recursive;
  const auto &never = fresh.analyse(*fn, seed);
  assert(!never.returns && never.returned.globals.size() == 2);
  assert(never.returned.globals.get(*fresh.indexOf(g)).isFullSet());

  // Revisit a returning recursive summary with a differing global tree, so
  // recursive widening cannot take only the identical-subtree shortcut.
  seed.locals.find(fn->getArg(0))->second = ConstantRange(APInt(32, 0));
  seed.globals.set(*program.indexOf(h), ConstantRange(APInt(32, 5)));
  state.input = seed;
  state.ready = false;
  const auto &third = program.analyse(*fn, seed);
  assert(third.returns && third.returned.globals.size() == 2);
  assert(third.returned.globals.get(*program.indexOf(g)) == ConstantRange(APInt(32, 7)));
  assert(third.returned.globals.get(*program.indexOf(h)) ==
         (recursive ? ConstantRange::getFull(32) : ConstantRange(APInt(32, 5))));
}

int main() {
  testPersistentArrayRandomized();
  testStructuralSharing();
  testLargeGlobalsBranchesIntervals();
  testCalls(false);
  testCalls(true);
  testReturnBecomesUnreachable(false);
  testReturnBecomesUnreachable(true);
  return 0;
}
