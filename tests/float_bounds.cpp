// Floating path bounds preserve IEEE comparisons and remain local to each path.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>
#include <cassert>
#include <cstdio>
#include <limits>

using namespace llvm;
using vereda::encode::Encoder;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  for (bool bv : {false, true}) for (bool wide : {false, true}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Encoder enc(t, mem, bv);
    LLVMContext context;
    Module module("float-bounds", context);
    Type *ty = wide ? Type::getDoubleTy(context) : Type::getFloatTy(context);
    auto *fn = Function::Create(FunctionType::get(Type::getVoidTy(context), {ty}, false),
                                GlobalValue::ExternalLinkage, "test", module);
    auto *block = BasicBlock::Create(context, "entry", fn);
    IRBuilder<> builder(block);
    enc.bind(fn->getArg(0), enc.fresh(ty, "x"));
    auto cmp = [&](CmpInst::Predicate pred, double c, bool swapped = false) {
      Value *a = fn->getArg(0), *b = ConstantFP::get(ty, c);
      if (swapped) std::swap(a, b);
      auto *inst = cast<Instruction>(builder.CreateFCmp(pred, a, b));
      enc.encode(*inst);
      return enc.bound(inst);
    };
    unsigned test = 0;
    auto check = [&](Term condition, Term expression, int expected) {
      ++test;
      enc.facts = {};
      enc.learn(condition, enc.facts);
      Term folded = enc.assuming(expression);
      if ((expected < 0 && folded != expression) ||
          (expected >= 0 && folded != t.boolean(expected))) {
        fprintf(stderr, "float bound test %u, bv=%d wide=%d failed\n", test, bv, wide);
        assert(false);
      }
      assert((*solver)->checkSatAssuming({t.solverTerm(condition),
          t.solverTerm(t.lnot(t.eq(expression, folded)))}) == camada::CheckResult::UNSAT);
      enc.facts = {};
      assert(enc.assuming(expression) == expression);
    };
    Term negative = t.land(cmp(CmpInst::FCMP_OGE, -10), cmp(CmpInst::FCMP_OLE, -1));
    Term positive = t.land(cmp(CmpInst::FCMP_OGE, 1), cmp(CmpInst::FCMP_OLE, 10));
    Term alternatives = t.lor(negative, positive);
    check(alternatives, cmp(CmpInst::FCMP_UNO, 0), 0);
    check(alternatives, cmp(CmpInst::FCMP_OLE, 10), 1);
    check(alternatives, cmp(CmpInst::FCMP_OGE, -10), 1);
    check(t.lnot(alternatives), cmp(CmpInst::FCMP_UNO, 0), -1);
    Term arbitrary = t.symbol("unrelated", (*solver)->mkBoolSort());
    check(t.lor(positive, arbitrary), cmp(CmpInst::FCMP_UNO, 0), -1);
    check(t.ite(arbitrary, positive, negative), cmp(CmpInst::FCMP_UNO, 0), 0);
    check(t.ite(arbitrary, positive, t.boolean(true)), cmp(CmpInst::FCMP_UNO, 0), -1);
    // Every arm keeps its guard, so absorption cannot shorten the chain, and
    // the arms alternate between two intervals, so no conjunct is shared.
    Term deep = t.land(t.symbol("guard", (*solver)->mkBoolSort()), positive);
    for (unsigned i = 0; i < 40; ++i)
      deep = t.lor(t.land(t.symbol("guard" + std::to_string(i), (*solver)->mkBoolSort()),
                          i % 2 ? positive : negative),
                   deep);
    check(deep, cmp(CmpInst::FCMP_UNO, 0), -1); // bounded fallback

    check(t.lor(positive, cmp(CmpInst::FCMP_UEQ, 0)), cmp(CmpInst::FCMP_UNO, 0), -1);
    check(t.lor(positive, t.lnot(cmp(CmpInst::FCMP_OLT, 0))), cmp(CmpInst::FCMP_UNO, 0), -1);
    Term interval = t.land(cmp(CmpInst::FCMP_OGE, 2), cmp(CmpInst::FCMP_OLE, 4));
    check(interval, cmp(CmpInst::FCMP_OLT, 5), 1);
    check(interval, cmp(CmpInst::FCMP_OGT, 1), 1);
    check(interval, cmp(CmpInst::FCMP_OEQ, 1), 0);
    check(interval, cmp(CmpInst::FCMP_OLT, 3), -1);
    check(interval, cmp(CmpInst::FCMP_OLE, 5, true), 0);
    check(cmp(CmpInst::FCMP_OLT, 2), cmp(CmpInst::FCMP_OEQ, 2), 0);
    check(cmp(CmpInst::FCMP_OGT, 2), cmp(CmpInst::FCMP_OEQ, 2), 0);
    check(cmp(CmpInst::FCMP_OEQ, 0), cmp(CmpInst::FCMP_OGE, -0.0), 1);
    check(cmp(CmpInst::FCMP_OEQ, -0.0), cmp(CmpInst::FCMP_OLE, 0), 1);
    // The complement of an ordered comparison still permits NaN.
    check(t.lnot(cmp(CmpInst::FCMP_OLT, 2)), cmp(CmpInst::FCMP_OGE, 2), -1);
    check(t.lnot(cmp(CmpInst::FCMP_OLT, 2)), cmp(CmpInst::FCMP_ULT, 3), -1);
    check(t.land(t.lnot(cmp(CmpInst::FCMP_OLT, 2)), cmp(CmpInst::FCMP_ORD, 0)),
          cmp(CmpInst::FCMP_OGE, 2), 1);
    check(cmp(CmpInst::FCMP_UNO, 0), cmp(CmpInst::FCMP_OGE, 2), 0);
    check(cmp(CmpInst::FCMP_UNO, 0), cmp(CmpInst::FCMP_ULE, 2), 1);
    check(interval, cmp(CmpInst::FCMP_UNO, 0), 0);
    check(cmp(CmpInst::FCMP_OEQ, 2), cmp(CmpInst::FCMP_ONE, 2), 0);
    check(cmp(CmpInst::FCMP_OEQ, 2), cmp(CmpInst::FCMP_UEQ, 2), 1);
    double tiny = std::numeric_limits<float>::denorm_min();
    check(cmp(CmpInst::FCMP_OGT, 0), cmp(CmpInst::FCMP_OEQ, -0.0), 0);
    check(cmp(CmpInst::FCMP_OLT, tiny), cmp(CmpInst::FCMP_OGE, tiny), 0);
    double inf = std::numeric_limits<double>::infinity();
    check(cmp(CmpInst::FCMP_OEQ, inf), cmp(CmpInst::FCMP_OGT, 4), 1);
    check(cmp(CmpInst::FCMP_OGT, -inf), cmp(CmpInst::FCMP_OEQ, -inf), 0);
    check(cmp(CmpInst::FCMP_OLT, inf), cmp(CmpInst::FCMP_OEQ, inf), 0);

    // A join keeps the hull on every path, not either path's narrower interval.
    Term low = t.land(cmp(CmpInst::FCMP_OGE, 1), cmp(CmpInst::FCMP_OLE, 2));
    Term high = t.land(cmp(CmpInst::FCMP_OGE, 4), cmp(CmpInst::FCMP_OLE, 5));
    Term below = cmp(CmpInst::FCMP_OLT, 3), outside = cmp(CmpInst::FCMP_OGT, 5);
    enc.facts = {}; enc.learn(low, enc.facts); auto left = enc.facts;
    enc.facts = {}; enc.learn(high, enc.facts); auto right = enc.facts;
    Encoder::Facts joined;
    left.forEach([&](auto k, const Encoder::Fact &a) {
      if (auto *b = right.find(k)) if (auto f = Encoder::join(a, *b)) joined.set(k, *f);
    });
    enc.facts = joined;
    assert(enc.assuming(below) == below);
    assert(t.isFalse(enc.assuming(outside)));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lor(low, high)),
        t.solverTerm(outside)}) == camada::CheckResult::UNSAT);
    enc.facts = left; assert(t.isTrue(enc.assuming(below)));
    enc.facts = right; assert(t.isFalse(enc.assuming(below)));
    enc.facts = {};
    Term unordered = cmp(CmpInst::FCMP_UNO, 0);
    enc.learn(unordered, enc.facts);
    auto onlyNaN = enc.facts;
    Encoder::Facts mixed;
    left.forEach([&](auto k, const Encoder::Fact &a) {
      if (auto *b = onlyNaN.find(k)) if (auto f = Encoder::join(a, *b)) mixed.set(k, *f);
    });
    enc.facts = mixed;
    assert(enc.assuming(below) == below); // The NaN alternative forbids folding true.
    assert(t.isFalse(enc.assuming(outside)));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lor(low, unordered)),
        t.solverTerm(outside)}) == camada::CheckResult::UNSAT);

  }
}
