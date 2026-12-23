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
  for (unsigned w : {1u, 4u, 8u}) {
    Term x = t.symbol("div_x" + std::to_string(w), s.mkBVSort(w));
    Term y = t.symbol("div_y" + std::to_string(w), s.mkBVSort(w));
    Term a = t.sext(x, 8), b = t.sext(y, 8), u = t.zext(x, 8);
    Term c = t.bv(3, w + 8), d = t.bv(4, w + 8);
    same(t.sdiv(a, b), s.mkBVSDiv(raw(a), raw(b)));
    same(t.srem(a, b), s.mkBVSRem(raw(a), raw(b)));
    same(t.sdiv(a, c), s.mkBVSDiv(raw(a), raw(c)));
    same(t.srem(a, c), s.mkBVSRem(raw(a), raw(c)));
    same(t.udiv(u, c), s.mkBVUDiv(raw(u), raw(c)));
    same(t.urem(u, c), s.mkBVURem(raw(u), raw(c)));
    same(t.ashr(a, c), s.mkBVAshr(raw(a), raw(c)));
    for (auto z : {t.shl(a, c), t.mul(a, d)})
      same(t.ashr(z, c), s.mkBVAshr(raw(z), raw(c)));
  }
  {
    Term a = t.symbol("path_x", s.mkBVSort(8)), b = t.symbol("path_y", s.mkBVSort(8));
    auto bounds = [&](Term x) -> std::optional<Terms::Bounds> {
      if (x == a)
        return Terms::Bounds{0, 5, 0, 5};
      if (x == b)
        return Terms::Bounds{6, 20, 6, 20};
      return std::nullopt;
    };
    assert(t.assuming(t.udiv(a, b), bounds) == t.bv(0, 8));
    assert(t.assuming(t.urem(a, b), bounds) == a);
    assert(t.assuming(t.sdiv(a, b), bounds) == t.udiv(a, b));
    assert(t.assuming(t.srem(a, b), bounds) == t.urem(a, b));
    assert(t.assuming(t.ashr(a, b), bounds) == t.lshr(a, b));
  }
  Term g = t.symbol("guard", s.mkBoolSort());
  Term h = t.symbol("other_guard", s.mkBoolSort());
  Term j = t.symbol("third_guard", s.mkBoolSort());
  assert(t.lor(t.land(h, g), t.land(t.lnot(h), g)) == g);
  for (Term left : {t.land(g, h), t.land(h, g)})
    for (Term right : {t.land(g, j), t.land(j, g)})
      same(t.lor(left, right), s.mkOr(raw(left), raw(right)));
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
    for (bool sign : {false, true}) {
      auto extend = [&](Term v) { return sign ? t.sext(v, 7) : t.zext(v, 7); };
      Term a = extend(x), b = extend(y);
      same(t.bvand(a, b), s.mkBVAnd(raw(a), raw(b)));
      same(t.bvor(a, b), s.mkBVOr(raw(a), raw(b)));
      same(t.bvxor(a, b), s.mkBVXor(raw(a), raw(b)));
      same(t.bvnot(a), s.mkBVNot(raw(a)));
      Term opposite = extend(t.bvnot(x));
      same(t.bvand(a, opposite), s.mkBVAnd(raw(a), raw(opposite)));
      same(t.bvor(opposite, a), s.mkBVOr(raw(opposite), raw(a)));
      same(t.bvxor(a, opposite), s.mkBVXor(raw(a), raw(opposite)));
    }
    compare(t.concat(x, y), t.concat(x, z));
    compare(t.concat(x, z), t.concat(y, z));
    compare(t.concat(min, x), t.concat(c(1), y));
    for (auto k : {c(6), c(7)}) {
      Term product = t.mul(x, k);
      same(t.eq(product, c(13)), s.mkEqual(raw(product), raw(c(13))));
      same(t.eq(product, t.mul(y, k)), s.mkEqual(raw(product), raw(t.mul(y, k))));
    }
    same(t.mul(x, ones), s.mkBVMul(raw(x), raw(ones)));
    same(t.sdiv(x, ones), s.mkBVSDiv(raw(x), raw(ones)));
    same(t.srem(x, ones), s.mkBVSRem(raw(x), raw(ones)));
    same(t.udiv(c(0), x), s.mkBVUDiv(raw(c(0)), raw(x)));
    same(t.urem(c(0), x), s.mkBVURem(raw(c(0)), raw(x)));
    for (Term k : {c(0), c(1), min, ones, t.add(min, c(1)), t.sub(ones, c(1))}) {
      compare(x, k);
      compare(k, x);
      compare(t.concat(ones, x), t.concat(min, k));
      compare(t.concat(ones, k), t.concat(ones, x));
    }
    Term positive = t.zext(x, 1);
    assert(t.sext(positive, 1) == t.zext(x, 2));
    assert(t.ashr(positive, t.zext(y, 1)) == t.lshr(positive, t.zext(y, 1)));
    assert(t.isFalse(t.eq(t.concat(x, c(0)), t.concat(c(0), c(1)))));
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

  // Compare every slice of a small word, and boundary slices at larger
  // widths, with the native operations before any local simplification.
  for (unsigned w : {1u, 5u, 32u, 64u, 129u}) {
    auto c = [&](unsigned k) { return t.bv(APInt(w, k)); };
    Term x = t.symbol("slice" + std::to_string(w), s.mkBVSort(w));
    auto slices = [&](Term value, auto native) {
      for (unsigned h = 0; h < w; ++h)
        for (unsigned l = 0; l <= h; ++l)
          if (w <= 5 || ((l == 1 || l == w / 2) && h >= w - 2))
            same(t.extract(value, h, l), s.mkBVExtract(h, l, native));
    };
    for (unsigned left : {0u, w / 2, w - 1, w}) {
      auto shift = raw(c(left));
      slices(t.ashr(x, c(left)), s.mkBVAshr(raw(x), shift));
      slices(t.lshr(x, c(left)), s.mkBVLshr(raw(x), shift));
      Term scale = t.bv(APInt(w, 1).shl(left));
      auto product = s.mkBVMul(raw(scale), raw(x));
      slices(t.mul(scale, x), product);
      for (unsigned by : {0u, left, w - 1, w}) {
        same(t.lshr(t.shl(x, c(left)), c(by)),
             s.mkBVLshr(s.mkBVShl(raw(x), shift), raw(c(by))));
        same(t.lshr(t.mul(x, scale), c(by)), s.mkBVLshr(product, raw(c(by))));
      }
    }
    if (w == 1)
      continue;
    unsigned k = w / 2;
    Term y = t.symbol("part" + std::to_string(w), s.mkBVSort(k));
    Term z = t.zext(y, w - k), sign = t.sext(y, w - k);
    Term joined = t.concat(t.extract(x, w - k - 1, 0), y);
    for (Term term : {z, sign, joined}) {
      slices(term, raw(term));
      for (Term mask : {c(5), t.bv(APInt::getHighBitsSet(w, k))})
        same(t.bvand(term, mask), s.mkBVAnd(raw(term), raw(mask)));
    }
    same(t.lshr(z, c(1)), s.mkBVLshr(raw(z), raw(c(1))));
  }

  // Both arms have a constant projected field despite symbolic low bits.
  Term tail = t.symbol("symbolic_tail", s.mkBVSort(4));
  Term negative = t.concat(t.bv(11, 4), tail);
  Term positive = t.concat(t.bv(3, 4), tail);
  Term mask = t.bv(0x37, 8);
  Term masked = t.bvand(negative, mask);
  assert(masked == t.concat(t.bv(3, 4), t.bvand(tail, t.bv(7, 4))));
  same(masked, s.mkBVAnd(raw(negative), raw(mask)));
  Term tagged = t.concat(tail, t.bv(15, 4));
  assert(t.bvand(mask, tagged) == t.concat(t.bvand(tail, t.bv(3, 4)), t.bv(7, 4)));
  same(t.bvand(mask, tagged), s.mkBVAnd(raw(tagged), raw(mask)));
  Term joined = t.ite(g, t.ashr(negative, t.bv(2, 8)), t.ashr(positive, t.bv(2, 8)));
  Term fieldChoice = t.extract(joined, 7, 4);
  assert(fieldChoice == t.ite(g, t.bv(14, 4), t.bv(0, 4)));
  same(fieldChoice, s.mkBVExtract(7, 4, raw(joined)));

  // Width alone bounds a truncated unknown. A nonzero symbolic divisor
  // tightens a quotient, but zero can still yield all ones.
  Term a = t.symbol("numerator", s.mkBVSort(8));
  Term b = t.symbol("divisor", s.mkBVSort(8));
  Term field = t.extract(a, 5, 2);
  assert(t.range(field) && t.range(field)->hi == 15);
  Term divisor = t.add(t.zext(field, 4), t.bv(2, 8));
  Term quotient = t.udiv(b, divisor);
  assert(t.range(quotient) && t.range(quotient)->hi == 127);
  assert(t.bvand(quotient, t.bv(127, 8)) == quotient);
  same(quotient, s.mkBVUDiv(raw(b), raw(divisor)));
  // A contradictory path can give a bare symbol an empty interval.
  assert(!t.range(t.udiv(a, b), [&](Term term) -> std::optional<Terms::Bounds> {
    if (term == b)
      return Terms::Bounds{1, 0, 0, 0};
    return std::nullopt;
  }));
  Term maybeZero = t.zext(field, 4);
  Term possible = t.udiv(b, maybeZero);
  auto bounds = t.range(possible);
  assert(!bounds || bounds->hi == 255);
  same(t.bvand(possible, t.bv(127, 8)),
       s.mkBVAnd(s.mkBVUDiv(raw(b), raw(maybeZero)), raw(t.bv(127, 8))));
  for (Term bits : {t.bvor(quotient, divisor), t.bvxor(divisor, quotient)}) {
    assert(t.range(bits) && t.range(bits)->hi == 127);
    same(t.bvand(bits, t.bv(127, 8)), s.mkBVAnd(raw(bits), raw(t.bv(127, 8))));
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
