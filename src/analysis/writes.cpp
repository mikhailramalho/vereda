#include "analysis/writes.h"
#include "util/assert.h"
#include "util/unsupported.h"

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Analysis/CaptureTracking.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>

using namespace llvm;

namespace vereda::analysis {

namespace {

// The bodyless functions the walker models as writing no memory the loop
// had before: checks, assumptions, nondet values, allocation, and the
// intrinsics it ignores.
bool writesNothing(StringRef name, unsigned args) {
  return (name.starts_with("__VERIFIER_nondet_") && name != "__VERIFIER_nondet_memory") ||
         name == "__VERIFIER_assume" || name == "__VERIFIER_assert" ||
         (name == "assert" && args == 1) || name == "reach_error" ||
         name == "__VERIFIER_error" || name == "__vereda_error_label" || isAssertFail(name, args) ||
         name == "abort" || name == "exit" || name == "_Exit" || name == "malloc" ||
         name == "calloc" ||
         name == "free" || name.starts_with("__vereda_check_") ||
         name == "__vereda_uninitialised" || name == "__vereda_object_size" ||
         name == "__vereda_library_held" ||
         name == "__ubsan_handle_divrem_overflow_abort" ||
         name == "__ubsan_handle_invalid_builtin_abort" ||
         name == "__ubsan_handle_float_cast_overflow_abort" || name.starts_with("llvm.lifetime") ||
         name.starts_with("llvm.stacksave") || name.starts_with("llvm.stackrestore");
}

bool copiedInitialisation(const Value *root) {
  SmallVector<const Value *, 8> work{root};
  SmallPtrSet<const Value *, 16> seen;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    if (isa<LoadInst, Argument, CallBase>(v))
      return true;
    if (isa<PHINode, SelectInst, CastInst, FreezeInst>(v))
      for (const Value *op : cast<Instruction>(v)->operands())
        if (!isa<BasicBlock>(op))
          work.push_back(op);
  }
  return false;
}

struct Writes {
  const Loop &l;
  LoopWrites result;
  std::string extendedError;
  SmallVector<const AllocaInst *, 4> calleeLocals;
  DenseMap<const Function *, SmallVector<const Function *, 4>> calls;
  SmallPtrSet<const Function *, 8> walked;
  SmallVector<const Function *, 8> pending;

  explicit Writes(const Loop &loop) : l(loop) {}

  void rejectExtended(std::string error) {
    if (extendedError.empty())
      extendedError = std::move(error);
  }

  void instruction(const Instruction &inst, bool inCallee = false) {
    if (auto *a = dyn_cast<AllocaInst>(&inst)) {
      if (!inCallee || !a->isStaticAlloca())
        rejectExtended("a loop transition with an allocation in its body");
      else
        calleeLocals.push_back(a);
    }
    SmallVector<const Value *, 2> targets;
    if (auto *s = dyn_cast<StoreInst>(&inst)) {
      result.scalarOnly &= s->getValueOperand()->getType()->isIntegerTy() ||
                           s->getValueOperand()->getType()->isFloatingPointTy();
      result.mayCopyInitialisation |= copiedInitialisation(s->getValueOperand());
      targets.push_back(s->getPointerOperand());
    }
    else if (auto *a = dyn_cast<AtomicRMWInst>(&inst)) {
      result.scalarOnly &= a->getValOperand()->getType()->isIntegerTy() ||
                           a->getValOperand()->getType()->isFloatingPointTy();
      targets.push_back(a->getPointerOperand());
    }
    else if (auto *x = dyn_cast<AtomicCmpXchgInst>(&inst)) {
      result.scalarOnly &= x->getNewValOperand()->getType()->isIntegerTy();
      targets.push_back(x->getPointerOperand());
    }
    else if (auto *c = dyn_cast<CallBase>(&inst))
      call(*c, targets);
    else if (inst.mayWriteToMemory())
      throw Unsupported("a loop transition over " + std::string(inst.getOpcodeName()));
    for (const Value *p : targets) {
      SmallVector<const Value *, 4> under;
      getUnderlyingObjects(p, under);
      for (const Value *o : under) {
        auto *a = dyn_cast<AllocaInst>(o);
        if (isa<GlobalVariable>(o) || (a && a->getFunction() == l.getHeader()->getParent() &&
                                     !l.contains(a)))
          result.objects.insert(o);
        else if (!a) {
          if (inCallee)
            rejectExtended("a loop transition writing through an unmapped callee pointer");
          result.pointerRoots.insert(o);
        }
      }
    }
  }

