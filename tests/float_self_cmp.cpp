// Aliased floating operands retain IEEE NaN semantics for every predicate.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <cassert>
#include <cstdio>

using namespace llvm;
using vereda::encode::Encoder;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  for (bool bv : {false, true}) for (unsigned width : {32, 64, 80}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    auto &s = **solver;
    Terms t(s);
    DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Encoder enc(t, mem, bv);
    LLVMContext context;
    Module module("self-compare", context);
    Type *ty = width == 32 ? Type::getFloatTy(context) : width == 64 ?
               Type::getDoubleTy(context) : Type::getX86_FP80Ty(context);
    auto *fn = Function::Create(FunctionType::get(Type::getVoidTy(context), {ty, ty}, false),
                                GlobalValue::ExternalLinkage, "test", module);
    auto *block = BasicBlock::Create(context, "entry", fn);
    Term bits = t.symbol("bits", s.mkBVSort(width == 80 ? 79 : width));
    Term stored = bits;
    if (width == 80) {
      Term exp = t.extract(bits, 77, 63);
      Term integer = t.ite(t.eq(exp, t.bv(0, 15)), t.bv(0, 1), t.bv(1, 1));
      stored = t.concat(t.concat(t.extract(bits, 78, 63), integer), t.extract(bits, 62, 0));
    }
    Term input = enc.fromBits(stored, ty);
    enc.bind(fn->getArg(0), input);
    enc.bind(fn->getArg(1), input); // distinct LLVM values, identical encoded operands
    auto encoding = bv || width == 80 ? camada::FPEncoding::BV : camada::FPEncoding::Native;
    unsigned exp = width == 32 ? 8 : width == 64 ? 11 : 15;
    unsigned sig = width == 32 ? 23 : width == 64 ? 52 : 63;
    auto fp = s.mkBVToIEEEFP(t.solverTerm(bits), s.mkFPSort(exp, sig, encoding));
    auto cmp = [&](CmpInst::Predicate pred) {
      auto *inst = new FCmpInst(block, pred, fn->getArg(0), fn->getArg(1));
      enc.encode(*inst);
      return enc.bound(inst);
    };
    Term nan = cmp(CmpInst::FCMP_UNO);
    auto original = [&](CmpInst::Predicate p) -> camada::SMTExprRef {
      auto eq = s.mkFPEqual(fp, fp), n = s.mkFPIsNaN(fp);
      switch (p) {
      case CmpInst::FCMP_FALSE: return s.mkBool(false);
      case CmpInst::FCMP_TRUE: return s.mkBool(true);
      case CmpInst::FCMP_OEQ: return eq;
      case CmpInst::FCMP_ONE: return s.mkAnd(s.mkNot(n), s.mkNot(eq));
      case CmpInst::FCMP_OLT: return s.mkFPLt(fp, fp);
      case CmpInst::FCMP_OLE: return s.mkFPLe(fp, fp);
      case CmpInst::FCMP_OGT: return s.mkFPGt(fp, fp);
      case CmpInst::FCMP_OGE: return s.mkFPGe(fp, fp);
      case CmpInst::FCMP_UNE: return s.mkNot(eq);
      case CmpInst::FCMP_UEQ: return s.mkOr(n, eq);
      case CmpInst::FCMP_ULT: return s.mkNot(s.mkFPGe(fp, fp));
      case CmpInst::FCMP_ULE: return s.mkNot(s.mkFPGt(fp, fp));
      case CmpInst::FCMP_UGT: return s.mkNot(s.mkFPLe(fp, fp));
      case CmpInst::FCMP_UGE: return s.mkNot(s.mkFPLt(fp, fp));
      case CmpInst::FCMP_UNO: return n;
      case CmpInst::FCMP_ORD: return s.mkNot(n);
      default: llvm_unreachable("predicate");
      }
    };
    for (unsigned i = CmpInst::FIRST_FCMP_PREDICATE; i <= CmpInst::LAST_FCMP_PREDICATE; ++i) {
      auto p = static_cast<CmpInst::Predicate>(i);
      Term result = cmp(p), expected;
      switch (p) {
      case CmpInst::FCMP_FALSE: case CmpInst::FCMP_OLT:
      case CmpInst::FCMP_OGT: case CmpInst::FCMP_ONE: expected = t.boolean(false); break;
      case CmpInst::FCMP_TRUE: case CmpInst::FCMP_ULE:
      case CmpInst::FCMP_UGE: case CmpInst::FCMP_UEQ: expected = t.boolean(true); break;
      case CmpInst::FCMP_OEQ: case CmpInst::FCMP_OLE:
      case CmpInst::FCMP_OGE: case CmpInst::FCMP_ORD: expected = t.lnot(nan); break;
      default: expected = nan; break;
      }
      if (t.constant(expected)) {
        if (result != expected)
          std::fprintf(stderr, "self comparison: bv=%d width=%u predicate=%u did not fold\n", bv, width, i);
        assert(result == expected);
      } else {
        assert(!t.constant(result)); // symbolic bits include NaN and numeric values
      }
      // Symbolic bits quantify over zeros, infinities, and every NaN payload.
      assert(s.checkSatAssuming({s.mkNot(s.mkEqual(original(p), t.solverTerm(result)))}) ==
             camada::CheckResult::UNSAT);
    }
    auto parent = enc.facts;
    Term nonnan = cmp(CmpInst::FCMP_ORD);
    enc.learn(nonnan, enc.facts);
    assert(t.isTrue(cmp(CmpInst::FCMP_OEQ)));
    assert(t.isFalse(cmp(CmpInst::FCMP_UNE)));
    enc.facts = parent;
    assert(!t.constant(cmp(CmpInst::FCMP_OEQ)));
    assert(s.checkSatAssuming({t.solverTerm(cmp(CmpInst::FCMP_UNE))}) == camada::CheckResult::SAT);
    enc.learn(cmp(CmpInst::FCMP_UNO), enc.facts);
    assert(t.isFalse(cmp(CmpInst::FCMP_OEQ)));
    enc.facts = parent;
    assert(!t.constant(cmp(CmpInst::FCMP_OEQ)));
    // The same undef LLVM Value has independent choices at each use.
    Value *undef = UndefValue::get(ty);
    auto *u = new FCmpInst(block, CmpInst::FCMP_OLT, undef, undef);
    enc.encode(*u);
    Term arbitrary = enc.bound(u);
    assert(!t.constant(arbitrary));
    assert(s.checkSatAssuming({t.solverTerm(arbitrary)}) == camada::CheckResult::SAT);
    assert(s.checkSatAssuming({t.solverTerm(t.lnot(arbitrary))}) == camada::CheckResult::SAT);
  }
}
