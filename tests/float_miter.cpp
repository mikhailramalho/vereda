// Float subtraction shares addition's form without changing IEEE values or bits.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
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
      auto folded = t.fpSubtract(a, b, rm);
      if (native)
        assert(folded->getKind() == camada::SMTExprKind::FPAdd);
      assert(*folded == *(native ? s.mkFPAdd(a,
          s.mkFPNeg(b, camada::FPNegBehavior::PreserveNaNPayload), rm) : s.mkFPSub(a, b, rm)));
      assert(s.checkSatAssuming({s.mkNot(s.mkEqual(folded, s.mkFPSub(a, b, rm)))}) ==
             camada::CheckResult::UNSAT);
      for (unsigned width : {32, 64}) {
        auto full = width == 32 ? s.mkFP32Sort(encoding) : s.mkFP64Sort(encoding);
        auto x = s.mkSymbol("x" + std::to_string(width), full);
        auto y = s.mkSymbol("y" + std::to_string(width), full);
        assert(*t.fpSubtract(x, y, rm) == *(native ? s.mkFPAdd(x,
            s.mkFPNeg(y, camada::FPNegBehavior::PreserveNaNPayload), rm) : s.mkFPSub(x, y, rm)));
        // Both signs of zero, cancellation, infinities and signed NaNs.
        for (uint64_t bits : {uint64_t(0), uint64_t(1) << (width - 1),
                              width == 32 ? uint64_t(0x7f800000) : uint64_t(0x7ff0000000000000),
                              width == 32 ? uint64_t(0xff800001) : uint64_t(0xfff0000000000001)}) {
          auto v = s.mkBVToIEEEFP(t.solverTerm(t.bv(bits, width)), full);
          assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.fpSubtract(v, v, rm),
                                                      s.mkFPSub(v, v, rm)))}) ==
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
    for (auto *ty : {llvm::Type::getFloatTy(context), llvm::Type::getDoubleTy(context)}) {
      unsigned width = ty->isFloatTy() ? 32 : 64;
      Term a = enc.fromBits(t.symbol("bits-a" + std::to_string(width), s.mkBVSort(width)), ty);
      Term b = enc.fromBits(t.symbol("bits-b" + std::to_string(width), s.mkBVSort(width)), ty);
      Term c = t.symbol("condition" + std::to_string(width), s.mkBoolSort());
      Term selected = t.ite(c, enc.toBits(a, ty), enc.toBits(b, ty));
      Term result = enc.fromBits(selected, ty);
      assert(result == t.ite(c, a, b));
      // Arbitrary inputs include every NaN bit pattern. The fold is at the
      // FP value level; BV mode keeps the original payload bits as well.
      auto sort = width == 32 ? s.mkFP32Sort(camada::FPEncoding::Native)
                              : s.mkFP64Sort(camada::FPEncoding::Native);
      auto original = s.mkBVToIEEEFP(t.solverTerm(selected), sort);
      auto expected = s.mkIte(t.solverTerm(c),
          s.mkBVToIEEEFP(t.solverTerm(enc.toBits(a, ty)), sort),
          s.mkBVToIEEEFP(t.solverTerm(enc.toBits(b, ty)), sort));
      assert(s.checkSatAssuming({s.mkNot(s.mkEqual(original, expected))}) ==
             camada::CheckResult::UNSAT);
    }
  }
}
