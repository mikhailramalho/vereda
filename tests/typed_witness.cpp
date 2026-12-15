// Check the imported predicate, including validity, on concrete boundary values.
#undef NDEBUG
#include "encode/encoder.h"
#include "ir/load.h"
#include "solver/solver.h"
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <functional>

int main(int argc, char **argv) {
  assert(argc == 5);
  llvm::LLVMContext ctx;
  auto loaded = vereda::ir::loadMarkers(argv[1], ctx);
  assert(loaded);
  auto &m = **loaded;
  auto *f = m.getFunction("claim");
  assert(f);
  auto created = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(created);
  auto solver = std::move(*created);
  vereda::encode::Terms terms(*solver);
  vereda::memory::Memory mem(terms, m.getDataLayout());
  vereda::encode::Encoder enc(terms, mem);
  unsigned n = 2;
  for (auto &arg : f->args()) {
    llvm::APInt value(arg.getType()->getIntegerBitWidth(), argv[n++], 10);
    enc.bind(&arg, terms.bv(value));
  }
  llvm::SmallPtrSet<llvm::Value *, 16> seen;
  std::function<void(llvm::Value *)> encode = [&](llvm::Value *v) {
    auto *i = llvm::dyn_cast<llvm::Instruction>(v);
    if (!i || !seen.insert(i).second)
      return;
    assert(!llvm::isa<llvm::PHINode>(i));
    for (auto &op : i->operands())
      encode(op);
    if (auto *call = llvm::dyn_cast<llvm::CallBase>(i); call && enc.intrinsic(*call))
      return;
    enc.encode(*i);
  };
  for (auto &i : llvm::instructions(f)) {
    auto *c = llvm::dyn_cast<llvm::CallInst>(&i);
    if (!c || !c->getCalledFunction() || c->getCalledFunction()->getName() != "__vereda_marker")
      continue;
    encode(c->getArgOperand(0));
    auto result = enc.value(c->getArgOperand(0));
    bool expected = argv[4][0] == '1';
    if (!(expected ? terms.isTrue(result) : terms.isFalse(result))) {
      m.print(llvm::errs(), nullptr);
      return 1;
    }
    return 0;
  }
  return 2;
}
