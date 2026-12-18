// llvm.fptosi.sat and llvm.fptoui.sat against a native reference: every
// half, float and double at i1 and i8, and the boundaries of i7, i32, i33,
// i64 and i100 in every float type, symbolically (native and fp2bv) and
// folded.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/Module.h>
#include <cassert>
#include <cstring>
#include <utility>
#include <vector>

using namespace llvm;
using vereda::encode::Term;
using vereda::encode::Terms;

// LangRef's semantics, in __float128, which holds every input exactly:
// truncation leaves v below lo iff v <= lo - 1, and at least hi iff v >= hi.
static APInt reference(const APFloat &x, unsigned w, bool sign) {
  if (x.isNaN())
    return APInt(w, 0);
  APFloat quad = x;
  bool lost;
  quad.convert(APFloat::IEEEquad(), APFloat::rmTowardZero, &lost);
  assert(!lost);
  __float128 v;
  std::memcpy(&v, quad.bitcastToAPInt().getRawData(), sizeof v);
  __float128 hi = (unsigned __int128)1 << (sign ? w - 1 : w), lo = sign ? -hi : 0;
  if (v <= lo - 1)
    return sign ? APInt::getSignedMinValue(w) : APInt(w, 0);
  if (v >= hi)
    return sign ? APInt::getSignedMaxValue(w) : APInt::getMaxValue(w);
  unsigned __int128 n = sign ? (unsigned __int128)(__int128)v : (unsigned __int128)v;
  return APInt(128, {uint64_t(n), uint64_t(n >> 64)}).trunc(w);
}

int main() {
  LLVMContext context;
  Module m("fptosi_sat", context);
  // Every value made, deleted only at the end: the encoder keeps bindings by
  // address, and a value made after one was deleted could reuse its address
  // and read its term (#2139).
  std::vector<Value *> made;
  Type *half = Type::getHalfTy(context), *flt = Type::getFloatTy(context),
       *dbl = Type::getDoubleTy(context);
  for (bool bv : {false, true}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    auto &s = **solver;
    Terms t(s);
    DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    vereda::encode::Encoder enc(t, mem, bv);
    // Checks every input whose bits lie in one of the spans. The reference
    // is monotone in the bits within a span (one sign, or the NaNs), so a
    // span splits by binary search into runs of inputs with one result,
    // and each run is one query.
    auto check = [&](Type *ty, unsigned w, const std::vector<std::pair<APInt, APInt>> &spans) {
      const fltSemantics &sem = ty->getFltSemantics();
      unsigned bits = ty->getPrimitiveSizeInBits();
      Term raw = t.symbol("x" + std::to_string(bits) + "_" + std::to_string(w), s.mkBVSort(bits));
      auto *x = new Argument(ty, "x");
      made.push_back(x);
      enc.bind(x, enc.fromBits(raw, ty));
      Type *ity = IntegerType::get(context, w);
      for (bool sign : {true, false}) {
        Function *f = Intrinsic::getOrInsertDeclaration(
            &m, sign ? Intrinsic::fptosi_sat : Intrinsic::fptoui_sat, {ity, ty});
        CallInst *call = CallInst::Create(f, {x});
        made.push_back(call);
        assert(enc.intrinsic(*call));
        Term r = enc.value(call);
        auto want = [&](const APInt &b) { return reference(APFloat(sem, b), w, sign); };
        auto expected = [&](const APInt &v) { return w == 1 ? t.boolean(v[0]) : t.bv(v); };
        for (auto [first, last] : spans)
          for (APInt lo = first;;) {
            APInt v = want(lo), end = lo, hi = last;
            while (end != hi) { // the last input in the run
              APInt mid = end + (hi - end + 1).lshr(1);
              if (want(mid) == v)
                end = mid;
              else
                hi = mid - 1;
            }
            // Folded: a constant argument gives the constant result.
            for (const APInt &b : {lo, end}) {
              CallInst *folded = CallInst::Create(f, {ConstantFP::get(ty, APFloat(sem, b))});
              made.push_back(folded);
              assert(enc.intrinsic(*folded));
              assert(t.isTrue(t.eq(enc.value(folded), expected(v))));
            }
            // Symbolic: no input in the run gives another result.
            if (s.checkSatAssuming({t.solverTerm(t.uge(raw, t.bv(lo))),
                                    t.solverTerm(t.ule(raw, t.bv(end))),
                                    t.solverTerm(t.lnot(t.eq(r, expected(v))))}) !=
                camada::CheckResult::UNSAT) {
              fprintf(stderr, "%s i%u %s: bits %s..%s\n", sign ? "fptosi" : "fptoui", w,
                      bv ? "bv" : "native", toString(lo, 16, false).c_str(),
                      toString(end, 16, false).c_str());
              assert(false);
            }
            if (end == last)
              break;
            lo = end + 1;
          }
      }
    };
    // Every half, float and double at i1 and i8: each sign from zero to
    // infinity, then the NaNs.
    for (Type *ty : {half, flt, dbl}) {
      unsigned bits = ty->getPrimitiveSizeInBits();
      APInt inf = APFloat::getInf(ty->getFltSemantics()).bitcastToAPInt();
      APInt signBit = APInt::getSignMask(bits);
      std::vector<std::pair<APInt, APInt>> spans = {
          {APInt(bits, 0), inf}, {signBit, signBit | inf},
          {inf + 1, signBit - 1}, {(signBit | inf) + 1, APInt::getAllOnes(bits)}};
      check(ty, 1, spans);
      check(ty, 8, spans);
    }
    // Wider and odd widths: the powers of two that bound them, with neighbours, in
    // every float type, and the specials.
    for (Type *ty : {half, flt, dbl, Type::getX86_FP80Ty(context), Type::getFP128Ty(context)}) {
      const fltSemantics &sem = ty->getFltSemantics();
      std::vector<std::pair<APInt, APInt>> spans;
      auto add = [&](APFloat f) {
        APFloat down = f, up = f;
        down.next(true);
        up.next(false);
        for (const APFloat &g : {f, down, up})
          spans.emplace_back(g.bitcastToAPInt(), g.bitcastToAPInt());
      };
      for (bool neg : {false, true}) {
        for (const APFloat &f : {APFloat::getZero(sem, neg), APFloat::getInf(sem, neg),
                                 APFloat::getNaN(sem, neg), APFloat::getSNaN(sem, neg),
                                 APFloat::getLargest(sem, neg), APFloat::getSmallest(sem, neg)})
          spans.emplace_back(f.bitcastToAPInt(), f.bitcastToAPInt());
        for (int e : {0, 6, 7, 31, 32, 33, 63, 64, 99, 100}) {
          APFloat f = scalbn(APFloat(sem, "1"), e, APFloat::rmNearestTiesToEven);
          if (neg)
            f.changeSign();
          if (f.isFinite()) {
            add(f);
            add(f - APFloat(sem, "1")); // 2^e - 1, rounded
          }
        }
      }
      for (const char *d : {"0.5", "-0.5", "-0.99", "1.5", "-1"})
        add(APFloat(sem, d));
      for (unsigned w : {7u, 32u, 33u, 64u, 100u})
        check(ty, w, spans);
    }
  }
  for (Value *v : llvm::reverse(made)) // users before the values they use
    v->deleteValue();
  return 0;
}
