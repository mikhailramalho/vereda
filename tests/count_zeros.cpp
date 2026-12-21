// Test the encoder directly: LLVM may legally refine frozen poison before
// a whole-program IR test reaches encoding.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/Module.h>
#include <cassert>
#include <vector>

using namespace llvm;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  LLVMContext context;
  Module module("count_zeros", context);
  std::vector<Value *> made;
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    auto &s = **solver;
    Terms t(s);
    DataLayout layout("e-p:64:64");
    vereda::memory::Memory mem(t, layout);
    vereda::encode::Encoder enc(t, mem);
    for (unsigned w : {8u, 16u, 32u, 64u}) {
      auto *ty = IntegerType::get(context, w);
      auto *x = new Argument(ty, "x");
      made.push_back(x);
      Term raw = t.symbol("x" + std::to_string(w), s.mkBVSort(w));
      enc.bind(x, raw);
      for (bool leading : {false, true})
        for (bool poison : {false, true}) {
          auto *f = Intrinsic::getOrInsertDeclaration(
              &module, leading ? Intrinsic::ctlz : Intrinsic::cttz, {ty});
          auto *call = CallInst::Create(f, {x, ConstantInt::getBool(context, poison)});
          made.push_back(call);
          assert(enc.intrinsic(*call));
          Term result = enc.value(call);
          assert(result.width() == w);
          auto query = [&](APInt input, APInt output, bool equal) {
            Term match = t.eq(result, t.bv(output));
            return s.checkSatAssuming({t.solverTerm(t.eq(raw, t.bv(input))),
                                      t.solverTerm(equal ? match : t.lnot(match))});
          };
          for (unsigned bit = 0; bit < w; ++bit)
            assert(query(APInt::getOneBitSet(w, bit),
                         APInt(w, leading ? w - 1 - bit : bit), false) ==
                   camada::CheckResult::UNSAT);
          for (APInt input : {APInt::getAllOnes(w),
                              APInt::getOneBitSet(w, w - 1) | APInt(w, 1)})
            assert(query(input, APInt(w, 0), false) == camada::CheckResult::UNSAT);
          if (poison) {
            // A zero-poison result must keep its full width, including values
            // outside the range of any defined count.
            for (APInt value : {APInt(w, 0), APInt(w, w), APInt::getAllOnes(w)})
              assert(query(APInt(w, 0), value, true) == camada::CheckResult::SAT);
          } else {
            assert(query(APInt(w, 0), APInt(w, w), false) == camada::CheckResult::UNSAT);
          }
        }
    }
  }
  for (auto it = made.rbegin(); it != made.rend(); ++it)
    (*it)->deleteValue();
}
