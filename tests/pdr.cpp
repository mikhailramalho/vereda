// Check every state of the proposed invariant on a two-register machine.
#undef NDEBUG
#include "encode/pdr.h"
#include "solver/solver.h"
#include <cassert>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Module.h>
#include <thread>

using namespace llvm;
using namespace vereda;

int main() {
  LLVMContext ctx;
  Module m("toggle", ctx);
  auto *fn = Function::Create(FunctionType::get(Type::getVoidTy(ctx), false),
                              Function::ExternalLinkage, "toggle", m);
  auto *bb = BasicBlock::Create(ctx, "head", fn);
  auto *type = Type::getIntNTy(ctx, 3);
  auto *a = PHINode::Create(type, 0, "a", bb);
  auto *b = PHINode::Create(type, 0, "b", bb);
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  encode::Terms t(s);
  auto x = t.symbol("a", s.mkBVSort(3)), y = t.symbol("b", s.mkBVSort(3));
  auto mask = t.bv(1, 3);
  encode::PDR::Register regs[]{{a, APInt(3, 0), x, t.bvxor(x, mask)},
                               {b, APInt(3, 0), y, t.bvxor(y, mask)}};
  auto bad = t.land(t.eq(x, mask), t.eq(y, t.bv(0, 3)));
  encode::PDR pdr;
  pdr.start(t, bb, regs, t.boolean(true), bad);
  std::optional<analysis::Candidate> c;
  while (!(c = pdr.take()))
    std::this_thread::yield();
  assert(!pdr.take());
  const auto &expr = *c->witness;
  auto holds = [&](unsigned i, unsigned j) {
    DenseMap<Value *, Constant *> values;
    for (auto [arg, phi] : expr.inputs)
      values[arg] = ConstantInt::get(type, phi == a ? i : j);
    for (auto *inst : expr.instructions) {
      SmallVector<Constant *> args;
      for (Value *v : inst->operands())
        args.push_back(isa<Constant>(v) ? cast<Constant>(v) : values.lookup(v));
      values[inst] = ConstantFoldInstOperands(inst, args, m.getDataLayout());
      assert(values[inst]);
    }
    return cast<ConstantInt>(values.lookup(expr.result))->isOne();
  };
  assert(holds(0, 0));
  assert(!holds(1, 0));
  for (unsigned i = 0; i < 8; ++i)
    for (unsigned j = 0; j < 8; ++j)
      if (holds(i, j))
        assert(holds(i ^ 1, j ^ 1));

  // Abandoning an unsafe machine must also stop and join its worker.
  encode::PDR cancelled;
  cancelled.start(t, bb, regs, t.boolean(true), t.eq(x, mask));
}
