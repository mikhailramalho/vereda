// Fixed-cell proposals keep memory snapshots distinct from dominating SSA loads.
#undef NDEBUG
#include "analysis/candidates.h"
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <cassert>

using namespace llvm;
using namespace vereda::analysis;

int main() {
  for (unsigned bits : {32u, 64u}) {
    LLVMContext ctx;
    Module mod("cells", ctx);
    mod.setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    IRBuilder<> b(ctx);
    auto *i32 = b.getInt32Ty();
    auto *pair = StructType::get(ctx, {i32, i32});
    auto *g = new GlobalVariable(mod, pair, false, GlobalValue::ExternalLinkage,
                                Constant::getNullValue(pair), "pair");
    auto *f = Function::Create(FunctionType::get(i32, false),
                               GlobalValue::ExternalLinkage, "main", mod);
    auto *entry = BasicBlock::Create(ctx, "entry", f);
    auto *header = BasicBlock::Create(ctx, "header", f);
    auto *exit = BasicBlock::Create(ctx, "exit", f);
    auto nondet = mod.getOrInsertFunction("__VERIFIER_nondet_int", i32);
    auto assertion = mod.getOrInsertFunction("__VERIFIER_assert", b.getVoidTy(), b.getInt1Ty());
    Constant *x = ConstantExpr::getInBoundsGetElementPtr(pair, g,
        ArrayRef<Constant *>{b.getInt32(0), b.getInt32(0)});
    Constant *y = ConstantExpr::getInBoundsGetElementPtr(pair, g,
        ArrayRef<Constant *>{b.getInt32(0), b.getInt32(1)});
    b.SetInsertPoint(entry);
    auto *before = b.CreateLoad(i32, x, "before");
    b.CreateBr(header);
    b.SetInsertPoint(header);
    auto *left = b.CreateLoad(i32, x, "left");
    auto *again = b.CreateLoad(i32, x, "again");
    auto *right = b.CreateLoad(i32, y, "right");
    b.CreateCall(assertion, b.CreateICmpEQ(b.CreateAdd(left, b.getInt32(7)), right));
    b.CreateCall(assertion, b.CreateICmpEQ(again, right));
    // The same address at a different integer width is a different claim.
    auto *narrowLeft = b.CreateLoad(b.getInt16Ty(), x, "narrow_left");
    auto *narrowRight = b.CreateLoad(b.getInt16Ty(), y, "narrow_right");
    b.CreateCall(assertion, b.CreateICmpEQ(narrowLeft, narrowRight));
    b.CreateCall(assertion, b.CreateICmpEQ(left, before));
    // Pointer equality is outside the integer template domain. Keep it
    // nonconstant so the integer template scanner must explicitly reject it.
    auto *selected = b.CreateSelect(
        b.CreateICmpNE(b.CreateCall(nondet), b.getInt32(0)), x, y);
    b.CreateCall(assertion, b.CreateICmpEQ(selected, x));
    auto *dynamic = b.CreateLoad(i32, selected, "dynamic");
    assert(!candidateCell(dynamic));
    auto *outside = ConstantExpr::getGetElementPtr(b.getInt8Ty(), g, b.getInt32(8));
    auto *bad = b.CreateLoad(i32, outside, "outside");
    auto *wide = b.CreateLoad(b.getInt64Ty(), y, "wide");
    auto *vol = b.CreateLoad(i32, x, "volatile");
    vol->setVolatile(true);
    assert(candidateCell(left) && candidateCell(right));
    assert(!candidateCell(bad) && !candidateCell(wide) && !candidateCell(vol));
    b.CreateStore(b.CreateAdd(left, b.getInt32(1)), x);
    b.CreateStore(b.CreateAdd(right, b.getInt32(1)), y);
    b.CreateCondBr(b.CreateICmpNE(b.CreateCall(nondet), b.getInt32(0)), header, exit);
    b.SetInsertPoint(exit);
    b.CreateRet(b.getInt32(0));
    auto candidates = reachableCandidates(*f, true);
    bool offsetEquality = false, narrowEquality = false, snapshotVsSSA = false;
    std::optional<Candidate> retained;
    for (const auto &c : candidates) {
      assert(!c.cell(before));
      for (const auto &[v, scale] : c.terms) {
        assert(v != bad && v != wide && v != vol);
        // Repeated loads of the same field share a descriptor.
        assert(v != again);
      }
      if (c.memoryTerms.size() == 2 && c.allowed.size() == 1 &&
          c.allowed[0].isSingleElement() && c.allowed[0].getBitWidth() == 32 &&
          c.allowed[0].contains(APInt(32, -7, true))) {
        offsetEquality = true;
        retained = c;
      }
      if (c.memoryTerms.size() == 2 && c.allowed.size() == 1 &&
          c.allowed[0].isSingleElement() && c.allowed[0].getBitWidth() == 16 &&
          c.allowed[0].contains(APInt(16, 0)))
        narrowEquality = true;
      if (c.memoryTerms.size() == 1)
        for (const auto &[v, scale] : c.terms)
          snapshotVsSSA |= v == before;
    }
    assert(offsetEquality && narrowEquality && snapshotVsSSA);
    // Constant-zero starts are another spelling of the same retained claim.
    retained->terms.push_back({b.getInt32(0), APInt(32, 1)});
    std::vector<Candidate> existing{*retained};
    auto filtered = reachableCandidates(*f, true, false, {}, existing);
    for (const auto &c : filtered)
      assert(!(c.memoryTerms.size() == 2 && c.allowed.size() == 1 &&
               c.allowed[0].isSingleElement() && c.allowed[0].getBitWidth() == 32 &&
               c.allowed[0].contains(APInt(32, -7, true))));
  }
}
