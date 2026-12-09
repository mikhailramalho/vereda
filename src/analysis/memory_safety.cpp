// Stage analysis: a sufficient, deliberately narrow memory-property proof.
#include "analysis/memory_safety.h"
#include "ir/callee.h"

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/Support/Alignment.h>
#include <optional>

using namespace llvm;

namespace vereda::analysis {
namespace {
bool scalar(Type *t) {
  return (t->isIntegerTy() || t->isFloatingPointTy()) &&
         t->getPrimitiveSizeInBits().getFixedValue() <= 128;
}

bool signature(FunctionType *t) {
  if (t->isVarArg() || (!t->getReturnType()->isVoidTy() && !scalar(t->getReturnType())))
    return false;
  for (Type *p : t->params())
    if (!scalar(p))
      return false;
  return true;
}

// No type-size multiplication: arrays have byte stride one, and primitive
// scalars are bounded before asking DataLayout for their size. In particular,
// a huge array cannot wrap a uint64_t size calculation into a small object.
uint64_t extent(Type *t, const DataLayout &dl) {
  unsigned bits = dl.getPointerSizeInBits();
  if (bits != 32 && bits != 64)
    return 0;
  uint64_t bytes = 0;
  if (auto *array = dyn_cast<ArrayType>(t)) {
    if (!array->getElementType()->isIntegerTy(8) ||
        dl.getTypeAllocSize(array->getElementType()).getFixedValue() != 1)
      return 0;
    bytes = array->getNumElements();
  } else if (scalar(t)) {
    bytes = dl.getTypeAllocSize(t).getFixedValue();
  }
  return bytes && bytes <= ((uint64_t(1) << (bits - 1)) - 1) ? bytes : 0;
}

uint64_t extent(const AllocaInst &a, const DataLayout &dl) {
  auto *n = dyn_cast<ConstantInt>(a.getArraySize());
  if (!n || !n->isOne() || a.isUsedWithInAlloca() || a.getAddressSpace() ||
      a.getParent() != &a.getFunction()->getEntryBlock())
    return 0;
  return extent(a.getAllocatedType(), dl);
}

uint64_t extent(const GlobalVariable &g, const DataLayout &dl) {
  // Local definitions cannot be interposed or supplied by another module.
  // Mutable scalar/byte storage has static lifetime and no pointer initializer.
  // TLS, special sections and externally initialized storage need other models.
  if (!g.hasLocalLinkage() || !g.hasInitializer() || g.isConstant() ||
      g.isThreadLocal() || g.isExternallyInitialized() || g.getAddressSpace() ||
      g.hasSection() || g.hasComdat())
    return 0;
  const Constant *init = g.getInitializer();
  if (!isa<ConstantInt, ConstantFP, ConstantAggregateZero, ConstantDataArray>(init))
    return 0;
  return extent(g.getValueType(), dl);
}

struct Location {
  uint64_t bytes, offset;
  Align alignment;
};
using Locations = DenseMap<Value *, Location>;

// Only fixed byte steps within one fixed stack or local global object. Check
// each prefix independently of LLVM's inbounds flags before caching its location.
std::optional<Location> location(Value *pointer, Function &fn,
                                 const DataLayout &dl, Locations &known) {
  SmallVector<GEPOperator *, 8> path;
  Value *base = pointer;
  while (!known.count(base)) {
    if (auto *a = dyn_cast<AllocaInst>(base)) {
      uint64_t bytes = extent(*a, dl);
      if (a->getFunction() != &fn || !bytes)
        return std::nullopt;
      known.try_emplace(a, Location{bytes, 0, a->getAlign()});
      break;
    }
    if (auto *g = dyn_cast<GlobalVariable>(base)) {
      uint64_t bytes = extent(*g, dl);
      if (!bytes)
        return std::nullopt;
      Align alignment = g->getAlign().value_or(dl.getABITypeAlign(g->getValueType()));
      known.try_emplace(g, Location{bytes, 0, alignment});
      break;
    }
    auto *g = dyn_cast<GEPOperator>(base);
    auto *instruction = dyn_cast<Instruction>(base);
    unsigned bits = dl.getPointerSizeInBits();
    if (!g || (instruction && instruction->getFunction() != &fn) ||
        g->getPointerAddressSpace() ||
        dl.isNonIntegralPointerType(g->getType()) ||
        (bits != 32 && bits != 64) || dl.getIndexSizeInBits(0) != bits ||
        !g->getSourceElementType()->isIntegerTy(8) || g->getNumIndices() != 1 ||
        dl.getTypeAllocSize(g->getSourceElementType()).getFixedValue() != 1)
      return std::nullopt;
    auto *index = dyn_cast<ConstantInt>(g->idx_begin()->get());
    if (!index || !index->getValue().isSignedIntN(bits))
      return std::nullopt;
    path.push_back(g);
    base = g->getPointerOperand();
  }
  Location at = known.find(base)->second;
  unsigned width = dl.getPointerSizeInBits() + 1;
  for (GEPOperator *g : reverse(path)) {
    const APInt &index = cast<ConstantInt>(g->idx_begin()->get())->getValue();
    bool overflow;
    APInt offset = APInt(width, at.offset).sadd_ov(index.sextOrTrunc(width), overflow);
    if (overflow || offset.isNegative() || offset.ugt(APInt(width, at.bytes)))
      return std::nullopt;
    at.offset = offset.getZExtValue();
    known.try_emplace(g, at);
  }
  return at;
}

bool access(Value *pointer, Type *value, Align alignment, Function &fn,
            const DataLayout &dl, Locations &known) {
  if (!scalar(value))
    return false;
  auto at = location(pointer, fn, dl, known);
  return at && dl.getTypeStoreSize(value).getFixedValue() <= at->bytes - at->offset &&
         alignment <= commonAlignment(at->alignment, at->offset);
}

bool call(CallBase &c, const DataLayout &dl, const TargetLibraryInfoImpl &tli,
          SmallVectorImpl<Function *> &todo) {
  auto *f = ir::calledFunction(c);
  if (!isa<CallInst>(c) || !f || c.hasOperandBundles() ||
      c.getFunctionType() != f->getFunctionType() ||
      c.getCallingConv() != f->getCallingConv())
    return false;
  StringRef name = f->getName();
  // The walker treats this exact marker as a no-op: it keeps an alloca alive
  // through IR preparation, but neither reads nor writes it. No other helper
  // is inferred safe from its declaration, attributes, or an empty body.
  if (name == "__vereda_uninitialised") {
    if (!f->isDeclaration() || !c.getType()->isVoidTy() || c.arg_size() != 1 ||
        c.hasByValArgument() || f->isVarArg())
      return false;
    auto *a = dyn_cast<AllocaInst>(c.getArgOperand(0));
    // IR preparation attaches memory(argmem: write), nounwind and captures
    // annotations to this marker. Only captures is allowed on its operand:
    // byval and other ABI attributes could imply an access before the call.
    for (AttributeSet attrs : {c.getAttributes().getParamAttrs(0),
                               f->getAttributes().getParamAttrs(0)})
      for (Attribute attr : attrs)
        if (!attr.hasAttribute(Attribute::Captures))
          return false;
    return a && a->getFunction() == c.getFunction() && extent(*a, dl);
  }
  if (!signature(f->getFunctionType()))
    return false;
  if (name.starts_with("__VERIFIER_nondet_") && name != "__VERIFIER_nondet_memory")
    return f->isDeclaration() && c.arg_empty() && scalar(c.getType());
  if (name.starts_with("__VERIFIER_") || name.starts_with("__vereda_") ||
      name.starts_with("__ubsan_") || name.starts_with("__sanitizer_"))
    return false;
  if (f->isIntrinsic())
    return !c.mayReadOrWriteMemory() && !c.mayHaveSideEffects();
  // Some library names have walker semantics even when given a body. Do not
  // turn a redefinition of free, for example, into an ordinary scalar call.
  LibFunc lib;
  if (tli.getLibFunc(name, lib) || f->isDeclaration())
    return false;
  todo.push_back(f);
  return true;
}
} // namespace

bool provesMemorySafety(Function &entry) {
  Module &m = *entry.getParent();
  if (!m.getModuleInlineAsm().empty() || !m.ifunc_empty() ||
      m.getNamedGlobal("llvm.global_ctors") || m.getNamedGlobal("llvm.global_dtors"))
    return false;
  const DataLayout &dl = m.getDataLayout();
  const TargetLibraryInfoImpl tli(m.getTargetTriple());
  SmallVector<Function *> todo{&entry};
  SmallPtrSet<Function *, 16> seen;
  while (!todo.empty()) {
    Function &f = *todo.pop_back_val();
    if (!seen.insert(&f).second)
      continue;
    if (f.isDeclaration() || !signature(f.getFunctionType()) || f.hasPersonalityFn() ||
        f.hasPrefixData() || f.hasPrologueData())
      return false;
    Locations known;
    for (Instruction &i : instructions(f)) {
      if (auto *a = dyn_cast<AllocaInst>(&i)) {
        if (!extent(*a, dl))
          return false;
      } else if (auto *g = dyn_cast<GetElementPtrInst>(&i)) {
        if (!location(g, f, dl, known))
          return false;
      } else if (auto *l = dyn_cast<LoadInst>(&i)) {
        if (l->isAtomic() || !access(l->getPointerOperand(), l->getType(), l->getAlign(), f, dl,
                                    known))
          return false;
      } else if (auto *s = dyn_cast<StoreInst>(&i)) {
        if (s->isAtomic() || !access(s->getPointerOperand(), s->getValueOperand()->getType(),
                                   s->getAlign(), f, dl, known))
          return false;
      } else if (auto *c = dyn_cast<CallBase>(&i)) {
        if (!call(*c, dl, tli, todo))
          return false;
      } else {
        // Only ordinary scalar computation and explicit CFG edges. This also
        // rejects pointer escapes, reinterpretations, lifetime and memory
        // intrinsics, hidden accesses, exceptions, and unsupported terminators.
        if ((!i.getType()->isVoidTy() && !scalar(i.getType())) ||
            i.mayReadOrWriteMemory() || (i.mayHaveSideEffects() && !isa<ReturnInst>(i)) ||
            (i.isTerminator() && !isa<UncondBrInst, CondBrInst, SwitchInst, ReturnInst, UnreachableInst>(i)))
          return false;
        for (Value *v : i.operands())
          if (!scalar(v->getType()) && !isa<BasicBlock>(v))
            return false;
      }
    }
  }
  return true;
}
} // namespace vereda::analysis
