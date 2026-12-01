// Small floating choices retain IEEE semantics while comparisons fold.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <cassert>
#include <string>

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
    Term xb = t.symbol("x", s.mkBVSort(width == 80 ? 79 : width));
    Term yb = t.symbol("y", s.mkBVSort(width == 80 ? 79 : width));
    auto input = [&](Term bits) {
      if (width == 80) {
        Term exp = t.extract(bits, 77, 63);
        Term integer = t.ite(t.eq(exp, t.bv(0, 15)), t.bv(0, 1), t.bv(1, 1));
        bits = t.concat(t.concat(t.extract(bits, 78, 63), integer), t.extract(bits, 62, 0));
      }
      return enc.fromBits(bits, ty);
    };
    Term x = input(xb), y = input(yb);
    enc.bind(fn->getArg(0), x);
    enc.bind(fn->getArg(1), y);
    auto cmp = [&](CmpInst::Predicate pred, Term a, Term b) {
      enc.bind(fn->getArg(0), a); enc.bind(fn->getArg(1), b);
      auto *inst = new FCmpInst(block, pred, fn->getArg(0), fn->getArg(1));
      enc.encode(*inst);
      return enc.bound(inst);
    };
    Term g = cmp(CmpInst::FCMP_OLT, x, y);
    Term minimum = t.ite(g, x, y);
    assert(t.isFalse(cmp(CmpInst::FCMP_OGT, minimum, x)));
    assert(t.isFalse(cmp(CmpInst::FCMP_OLT, x, minimum)));
    // NaN prevents the stronger claim that minimum is always ordered <= x.
    assert(!t.constant(cmp(CmpInst::FCMP_OLE, minimum, x)));
    auto encoding = bv || width == 80 ? camada::FPEncoding::BV : camada::FPEncoding::Native;
    unsigned exp = width == 32 ? 8 : width == 64 ? 11 : 15;
    unsigned sig = width == 32 ? 23 : width == 64 ? 52 : 63;
    auto sort = s.mkFPSort(exp, sig, encoding);
    auto fx = s.mkBVToIEEEFP(t.solverTerm(xb), sort);
    auto fy = s.mkBVToIEEEFP(t.solverTerm(yb), sort);
    for (bool arbitrary : {false, true}) {
      Term guard = arbitrary ? t.symbol("unrelated", s.mkBoolSort()) : g;
      Term choice = t.ite(guard, x, y);
      auto selected = s.mkIte(t.solverTerm(guard), fx, fy);
      auto original = [&](CmpInst::Predicate p, bool swapped) -> camada::SMTExprRef {
        auto a = swapped ? fx : selected, b = swapped ? selected : fx;
        auto eq = s.mkFPEqual(a, b), n = s.mkOr(s.mkFPIsNaN(a), s.mkFPIsNaN(b));
        switch (p) {
        case CmpInst::FCMP_FALSE: return s.mkBool(false);
        case CmpInst::FCMP_TRUE: return s.mkBool(true);
        case CmpInst::FCMP_OEQ: return eq;
        case CmpInst::FCMP_ONE: return s.mkAnd(s.mkNot(n), s.mkNot(eq));
        case CmpInst::FCMP_OLT: return s.mkFPLt(a, b);
        case CmpInst::FCMP_OLE: return s.mkFPLe(a, b);
        case CmpInst::FCMP_OGT: return s.mkFPGt(a, b);
        case CmpInst::FCMP_OGE: return s.mkFPGe(a, b);
        case CmpInst::FCMP_UNE: return s.mkNot(eq);
        case CmpInst::FCMP_UEQ: return s.mkOr(n, eq);
        case CmpInst::FCMP_ULT: return s.mkNot(s.mkFPGe(a, b));
        case CmpInst::FCMP_ULE: return s.mkNot(s.mkFPGt(a, b));
        case CmpInst::FCMP_UGT: return s.mkNot(s.mkFPLe(a, b));
        case CmpInst::FCMP_UGE: return s.mkNot(s.mkFPLt(a, b));
        case CmpInst::FCMP_UNO: return n;
        case CmpInst::FCMP_ORD: return s.mkNot(n);
        default: llvm_unreachable("predicate");
        }
      };
      // Settling only the x arm must leave the FP choice inside the comparison.
      // This shape matters for piecewise library functions such as expf/sinf.
      if (arbitrary && !bv && width != 80) {
        Term partial = cmp(CmpInst::FCMP_OGT, choice, x);
        assert(*t.solverTerm(partial) == *s.mkFPGt(selected, fx));
      }
      for (unsigned i = CmpInst::FIRST_FCMP_PREDICATE; i <= CmpInst::LAST_FCMP_PREDICATE; ++i) {
        auto p = static_cast<CmpInst::Predicate>(i);
        for (bool swapped : {false, true}) {
          Term result = cmp(p, swapped ? x : choice, swapped ? choice : x);
          assert(s.checkSatAssuming({s.mkNot(s.mkEqual(original(p, swapped), t.solverTerm(result)))}) ==
                 camada::CheckResult::UNSAT);
        }
      }
    }
    // A large unrelated choice retains the exact fallback and its NaN paths.
    Term deep = y;
    for (unsigned i = 0; i < 40; ++i)
      deep = t.ite(t.symbol("guard" + std::to_string(i), s.mkBoolSort()), x, deep);
    assert(!t.constant(cmp(CmpInst::FCMP_OGT, deep, x)));
    assert(!t.constant(cmp(CmpInst::FCMP_OEQ, x, y)));
  }
}
