#include "analysis/candidates.h"
#include "analysis/differences.h"
#include "analysis/intervals.h"
#include "analysis/recurrences.h"
#include "util/log.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/ValueSymbolTable.h>
#include <set>

using namespace llvm;

namespace vereda::analysis {

// A header phi that indexes a fixed-size object in its loop, directly or
// through an extension, proposed below that object's element count. The
// exit test of a search such as loop-acceleration/array_4's (for (i = 0;
// A[i] != 0; i++), with A's last element 0) says nothing about i, so
// intervals lose it, yet the bound is inductive while the loop keeps the
// element that stops it.
static std::vector<Candidate> sizeCandidates(Function &f) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  const DataLayout &dl = f.getDataLayout();
  std::vector<Candidate> out;
  for (Instruction &i : instructions(f)) {
    auto *gep = dyn_cast<GetElementPtrInst>(&i);
    if (!gep || gep->getNumIndices() != 1)
      continue;
    Value *index = gep->getOperand(1);
    if (isa<SExtInst, ZExtInst>(index))
      index = cast<CastInst>(index)->getOperand(0);
    auto *phi = dyn_cast<PHINode>(index);
    Loop *loop = phi ? li.getLoopFor(phi->getParent()) : nullptr;
    if (!loop || loop->getHeader() != phi->getParent() || !loop->contains(gep) ||
        !phi->getType()->isIntegerTy())
      continue;
    std::optional<TypeSize> size;
    if (auto *a = dyn_cast<AllocaInst>(gep->getPointerOperand()))
      size = a->getAllocationSize(dl);
    else if (auto *g = dyn_cast<GlobalVariable>(gep->getPointerOperand()))
      size = dl.getTypeAllocSize(g->getValueType());
    uint64_t stride = dl.getTypeAllocSize(gep->getSourceElementType()).getKnownMinValue();
    unsigned width = phi->getType()->getIntegerBitWidth();
    if (!size || size->isScalable() || !stride)
      continue;
    uint64_t n = size->getFixedValue() / stride;
    if (n == 0 || (width < 64 && n >= (uint64_t(1) << width)))
      continue;
    out.push_back({phi->getParent(), {{phi, APInt(width, 1)}},
                   {ConstantRange(APInt(width, 0), APInt(width, n))}});
  }
  return out;
}

std::vector<Candidate> reachableCandidates(Function &entry) {
  std::vector<Candidate> out = intervalCandidates(entry);
  // A counting loop's phi reaches the object's size on its last test, so the
  // size bound would be wrong there and cost a restart; the intervals bound
  // such a phi already. Only a phi they leave unbounded gets a size bound.
  SmallPtrSet<const Value *, 16> bounded;
  for (const Candidate &c : out)
    if (c.terms.size() == 1)
      bounded.insert(c.terms.front().first);
  SmallPtrSet<Function *, 16> seen;
  SmallVector<Function *, 16> work{&entry};
  while (!work.empty()) {
    Function *f = work.pop_back_val();
    if (f->isDeclaration() || !seen.insert(f).second)
      continue;
    for (auto &c : differenceCandidates(*f))
      out.push_back(std::move(c));
    for (auto &c : recurrenceCandidates(*f))
      out.push_back(std::move(c));
    for (auto &c : sizeCandidates(*f))
      if (!bounded.contains(c.terms.front().first))
        out.push_back(std::move(c));
    DominatorTree dt(*f);
    LoopInfo li(dt);
    for (BasicBlock &block : *f) {
      MDNode *claims = block.getTerminator()->getMetadata("vereda.loop.invariants");
      if (!claims)
        continue;
      Loop *loop = li.getLoopFor(&block);
      if (!loop || loop->getHeader() != &block) {
        util::info() << "Skipped witness invariant: marker is not at a loop header\n";
        continue;
      }
      for (const MDOperand &operand : claims->operands()) {
        const Value *value = nullptr;
        if (auto *name = dyn_cast_or_null<MDString>(operand.get()))
          value = f->getValueSymbolTable()->lookup(name->getString());
        else if (auto *constant = dyn_cast_or_null<ConstantAsMetadata>(operand.get()))
          value = constant->getValue();
        if (value && value->getType()->isIntegerTy(1))
          out.push_back({&block, {}, {}, value});
      }
    }
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i))
        if (Function *callee = call->getCalledFunction())
          work.push_back(callee);
  }
  // Producers can propose the same claim; the step would check it twice.
  std::set<std::pair<const BasicBlock *, std::string>> unique;
  erase_if(out, [&](const Candidate &c) { return !unique.emplace(c.header, c.describe()).second; });
  return out;
}

} // namespace vereda::analysis
