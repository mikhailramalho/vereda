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
  Term h = t.symbol("other_guard", s.mkBoolSort());
  // An unequal constant arm exposes the guard on a scalar choice. Keep
  // the shared choice when the other arm contains an array read.
  {
    auto byte = s.mkBVSort(8);
    Term x = t.symbol("scalar", byte), index = t.symbol("index", byte);
    Term mem = t.symbol("memory", s.mkArraySort(byte, byte));
    Term read = t.select(mem, index), one = t.bv(1, 8), two = t.bv(2, 8);
    assert(t.eq(t.ite(g, x, one), two) == t.land(g, t.eq(x, two)));
    for (Term arm : {read, t.add(read, one)})
      for (Term choice : {t.ite(g, arm, one), t.ite(g, one, arm)}) {
        Term result = t.eq(choice, two);
        assert(raw(result)->getKind() == camada::SMTExprKind::Equal);
        same(result, s.mkEqual(raw(choice), raw(two)));
      }
  }
  auto compare = [&](Term a, Term b) {
    same(t.eq(a, b), s.mkEqual(raw(a), raw(b)));
    same(t.ult(a, b), s.mkBVUlt(raw(a), raw(b)));
    same(t.ule(a, b), s.mkBVUle(raw(a), raw(b)));
    same(t.slt(a, b), s.mkBVSlt(raw(a), raw(b)));
    same(t.sle(a, b), s.mkBVSle(raw(a), raw(b)));
  };
  auto overflow = [&](Term a, Term b) {
    same(t.uaddo(a, b), s.mkBVUAddOverflow(raw(a), raw(b)));
    same(t.saddo(a, b), s.mkBVSAddOverflow(raw(a), raw(b)));
    same(t.ssubo(a, b), s.mkBVSSubOverflow(raw(a), raw(b)));
    same(t.umulo(a, b), s.mkBVUMulOverflow(raw(a), raw(b)));
    same(t.smulo(a, b), s.mkBVSMulOverflow(raw(a), raw(b)));
  };
  for (unsigned w : {1u, 2u, 7u, 8u, 32u, 65u}) {
    auto c = [&](uint64_t k) { return t.bv(APInt(64, k).zextOrTrunc(w)); };
    Term x = t.symbol("input" + std::to_string(w), s.mkBVSort(w));
    Term min = t.bv(APInt::getSignedMinValue(w)), ones = t.bv(APInt::getAllOnes(w));
    Term y = t.symbol("y" + std::to_string(w), s.mkBVSort(w));
    Term z = t.symbol("z" + std::to_string(w), s.mkBVSort(w));
    Term equal = t.eq(x, y);
    for (auto [a, b] : {std::pair(t.add(x, z), t.add(z, y)),
                        std::pair(t.sub(x, z), t.sub(y, z)),
                        std::pair(t.sub(z, x), t.sub(z, y)),
                        std::pair(t.bvxor(x, z), t.bvxor(z, y)),
                        std::pair(t.bvnot(x), t.bvnot(y)),
                        std::pair(t.sub(x, y), c(0)),
                        std::pair(c(0), t.bvxor(x, y))}) {
      assert(t.eq(a, b) == equal);
      if (w <= 8)
        same(t.eq(a, b), s.mkEqual(raw(a), raw(b)));
    }
    for (auto v : {t.ite(g, x, min), t.ite(g, min, x)})
      same(t.eq(v, c(0)), s.mkEqual(raw(v), raw(c(0))));
    for (auto hi : {min, ones, c(1)}) {
      Term p = t.ite(g, hi, c(0)), q = t.ite(h, hi, c(0));
      assert(t.eq(p, q) == t.eq(g, h));
      compare(p, q);
      compare(p, t.ite(h, c(0), hi));
    }
    if (w <= 8)
      overflow(x, y);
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
    for (Term limit : {min, ones, c(0), c(1), c(1ull << k), t.bv(APInt::getLowBitsSet(w, k))}) {
      compare(low, limit);
      compare(limit, low);
    }
    if (w <= 8) {
      for (unsigned i = 1; i < w; ++i)
        for (unsigned j = 1; j < w; ++j) {
          auto left = t.extract(x, i - 1, 0), right = t.extract(y, j - 1, 0);
          for (Term a : {t.zext(left, w - i), t.sext(left, w - i)})
            for (Term b : {t.zext(right, w - j), t.sext(right, w - j)})
              overflow(a, b);
        }
    }
    if (w == 8) {
      Term smallY = t.extract(y, 2, 0);
      Term index = t.symbol("bounded", s.mkBVSort(w));
      t.bound(index, 8);
      Term factor = t.sext(smallY, 5);
      assert(t.isFalse(t.smulo(index, factor)));
      assert(s.checkSatAssuming({s.mkBVUlt(raw(index), raw(c(8))),
                                 s.mkBVSMulOverflow(raw(index), raw(factor))}) ==
             camada::CheckResult::UNSAT);
      for (Term a : {t.bvand(x, c(6)), t.lshr(x, c(5)), t.urem(x, c(7)),
                     t.concat(t.bv(0, 5), t.extract(x, 2, 0))}) {
        Term b = t.zext(smallY, 5);
        overflow(a, b);
        assert(t.isFalse(t.uaddo(a, b)) && t.isFalse(t.saddo(a, b)));
        assert(t.isFalse(t.ssubo(a, b)) && t.isFalse(t.umulo(a, b)));
        assert(t.isFalse(t.smulo(a, b)));
      }
    }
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
