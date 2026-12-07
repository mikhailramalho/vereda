// Retiring a checkpoint preserves recursive prefix and suffix bindings.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/Constants.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <cassert>
using namespace vereda;
int main() {
  auto solver = solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  encode::Terms t(**solver);
  llvm::LLVMContext ctx;
  llvm::Module mod("retirement", ctx);
  mod.setDataLayout("e-p:64:64");
  memory::Memory mem(t, mod.getDataLayout());
  encode::Encoder enc(t, mem);
  auto *v = llvm::ConstantInt::get(llvm::Type::getInt32Ty(ctx), 42);
  auto a = t.bv(1, 32), b = t.bv(2, 32), c = t.bv(3, 32);
  enc.bind(v, a);
  auto outer = enc.markBindings();
  enc.bind(v, b);
  auto checkpoint = enc.markCheckpoint();
  auto inner = enc.markBindings();
  enc.bind(v, c);
  assert(enc.canDiscardCheckpoint());
  enc.discardCheckpoint();
  assert(enc.bound(v) == c);
  enc.restoreBindings(inner);
  assert(enc.bound(v) == b);
  enc.restoreBindings(outer);
  assert(enc.bound(v) == a);

  // A prefix frame can return before retirement, leaving an obsolete tail.
  outer = enc.markBindings();
  enc.bind(v, b);
  inner = enc.markBindings();
  enc.bind(v, c);
  checkpoint = enc.markCheckpoint();
  enc.restoreBindings(inner);
  assert(enc.bound(v) == b);
  auto suffix = enc.markBindings();
  enc.bind(v, c);
  enc.discardCheckpoint();
  enc.restoreBindings(suffix);
  assert(enc.bound(v) == b);
  enc.restoreBindings(outer);
  assert(enc.bound(v) == a);

  // Resumption restores the positions of frames already returned in the suffix.
  outer = enc.markBindings();
  enc.bind(v, b);
  inner = enc.markBindings();
  enc.bind(v, c);
  checkpoint = enc.markCheckpoint();
  enc.restoreBindings(inner);
  enc.restoreBindings(outer);
  assert(enc.bound(v) == a);
  enc.restoreCheckpoint(checkpoint);
  assert(enc.bound(v) == c);
  auto next = enc.markCheckpoint();
  enc.discardCheckpoint();
  enc.restoreBindings(inner);
  assert(enc.bound(v) == b);
  enc.restoreBindings(outer);
  assert(enc.bound(v) == a);
}
