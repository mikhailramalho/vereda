// A fresh trial consumes only its own inputs, in the order dictated by its policy.
#undef NDEBUG
#include "walker/walker.h"
#include "util/unsupported.h"
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>
#include <cassert>

using namespace llvm;
using vereda::walker::InputProbe;

static void rejects(InputProbe &probe, CallInst *call) {
  try {
    probe.next(*call);
  } catch (const vereda::Unsupported &) {
    return;
  }
  assert(false && "divergent input accepted");
}

int main() {
  LLVMContext ctx;
  Module m("replay", ctx);
  IRBuilder<> b(ctx);
  auto *fn = Function::Create(FunctionType::get(b.getVoidTy(), false),
                              Function::ExternalLinkage, "main", m);
  b.SetInsertPoint(BasicBlock::Create(ctx, "entry", fn));
  auto call = [&](StringRef name, Type *ty) {
    return b.CreateCall(m.getOrInsertFunction(name, FunctionType::get(ty, false)));
  };
  auto *x = call("input", b.getInt32Ty());
  auto *y = call("input", b.getInt32Ty());
  auto *flag = call("flag", b.getInt1Ty());
  auto *f = call("float_input", b.getFloatTy());
  auto *g = call("float_input", b.getFloatTy());
  auto *d = call("double_input", b.getDoubleTy());
  b.CreateRetVoid();

  InputProbe::Input values[] = {{x, b.getInt32(1)}, {x, b.getInt32(2)}};
  InputProbe path{InputProbe::Closure{values, {}}};
  InputProbe fresh = path;
  rejects(path, y);
  assert(path.next(*x) == b.getInt32(1));
  assert(path.next(*x) == b.getInt32(2));
  rejects(path, x);
  assert(fresh.next(*x) == b.getInt32(1));

  InputProbe leak{InputProbe::Leak{values[0]}};
  assert(!leak.next(*y));
  assert(leak.next(*x) == b.getInt32(1));
  assert(!leak.next(*x));

  APInt bits[] = {APInt(32, 0x80000000), APInt(32, 0x7fc00002)};
  InputProbe model{InputProbe::Model{bits}};
  rejects(model, d);
  rejects(model, x);
  for (const auto &expected : bits)
    assert(cast<ConstantFP>(model.next(*f))->getValueAPF().bitcastToAPInt() == expected);
  rejects(model, f);

  APFloat zero(0.0);
  DenseMap<const CallBase *, const ConstantFP *> sites;
  sites[f] = ConstantFP::get(ctx, APFloat(-1.0));
  InputProbe proposal{InputProbe::Proposal{zero, &sites}};
  assert(proposal.next(*flag) == b.getFalse());
  assert(!std::get<InputProbe::Proposal>(proposal.policy).used);
  assert(proposal.next(*f) == ConstantFP::get(ctx, APFloat(-1.0f)));
  assert(std::get<InputProbe::Proposal>(proposal.policy).used);
  assert(proposal.next(*g) == ConstantFP::get(ctx, APFloat(0.0f)));
}