  void call(const CallBase &c, SmallVectorImpl<const Value *> &targets) {
    auto *f = dyn_cast<Function>(c.getCalledOperand()->stripPointerCasts());
    if (!f)
      throw Unsupported("a loop transition over an indirect call");
    if (!isa<CallInst>(c) || c.hasOperandBundles() ||
        (c.getCalledFunction() != f && !f->isDeclaration()))
      rejectExtended("a loop transition over an indirect or exceptional call");
    StringRef name = f->getName();
    if (name == "malloc" || name == "calloc" || name == "realloc" || name == "free" ||
        name == "__vereda_library_held" || name.starts_with("llvm.lifetime") ||
        name.starts_with("llvm.stacksave") || name.starts_with("llvm.stackrestore"))
      rejectExtended("a loop transition with allocation or lifetime effects");
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.paramHasAttr(i, Attribute::ByVal) || c.paramHasAttr(i, Attribute::InAlloca) ||
          c.paramHasAttr(i, Attribute::Preallocated))
        rejectExtended("a loop transition with an implicit argument allocation");
    if (!f->isDeclaration()) {
      calls[c.getFunction()].push_back(f);
      if (walked.insert(f).second)
        pending.push_back(f);
      return;
    }
    if (writesNothing(name, c.arg_size()))
      return;
    if (c.onlyReadsMemory()) {
      if (!f->isIntrinsic() || c.mayHaveSideEffects())
        rejectExtended("a loop transition over a call to " + name.str());
      return;
    }
    if (isa<AnyMemIntrinsic>(c) || name == "memset" || name == "memcpy" || name == "memmove" ||
        name == "__VERIFIER_nondet_memory") {
      bool copy = isa<AnyMemTransferInst>(c) || name == "memcpy" || name == "memmove";
      result.scalarOnly &= !copy;
      result.mayCopyInitialisation |= copy;
      targets.push_back(c.getArgOperand(0));
      return;
    }
    if (!f->isIntrinsic())
      throw Unsupported("a loop transition over a call to " + name.str());
    rejectExtended("a loop transition over a call to " + name.str());
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.getArgOperand(i)->getType()->isPointerTy() && !c.onlyReadsMemory(i))
        targets.push_back(c.getArgOperand(i));
  }

  void rejectRecursion() {
    DenseMap<const Function *, unsigned> colour;
    for (const auto &entry : calls) {
      if (colour.lookup(entry.first))
        continue;
      SmallVector<std::pair<const Function *, size_t>, 8> work{{entry.first, 0}};
      colour[entry.first] = 1;
      while (!work.empty()) {
        auto &[f, next] = work.back();
        auto found = calls.find(f);
        if (found == calls.end() || next == found->second.size()) {
          colour[f] = 2;
          work.pop_back();
          continue;
        }
        const Function *callee = found->second[next++];
        if (colour.lookup(callee) == 1)
          throw Unsupported("a loop transition through recursive calls");
        if (!colour.lookup(callee)) {
          colour[callee] = 1;
          work.push_back({callee, 0});
        }
      }
    }
  }
};

LoopWrites scan(const Loop &l) {
  Writes w(l);
  for (const BasicBlock *bb : l.blocks())
    for (const Instruction &inst : *bb)
      w.instruction(inst);
  while (!w.pending.empty()) {
    const Function *f = w.pending.pop_back_val();
    for (const Instruction &inst : instructions(*f))
      w.instruction(inst, true);
  }
  if (!w.result.pointerRoots.empty()) {
    if (!w.extendedError.empty())
      throw Unsupported(w.extendedError);
    // A private callee local is born after the pre-state and expires on
    // return. Only extended loops need this capture proof; known-only loops
    // keep their existing local handling without extra capture queries.
    for (const AllocaInst *a : w.calleeLocals)
      if (capturesAnything(PointerMayBeCaptured(a, CaptureComponents::All,
                                                capturesAnything).WithRet))
        throw Unsupported("a loop transition with an allocation in its body");
    w.rejectRecursion();
  }
  return std::move(w.result);
}

} // namespace

LoopWrites loopWrites(const Loop &l) {
  return scan(l);
}

} // namespace vereda::analysis
