// Compare local bitvector folds to native solver operations and exhaust i1.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/NoFolder.h>
#include <cassert>

using llvm::APInt;
using vereda::encode::Encoder;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  Terms t(s);
  auto raw = [&](Term term) { return t.solverTerm(term); };
  auto same = [&](Term folded, camada::SMTExprRef exact) {
    assert(s.checkSatAssuming({s.mkNot(s.mkEqual(raw(folded), exact))}) ==
           camada::CheckResult::UNSAT);
  };
  Term g = t.symbol("guard", s.mkBoolSort());
  for (unsigned w : {1u, 2u, 7u, 8u, 32u, 65u}) {
    auto c = [&](uint64_t k) { return t.bv(APInt(64, k).zextOrTrunc(w)); };
    Term x = t.symbol("input" + std::to_string(w), s.mkBVSort(w));
    Term min = t.bv(APInt::getSignedMinValue(w)), ones = t.bv(APInt::getAllOnes(w));
    auto divide = [&](Term a, Term b) {
      same(t.sdiv(a, b), s.mkBVSDiv(raw(a), raw(b)));
      same(t.srem(a, b), s.mkBVSRem(raw(a), raw(b)));
    };
    divide(c(0), x);
    divide(min, ones);
    divide(t.ite(g, min, c(2)), t.ite(g, ones, c(0)));
    for (Term k : {min, ones, c(3)}) {
      Term goal = c(1);
      auto check = [&](Term value, auto original) {
        same(t.eq(value, goal), s.mkEqual(original, raw(goal)));
        assert(t.eq(goal, value) == t.eq(value, goal));
      };
      check(t.add(x, k), s.mkBVAdd(raw(x), raw(k)));
      check(t.sub(x, k), s.mkBVSub(raw(x), raw(k)));
      check(t.sub(k, x), s.mkBVSub(raw(k), raw(x)));
      check(t.bvxor(x, k), s.mkBVXor(raw(x), raw(k)));
      check(t.bvnot(x), s.mkBVNot(raw(x)));
    }
    auto counts = [&](Term value) {
      for (bool leading : {false, true}) {
        auto result = raw(c(w));
        for (unsigned i = 0; i < w; ++i) {
          unsigned bit = leading ? i : w - 1 - i;
          auto set = s.mkEqual(s.mkBVExtract(bit, bit, raw(value)), raw(t.bv(1, 1)));
          result = s.mkIte(set, raw(c(w - i - 1)), result);
        }
        same(t.countZeros(value, leading), result);
      }
    };
    counts(x);
    counts(c(0));
    counts(min);
    if (w == 1)
      continue;
    unsigned k = w / 2;
    Term small = t.extract(x, k - 1, 0);
    Term low = t.zext(small, w - k);
    Term high = t.shl(x, c(k));
    for (Term other : {high, min, c(3), t.bvor(min, c(1))}) {
      same(t.bvor(low, other), s.mkBVOr(raw(low), raw(other)));
      same(t.bvxor(other, low), s.mkBVXor(raw(other), raw(low)));
    }
    counts(t.lshr(t.bvand(x, t.bv(APInt::getHighBitsSet(w, k))), c(1)));
    counts(t.concat(small, t.bv(0, w - k)));
    counts(low);
    counts(t.zext(t.extract(t.mul(x, c(4)), w - 1, 1), 1));
    if (w <= 8) {
      Term y = t.symbol("divisor" + std::to_string(w), s.mkBVSort(k));
      Term divisor = t.zext(y, w - k);
      divide(low, divisor);
      assert(t.sdiv(low, divisor) == t.udiv(low, divisor));
      assert(t.srem(low, divisor) == t.urem(low, divisor));
    }
  }

  llvm::LLVMContext ctx;
  llvm::Module module("bv", ctx);
  module.setDataLayout("e-p:64:64");
  vereda::memory::Memory memory(t, module.getDataLayout());
  Encoder enc(t, memory);
  auto *type = llvm::FunctionType::get(llvm::Type::getVoidTy(ctx), false);
  auto *fn = llvm::Function::Create(type, llvm::Function::ExternalLinkage, "test", module);
  llvm::IRBuilder<llvm::NoFolder> builder(llvm::BasicBlock::Create(ctx, "entry", fn));
  auto encode = [&](llvm::Value *v) {
    enc.encode(*llvm::cast<llvm::Instruction>(v));
    return enc.bound(v);
  };
  using P = llvm::CmpInst;
  for (bool a : {false, true})
    for (bool b : {false, true}) {
      auto *left = builder.getInt1(a), *right = builder.getInt1(b);
      assert(encode(builder.CreateAdd(left, right)) == t.boolean(a != b));
      assert(encode(builder.CreateSub(left, right)) == t.boolean(a != b));
      assert(encode(builder.CreateMul(left, right)) == t.boolean(a && b));
      for (auto pred : {P::ICMP_ULT, P::ICMP_ULE, P::ICMP_UGT, P::ICMP_UGE,
                        P::ICMP_SLT, P::ICMP_SLE, P::ICMP_SGT, P::ICMP_SGE})
        assert(encode(builder.CreateICmp(pred, left, right)) ==
               t.boolean(llvm::ICmpInst::compare(left->getValue(), right->getValue(), pred)));
    }
  for (auto id : {llvm::Intrinsic::cttz, llvm::Intrinsic::ctlz}) {
    auto *intr = llvm::Intrinsic::getOrInsertDeclaration(&module, id, {builder.getInt1Ty()});
    auto count = [&](bool input, bool poison) {
      auto *call = builder.CreateCall(intr, {builder.getInt1(input), builder.getInt1(poison)});
      assert(enc.intrinsic(*call));
      return enc.bound(call);
    };
    unsigned before = enc.symbolCount();
    assert(t.isFalse(count(true, true)));
    assert(t.isTrue(count(false, false)));
    assert(enc.symbolCount() == before);
    Term poison = count(false, true);
    assert(enc.symbolCount() == before + 1);
    assert(s.checkSatAssuming({raw(poison)}) == camada::CheckResult::SAT);
    assert(s.checkSatAssuming({s.mkNot(raw(poison))}) == camada::CheckResult::SAT);
  }
}
