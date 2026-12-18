// Float addition of a negation shares subtraction without expanding its DAG.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include "solver/model.h"
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  for (auto encoding : {camada::FPEncoding::Native, camada::FPEncoding::BV}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    auto &s = **solver;
    Terms t(s);
    // A small IEEE format makes an exhaustive symbolic equivalence check cheap.
    // BV equality also checks every NaN payload, sign and signalling bit.
    bool native = encoding == camada::FPEncoding::Native;
    auto sort = s.mkFPSort(native ? 5 : 3, native ? 10 : 3, encoding);
    auto a = s.mkSymbol("a", sort), b = s.mkSymbol("b", sort);
    for (auto mode : {camada::RM::ROUND_TO_EVEN, camada::RM::ROUND_TO_AWAY,
                      camada::RM::ROUND_TO_PLUS_INF, camada::RM::ROUND_TO_MINUS_INF,
                      camada::RM::ROUND_TO_ZERO}) {
      auto rm = s.mkRM(mode, encoding);
      // SMT equality distinguishes the zero signs and admits NaN.
      if (native && (mode == camada::RM::ROUND_TO_EVEN || mode == camada::RM::ROUND_TO_AWAY ||
                     mode == camada::RM::ROUND_TO_ZERO)) {
        auto before = s.mkFPToIntegral(s.mkFPNeg(a), rm);
        auto after = s.mkFPNeg(s.mkFPToIntegral(a, rm));
        assert(s.checkSatAssuming({s.mkNot(s.mkEqual(before, after))}) ==
               camada::CheckResult::UNSAT);
      }
      auto folded = native ? s.mkFPAdd(a,
          s.mkFPNeg(b, camada::FPNegBehavior::PreserveNaNPayload), rm) : s.mkFPSub(a, b, rm);
      assert(s.checkSatAssuming({s.mkNot(s.mkEqual(folded, s.mkFPSub(a, b, rm)))}) ==
             camada::CheckResult::UNSAT);
      for (unsigned width : {32, 64}) {
        auto full = width == 32 ? s.mkFP32Sort(encoding) : s.mkFP64Sort(encoding);
        // Both signs of zero, cancellation, infinities and signed NaNs.
        for (uint64_t bits : {uint64_t(0), uint64_t(1) << (width - 1),
                              width == 32 ? uint64_t(0x7f800000) : uint64_t(0x7ff0000000000000),
                              width == 32 ? uint64_t(0xff800001) : uint64_t(0xfff0000000000001)}) {
          auto v = s.mkBVToIEEEFP(t.solverTerm(t.bv(bits, width)), full);
          auto sum = native ? s.mkFPAdd(v,
              s.mkFPNeg(v, camada::FPNegBehavior::PreserveNaNPayload), rm) : s.mkFPSub(v, v, rm);
          assert(s.checkSatAssuming({s.mkNot(s.mkEqual(sum, s.mkFPSub(v, v, rm)))}) ==
                 camada::CheckResult::UNSAT);
        }
      }
    }
  }
  for (bool bv : {false, true}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    auto &s = **solver;
    Terms t(s);
    llvm::LLVMContext context;
    llvm::DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    vereda::encode::Encoder enc(t, mem, bv);
    // Deleted only after the loop: the encoder keeps bindings by address, and
    // a constant made later could reuse a deleted value's address (#2139).
    llvm::SmallVector<llvm::Value *, 4> made;
    for (auto *ty : {llvm::Type::getFloatTy(context), llvm::Type::getDoubleTy(context)}) {
      unsigned width = ty->isFloatTy() ? 32 : 64;
      Term a = enc.fromBits(t.symbol("bits-a" + std::to_string(width), s.mkBVSort(width)), ty);
      Term b = enc.fromBits(t.symbol("bits-b" + std::to_string(width), s.mkBVSort(width)), ty);
      // Keep primitive subtraction on arbitrary inputs. Canonicalize the
      // matching addition instead, in every rounding mode. This also tests
      // the ordinary/constrained path through the same fpBinary builder.
      auto *input = new llvm::Argument(ty, "input");
      enc.bind(input, b);
      auto *neg = llvm::UnaryOperator::CreateFNeg(input);
      enc.encode(*neg);
      for (auto [mode, solverMode] : {
               std::pair{llvm::RoundingMode::NearestTiesToEven, camada::RM::ROUND_TO_EVEN},
               std::pair{llvm::RoundingMode::NearestTiesToAway, camada::RM::ROUND_TO_AWAY},
               std::pair{llvm::RoundingMode::TowardPositive, camada::RM::ROUND_TO_PLUS_INF},
               std::pair{llvm::RoundingMode::TowardNegative, camada::RM::ROUND_TO_MINUS_INF},
               std::pair{llvm::RoundingMode::TowardZero, camada::RM::ROUND_TO_ZERO}}) {
        Term sub = enc.fpBinary(llvm::Instruction::FSub, a, b, ty, mode);
        auto encoding = bv ? camada::FPEncoding::BV : camada::FPEncoding::Native;
        auto sort = width == 32 ? s.mkFP32Sort(encoding) : s.mkFP64Sort(encoding);
        auto x = bv ? s.mkBVToIEEEFP(t.solverTerm(a), sort) : t.solverTerm(a);
        auto y = bv ? s.mkBVToIEEEFP(t.solverTerm(b), sort) : t.solverTerm(b);
        auto expected = s.mkFPSub(x, y, s.mkRM(solverMode, encoding));
        if (bv)
          expected = s.mkIEEEFPToBV(expected);
        assert(*t.solverTerm(sub) == *expected);
        if (!bv) {
          assert(t.solverTerm(sub)->getKind() == camada::SMTExprKind::FPSub);
          assert(*t.solverTerm(enc.fpBinary(llvm::Instruction::FAdd, a, enc.value(neg), ty, mode)) ==
                 *t.solverTerm(sub));
          assert(*t.solverTerm(enc.fpBinary(llvm::Instruction::FSub, a, enc.value(neg), ty, mode)) ==
                 *t.solverTerm(enc.fpBinary(llvm::Instruction::FAdd, a, b, ty, mode)));
        }
        for (uint64_t raw : {uint64_t(0), uint64_t(1) << (width - 1),
                             width == 32 ? uint64_t(0x43803333) : uint64_t(0x4070066666666666),
                             width == 32 ? uint64_t(0x7f800000) : uint64_t(0x7ff0000000000000),
                             width == 32 ? uint64_t(0xff800001) : uint64_t(0xfff0000000000001)}) {
          llvm::APFloat f(ty->isFloatTy() ? llvm::APFloat::IEEEsingle() : llvm::APFloat::IEEEdouble(),
                          llvm::APInt(width, raw));
          Term positive = enc.value(llvm::ConstantFP::get(context, f));
          f.changeSign();
          Term negative = enc.value(llvm::ConstantFP::get(context, f));
          auto sum = enc.fpBinary(llvm::Instruction::FAdd, a, negative, ty, mode);
          auto difference = enc.fpBinary(llvm::Instruction::FSub, a, positive, ty, mode);
          if (!bv)
            assert(*t.solverTerm(sum) == *t.solverTerm(difference));
        }
      }
      made.append({neg, input});
      Term c = t.symbol("condition" + std::to_string(width), s.mkBoolSort());
      Term selected = t.ite(c, enc.toBits(a, ty), enc.toBits(b, ty));
      Term result = enc.fromBits(selected, ty);
      // Keep the conversion outside choices of computed expressions.
      auto sort = width == 32 ? s.mkFP32Sort(camada::FPEncoding::Native)
                              : s.mkFP64Sort(camada::FPEncoding::Native);
      auto original = s.mkBVToIEEEFP(t.solverTerm(selected), sort);
      assert(*t.solverTerm(result) == *(bv ? t.solverTerm(selected) : original));
      auto expected = s.mkIte(t.solverTerm(c),
          s.mkBVToIEEEFP(t.solverTerm(enc.toBits(a, ty)), sort),
          s.mkBVToIEEEFP(t.solverTerm(enc.toBits(b, ty)), sort));
      assert(s.checkSatAssuming({s.mkNot(s.mkEqual(original, expected))}) ==
             camada::CheckResult::UNSAT);

      // Symbolic native floats include both signed zeros, infinities and NaN.
      if (!bv) {
        Term x = t.symbol("x" + std::to_string(width), sort);
        Term y = t.symbol("y" + std::to_string(width), sort);
        // Storing and reassembling a float leaves the solver model live.
        // A partial read must use the same exact bits across a pop.
        Term sum = enc.fpBinary(llvm::Instruction::FAdd, x, y, ty);
        auto one = t.solverTerm(t.bv(width == 32 ? 0x3f800000ULL : 0x3ff0000000000000ULL, width));
        auto value = s.mkBVToIEEEFP(one, sort);
        assert(s.checkSatAssuming({s.mkEqual(t.solverTerm(sum), value)}) ==
               camada::CheckResult::SAT);
        Term spill = enc.toBits(sum, ty);
        Term high = t.extract(spill, width - 1, width - 8);
        Term low = t.extract(spill, width - 9, 0);
        assert(enc.fromBits(t.concat(high, low), ty) == sum);
        vereda::solver::Model model(s, t);
        assert(model.value(high) && model.value(high)->getZExtValue() == 0x3f);
        assert(model.value(spill) && model.value(spill)->getBitWidth() == width);
        s.push();
        auto byte = t.solverTerm(high);
        s.pop();
        assert(s.checkSatAssuming({s.mkEqual(t.solverTerm(sum), value),
                                   s.mkNot(s.mkEqual(byte, t.solverTerm(t.bv(0x3f, 8))))}) ==
               camada::CheckResult::UNSAT);
        Term bits = t.ite(c, enc.toBits(x, ty), enc.toBits(y, ty));
        Term recovered = enc.fromBits(bits, ty);
        assert(recovered == t.ite(c, x, y));
        auto raw = s.mkBVToIEEEFP(t.solverTerm(bits), sort);
        assert(s.checkSatAssuming({s.mkNot(s.mkEqual(raw, t.solverTerm(recovered)))}) ==
               camada::CheckResult::UNSAT);
      }
    }
    for (llvm::Value *v : made)
      v->deleteValue();
  }
}
