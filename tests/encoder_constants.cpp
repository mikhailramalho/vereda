// Encoder::value handles undef-bearing aggregates without sharing undef
// symbols across occurrences, rejects unsupported float constants cleanly,
// and encodes deep constant-expression chains without stack overflow.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include "util/unsupported.h"
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <cassert>
#include <cstdio>

using vereda::encode::Encoder;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::LLVMContext ctx;
  llvm::Module mod("encoder_constants", ctx);
  mod.setDataLayout("e-p:64:64");
  const llvm::DataLayout &dl = mod.getDataLayout();
  vereda::memory::Memory mem(t, dl);
  Encoder enc(t, mem);

  // 1. An aggregate constant containing undef appearing twice must produce
  //    distinct undef symbols for each occurrence.
  auto *i32 = llvm::Type::getInt32Ty(ctx);
  auto *innerTy = llvm::StructType::get(ctx, {i32, i32}, /*isPacked=*/true);
  auto *outerTy = llvm::StructType::get(ctx, {innerTy, innerTy}, /*isPacked=*/true);
  auto *inner = llvm::ConstantStruct::get(
      innerTy, {llvm::UndefValue::get(i32), llvm::ConstantInt::get(i32, 1)});
  auto *outer = llvm::ConstantStruct::get(outerTy, {inner, inner});

  Term encoded = enc.value(outer);
  assert(encoded.width() == 128);
  Term firstUndef = t.extract(encoded, 31, 0);
  Term secondUndef = t.extract(encoded, 95, 64);
  assert(!t.isTrue(t.eq(firstUndef, secondUndef)));
  assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(firstUndef, secondUndef)))}) ==
         camada::CheckResult::SAT);

  // 2. Unsupported floating-point constants (ppc_fp128) must throw Unsupported,
  //    both directly and nested inside a ConstantExpr.
  auto *ppcTy = llvm::Type::getPPC_FP128Ty(ctx);
  auto *ppcConst = llvm::ConstantFP::get(ppcTy, 1.0);
  bool caughtDirect = false;
  try {
    (void)enc.value(ppcConst);
  } catch (const vereda::Unsupported &) {
    caughtDirect = true;
  }
  assert(caughtDirect);

  auto *i128 = llvm::Type::getInt128Ty(ctx);
  auto *ppcStructTy = llvm::StructType::get(ctx, {ppcTy, i128}, /*isPacked=*/true);
  auto *ppcStruct = llvm::ConstantStruct::get(
      ppcStructTy, {ppcConst, llvm::ConstantInt::get(i128, 0)});
  bool caughtNested = false;
  try {
    (void)enc.value(ppcStruct);
  } catch (const vereda::Unsupported &) {
    caughtNested = true;
  }
  assert(caughtNested);

  // 3. A deep constant-expression chain must encode without overflowing the stack.
  auto *i64 = llvm::Type::getInt64Ty(ctx);
  auto *g = new llvm::GlobalVariable(
      mod, i64, /*isConstant=*/true, llvm::GlobalValue::ExternalLinkage,
      llvm::ConstantInt::get(i64, 0), "g");
  mem.allocateGlobals(mod, [](const llvm::GlobalValue *) { return true; });
  llvm::Constant *base = llvm::ConstantExpr::getPtrToInt(g, i64);
  llvm::Constant *chain = base;
  constexpr unsigned Depth = 100000;
  for (unsigned i = 0; i < Depth; ++i)
    chain = llvm::ConstantExpr::getAdd(chain, base);

  unsigned actualDepth = 0;
  for (llvm::Constant *cur = chain; auto *ce = llvm::dyn_cast<llvm::ConstantExpr>(cur);) {
    ++actualDepth;
    cur = ce->getOperand(0);
  }
  assert(actualDepth >= Depth);

  Term deep = enc.value(chain);
  assert(deep.width() == 64);
  return 0;
}
