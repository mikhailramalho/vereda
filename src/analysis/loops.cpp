#include "analysis/loops.h"
#include "ir/callee.h"
#include "ir/guarded_range.h"
#include "ir/recurrent.h"
#include "ir/sanitizer.h"

#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::analysis {

Loops::Loops(Function &f, DominatorTree &dt, LoopInfo &li, const TargetLibraryInfoImpl &tlii,
             Counted counted, bool threads)
    : dt(dt), tli(tlii, &f), ac(f), se(f, tli, ac, dt, li), counted(counted), threads(threads) {}

const Summary *Loops::summary(const Loop *l) {
  if (auto it = cache.find(l); it != cache.end())
    return it->second ? &*it->second : nullptr;
  auto it = cache.try_emplace(l, match(l)).first;
  return it->second ? &*it->second : nullptr;
}

// The walker encodes floats with the solver's own terms, which a summary
// cannot rewrite for another index.
static bool floating(const Instruction &inst) {
  auto fp = [](Type *ty) { return ty->getScalarType()->isFloatingPointTy(); };
  return fp(inst.getType()) || any_of(inst.operands(), [&](const Use &u) { return fp(u->getType()); });
}

// Inspect each callee once for effects that cannot be replayed by the
// lambda. The frame proof itself observes every dynamic invocation.
struct Loops::Body {
  SmallVector<LoadInst *, 4> reads;
  SmallVector<StoreInst *, 4> writes;
  DenseMap<const Function *, bool> callees;
  SmallVector<Function *, 2> nested;
  bool nondet = false, filtered = false;
  bool cyclic = false;
  Summary *domain = nullptr;
  SmallVector<const CallBase *, 4> calls;
};

bool Loops::callOk(const CallBase &c, unsigned depth, Body &body) {
  Function *f = ir::calledFunction(c);
  if (!f || !isa<CallInst>(c) || c.hasOperandBundles())
    return false;
  if (counted.call && counted.call(*f, c.arg_size()) != Counted::Call::Ordinary)
    return true;
  StringRef name = f->getName();
  if (!f->isDeclaration() && (name.starts_with("__vereda_") || name.starts_with("__ubsan_")))
    return false;
  if (name == "__vereda_check_divisor" || name == "__vereda_check_count_zero" ||
      name == "__vereda_check_float_cast_overflow" || name == "__vereda_check_memory_extent") {
    auto *ok = dyn_cast<ConstantInt>(c.getArgOperand(0));
    return (ok && ok->isOne()) || counted.preconditions;
  }
  if (name == "__vereda_check_deref" || name == "__vereda_check_access")
    return counted.preconditions || counted.dereferences;
  if (name == "__ubsan_handle_nonnull_arg" || name == "__vereda_check_nonnull" ||
      name == "__vereda_check_call" || name == "__vereda_check_alignment" ||
      name == "__vereda_check_same_object" || name == "__vereda_check_offset")
    return counted.preconditions;
  if (name == "__ubsan_handle_divrem_overflow_abort")
    return counted.preconditions && counted.traps &&
           ir::divremOperandBits(c) <= c.getModule()->getDataLayout().getPointerSizeInBits();
  if (name == "__ubsan_handle_invalid_builtin_abort") {
    auto *data = dyn_cast<GlobalVariable>(c.getArgOperand(0)->stripPointerCasts());
    auto *init = data && data->hasInitializer() ? dyn_cast<ConstantStruct>(data->getInitializer())
                                               : nullptr;
    auto *kind = init ? dyn_cast<ConstantInt>(init->getOperand(1)) : nullptr;
    return kind && kind->getZExtValue() < 2 && counted.preconditions;
  }
  if (name == "__ubsan_handle_float_cast_overflow_abort")
    return counted.preconditions;
  if (f->isIntrinsic())
    return name.starts_with("llvm.ubsantrap")
               ? counted.traps
               : f->getIntrinsicID() == Intrinsic::prefetch ||
                     (f->doesNotAccessMemory() && !c.doesNotReturn() &&
                      f->getIntrinsicID() != Intrinsic::returnaddress);

  // Reject recursion. The walker must fully expand any callee loops.
  if (!f->isDeclaration()) {
    if (depth >= 4 || f->isVarArg() || c.getFunctionType() != f->getFunctionType() ||
        (f->getMetadata("vereda.linked.model") &&
         (name == "strlen" || name == "memcmp" || name == "memchr" || name == "bcmp" ||
          !ir::stringOperands(c).empty() || !ir::stringArrayOperands(c).empty())))
      return false;
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.isByValArgument(i) ||
          (i < f->arg_size() && f->hasParamAttribute(i, Attribute::ByVal)))
        return false;
    auto [it, inserted] = body.callees.try_emplace(f, false);
    if (!inserted && (!it->second || !body.domain))
      return it->second;
    // The instruction audit is context independent. For a domain,
    // however, each invocation binds its own actual arguments.
    if (body.domain) {
      body.callees[f] = false;
      body.calls.push_back(&c);
    }
    SmallVector<std::pair<const BasicBlock *, const BasicBlock *>, 1> backEdges;
    FindFunctionBackedges(*f, backEdges);
    if (!backEdges.empty())
      body.nested.push_back(f);
    for (Instruction &inst : instructions(*f))
      if (!collect(inst, depth + 1, body))
        return false;
    if (body.domain)
      body.calls.pop_back();
    body.callees[f] = true;
    return true;
  }
  if (name.starts_with("__VERIFIER_nondet_")) {
    body.nondet = true;
    return c.arg_empty() && c.getType()->isIntegerTy();
  }
  // Ending the process after an unconditional violation cannot hide
  // a later check. Otherwise an abort acts like a path filter.
  if (ir::endsProcess(name)) {
    auto *prev = dyn_cast_or_null<CallBase>(c.getPrevNode());
    auto *target = prev ? ir::calledFunction(*prev) : nullptr;
    if (target && counted.call &&
        counted.call(*target, prev->arg_size()) == Counted::Call::Violation)
      return true;
  }
  if (ir::assumeSignature(c, *f) || name == "abort") {
    body.filtered = true;
    return true;
  }
  return false;
}

// Translate a callee's access into the iteration space of the caller.
// Only the outer function owns the ScalarEvolution instance. Bind each
// formal at its own call site before asking SCEV about any local value.
static const SCEV *inCaller(ScalarEvolution &se, Value *v, ArrayRef<const CallBase *> calls) {
  if (calls.empty() || isa<Constant>(v))
    return se.getSCEV(v);
  if (auto *arg = dyn_cast<Argument>(v))
    return inCaller(se, calls.back()->getArgOperand(arg->getArgNo()), calls.drop_back());
  if (auto *cast = dyn_cast<CastInst>(v)) {
    auto op = cast->getOpcode();
    if (op != Instruction::ZExt && op != Instruction::SExt && op != Instruction::Trunc)
      return nullptr;
    if (const SCEV *x = inCaller(se, cast->getOperand(0), calls))
      return op == Instruction::SExt ? se.getTruncateOrSignExtend(x, v->getType())
                                     : se.getTruncateOrZeroExtend(x, v->getType());
    return nullptr;
  }
  auto *gep = dyn_cast<GetElementPtrInst>(v);
  if (!gep)
    return nullptr;
  const SCEV *base = inCaller(se, gep->getPointerOperand(), calls);
  const DataLayout &dl = gep->getDataLayout();
  unsigned bits = dl.getIndexTypeSizeInBits(gep->getType());
  APInt offset(bits, 0);
  SmallMapVector<Value *, APInt, 4> scales;
  if (!base || !gep->collectOffset(dl, bits, scales, offset))
    return nullptr;
  const SCEV *delta = se.getConstant(offset);
  for (auto &[index, scale] : scales) {
    const SCEV *x = inCaller(se, index, calls);
    if (!x)
      return nullptr;
    x = se.getTruncateOrSignExtend(x, delta->getType());
    delta = se.getAddExpr(delta, se.getMulExpr(x, se.getConstant(scale)));
  }
  return se.getAddExpr(base, delta);
}

bool Loops::collect(Instruction &inst, unsigned depth, Body &body) {
  // Undef is a fresh value per use, which one iteration would fix for all.
  if (floating(inst) || any_of(inst.operands(), [](const Use &u) { return isa<UndefValue>(u); }))
    return false;
  if (body.cyclic && inst.hasPoisonGeneratingFlags())
    return false;
  if (body.domain) {
    if (isa<FreezeInst>(inst))
      return false;
    if (auto *c = dyn_cast<CallBase>(&inst)) {
      auto *f = ir::calledFunction(*c);
      if (!f || (f->isDeclaration() &&
                 !(f->getName().starts_with("__VERIFIER_nondet_") || ir::assumeSignature(*c, *f))) ||
          (counted.call && counted.call(*f, c->arg_size()) != Counted::Call::Ordinary))
        return false;
    }
    if (isa<LoadInst, StoreInst>(inst)) {
      auto *p = isa<LoadInst>(inst) ? cast<LoadInst>(inst).getPointerOperand()
                                   : cast<StoreInst>(inst).getPointerOperand();
      const SCEV *address = inCaller(se, p, body.calls);
      if (!address)
        return false;
      body.domain->accesses.push_back({&inst, address});
    }
  }
  if (auto *c = dyn_cast<CallBase>(&inst))
    return callOk(*c, depth, body);
  if (auto *l = dyn_cast<LoadInst>(&inst)) {
    body.reads.push_back(l);
    return l->isSimple() && !l->getPointerAddressSpace() && !l->getType()->isScalableTy();
  }
  if (auto *s = dyn_cast<StoreInst>(&inst)) {
    body.writes.push_back(s);
    return s->isSimple() && !s->getPointerAddressSpace() &&
           s->getValueOperand()->getType()->isIntegerTy();
  }
  if (isa<UnreachableInst>(inst)) { // as the walker reads it
    auto *prev = dyn_cast_or_null<CallBase>(inst.getPrevNode());
    return counted.assertions || (prev && prev->doesNotReturn());
  }
  if (inst.isTerminator())
    return isa<UncondBrInst, CondBrInst, SwitchInst, ReturnInst>(inst);
  if (body.cyclic && (canCreateUndefOrPoison(cast<Operator>(&inst)) ||
                      (inst.isIntDivRem() && !ir::totalDivisor(inst))))
    return false;
  return !isa<AllocaInst>(inst) && !inst.mayHaveSideEffects() && !inst.mayReadFromMemory();
}

// The global, or alloca from before l, that p points into, if it is one.
const Value *Loops::base(const Value *p, const Loop *l) {
  auto *u = dyn_cast<SCEVUnknown>(se.getPointerBase(se.getSCEV(const_cast<Value *>(p))));
  const Value *v = u ? u->getValue() : nullptr;
  if (isa_and_nonnull<GlobalVariable>(v))
    return v;
  auto *a = dyn_cast_or_null<AllocaInst>(v);
  return a && !l->contains(a) ? a : nullptr;
}

namespace {
class ExtendedRecurrences : public SCEVRewriteVisitor<ExtendedRecurrences> {
  const IterationDomain::Coordinates *domain;

  // A local visit bound may justify widening the address recurrence
  // even when SCEV cannot infer the trip count from the CFG. Never add
  // global no-wrap flags from a proof confined to this domain.
  bool fits(const SCEVAddRecExpr *r) {
    if (!domain)
      return false;
    auto *base = dyn_cast<SCEVConstant>(r->getStart());
    auto *step = dyn_cast<SCEVConstant>(r->getStepRecurrence(SE));
    if (!base || !step)
      return false;
    for (auto [axis, count] : domain->axes)
      if (axis == r->getLoop()) {
        const APInt &start = base->getAPInt();
        return step->isZero() || (~start).udiv(step->getAPInt()).uge(count - 1);
      }
    return false;
  }

public:
  explicit ExtendedRecurrences(ScalarEvolution &se, const IterationDomain::Coordinates *domain = nullptr)
      : SCEVRewriteVisitor(se), domain(domain) {}
  const SCEV *visitZeroExtendExpr(const SCEVZeroExtendExpr *e) {
    auto extend = [&](const SCEV *x) { return SE.getZeroExtendExpr(x, e->getType()); };
    const SCEV *op = visit(e->getOperand());
    auto *r = dyn_cast<SCEVAddRecExpr>(op);
    if (!r || !r->isAffine() || (!r->hasNoUnsignedWrap() && !fits(r)))
      return extend(op);
    return SE.getAddRecExpr(extend(r->getStart()), extend(r->getStepRecurrence(SE)), r->getLoop(),
                            r->hasNoUnsignedWrap() ? SCEV::FlagNUW : SCEV::FlagAnyWrap);
  }
  const SCEV *visitSignExtendExpr(const SCEVSignExtendExpr *e) {
    auto extend = [&](const SCEV *x) { return SE.getSignExtendExpr(x, e->getType()); };
    const SCEV *op = visit(e->getOperand());
    auto *r = dyn_cast<SCEVAddRecExpr>(op);
    if (!r || !r->isAffine() || !r->hasNoSignedWrap())
      return extend(op);
    return SE.getAddRecExpr(extend(r->getStart()), extend(r->getStepRecurrence(SE)), r->getLoop(),
                            SCEV::FlagNSW);
  }
};
} // namespace

// Visit the unmodified innermost body at an arbitrary tuple. Every
// enclosing loop must execute the next one exactly once per iteration.
// Its control and scalar recurrences may contribute to the body, but no
// memory effect, check or fresh input can be lost by skipping that level.
std::optional<Summary> Loops::writerDomain(Loop *l) {
  IterationDomain::Coordinates d;
  auto *leaf = l;
  while (!leaf->isInnermost()) {
    if (leaf->getSubLoops().size() != 1)
      return std::nullopt;
    leaf = leaf->getSubLoops().front();
  }
  auto sum = match(l, leaf);
  if (!sum || !sum->element || sum->reduction || sum->fold || sum->bounded)
    return std::nullopt;
  leaf = l;
  uint64_t limit = maxIntN(l->getHeader()->getDataLayout().getPointerSizeInBits());
  for (;;) {
    BasicBlock *test = leaf->getExitingBlock();
    if (!leaf->getLoopLatch() || (leaf != l && !leaf->getExitBlock()) || !test ||
        !dt.dominates(test, leaf->getLoopLatch()))
      return std::nullopt;
    auto *n = dyn_cast<SCEVConstant>(leaf == l ? sum->trips : se.getExitCount(leaf, test));
    // The outer loop's final partial visit is walked separately. In
    // each inner loop, include its exiting visit if it reaches the
    // next axis. The innermost visit retains its actual store guards.
    bool tail = leaf != l && test != leaf->getHeader();
    if (tail && !leaf->isInnermost()) {
      auto *child = leaf->getSubLoops().front()->getHeader();
      if (!dt.dominates(child, test)) {
        if (!dt.dominates(test, child))
          return std::nullopt;
        tail = false;
      }
    }
    if (!n || n->getAPInt().ugt(limit / d.size - tail))
      return std::nullopt;
    uint64_t visits = n->getAPInt().getZExtValue() + tail;
    if (!visits)
      return std::nullopt;
    d.axes.push_back({leaf, visits});
    d.size *= d.axes.back().count;
    if (leaf->isInnermost())
      break;
    Loop *next = leaf->getSubLoops().front();
    if (!dt.dominates(next->getHeader(), leaf->getLoopLatch()))
      return std::nullopt;
    leaf = next;
  }
  const auto &dl = l->getHeader()->getDataLayout();
  if (!sum->nestedCallees.empty() || (sum->filtered && leaf->getExitingBlock() != leaf->getHeader()))
    return std::nullopt;
  ExtendedRecurrences widen(se, &d);
  for (auto [inst, address] : sum->accesses) {
    address = widen.visit(address);
    auto *store = dyn_cast<StoreInst>(inst);
    auto *load = dyn_cast<LoadInst>(inst);
    Type *ty = store ? store->getValueOperand()->getType() : load->getType();
    uint64_t width = dl.getTypeStoreSize(ty);
    if (!width)
      return std::nullopt;
    IterationDomain::Coordinates::Stream stream{};
    stream.read = load;
    stream.bytes = width;
    stream.align = store ? store->getAlign().value() : load->getAlign().value();
    // Each step must clear the entire inner footprint. Padded rows
    // leave holes that the memory lambda must preserve. No two visits
    // to this stream can touch the same byte.
    for (auto [loop, count] : reverse(d.axes)) {
      auto *ar = dyn_cast<SCEVAddRecExpr>(address);
      if (!ar || ar->getLoop() != loop || !ar->isAffine())
        return std::nullopt;
      auto *step = dyn_cast<SCEVConstant>(ar->getStepRecurrence(se));
      if (!step || step->getAPInt().ugt(limit / count))
        return std::nullopt;
      uint64_t pitch = step->getAPInt().getZExtValue();
      if (!stream.stride)
        stream.stride = pitch;
      if (pitch < stream.bytes || pitch % stream.stride || pitch % stream.align)
        return std::nullopt;
      stream.projection.emplace_back(count, pitch / stream.stride);
      stream.bytes += (count - 1) * pitch;
      address = ar->getStart();
    }
    if (!se.isLoopInvariant(address, l))
      return std::nullopt;
    stream.start = address;
    stream.cells = (stream.bytes - width) / stream.stride + 1;
    if (stream.cells == d.size)
      stream.projection.clear();
    d.streams.push_back(std::move(stream));
  }
  sum->coordinates = std::move(d);
  return sum;
}

// Project completed subloops out of the latch, then exponentiate the
// simultaneous affine update x -> A*x + b by squaring. SCEV does the
// modular arithmetic. Restrict variable coefficients to constants so
// composition keeps the representation linear in the number of inputs.
static ValueToSCEVMapTy finalValues(ScalarEvolution &se, const Loop *l, APInt count) {
  ValueToSCEVMapTy state, step;
  for (PHINode &phi : l->getHeader()->phis()) {
    if (!phi.getType()->isIntegerTy())
      return ValueToSCEVMapTy();
    auto *u = dyn_cast<SCEVUnknown>(se.getSCEV(&phi));
    if (!u)
      continue; // The walker already evaluates ordinary recurrences.
    if (u->getValue() != &phi)
      return ValueToSCEVMapTy();
    state[&phi] = se.getSCEV(phi.getIncomingValueForBlock(l->getLoopPreheader()));
    step[&phi] = se.getSCEVAtScope(phi.getIncomingValueForBlock(l->getLoopLatch()), l);
  }
  if (state.empty())
    return state;

  auto linear = [&](const SCEV *e) {
    if (se.isLoopInvariant(e, l))
      return true;
    if (auto *m = dyn_cast<SCEVMulExpr>(e); m && m->getNumOperands() == 2 &&
                                            isa<SCEVConstant>(m->getOperand(0)))
      e = m->getOperand(1);
    auto *u = dyn_cast<SCEVUnknown>(e);
    return u && state.contains(u->getValue());
  };
  for (auto &[phi, e] : step) {
    if (auto *a = dyn_cast<SCEVAddExpr>(e)) {
      if (!all_of(a->operands(), linear))
        return ValueToSCEVMapTy();
    } else if (!linear(e))
      return ValueToSCEVMapTy();
  }

  auto apply = [&](ValueToSCEVMapTy &values) {
    SCEVParameterRewriter rewrite(se, values);
    ValueToSCEVMapTy result;
    for (auto &[phi, e] : step)
      result[phi] = rewrite.visit(e);
    return result;
  };
  while (!count.isZero()) {
    if (count[0])
      state = apply(state);
    count.lshrInPlace(1);
    if (!count.isZero())
      step = apply(step);
  }
  return state;
}

// Compose a polynomial inner value with a non-wrapping affine count.
// Finite differences give its Newton coefficients without introducing symbolic
// division in the outer index. Count coefficients may be symbolic invariants.
class CompletedPolynomial : public SCEVRewriteVisitor<CompletedPolynomial> {
  const Loop *outer;

public:
  CompletedPolynomial(ScalarEvolution &se, const Loop *outer)
      : SCEVRewriteVisitor(se), outer(outer) {}
  const SCEV *visitAddRecExpr(const SCEVAddRecExpr *expr) {
    const SCEV *rewritten = SCEVRewriteVisitor::visitAddRecExpr(expr);
    auto *ar = dyn_cast<SCEVAddRecExpr>(rewritten);
    if (!ar || !ar->getType()->isIntegerTy() || ar->isAffine() ||
        !outer->contains(ar->getLoop()) || ar->getLoop() == outer)
      return rewritten;
    const SCEV *count = SE.getBackedgeTakenCount(ar->getLoop());
    auto *c = dyn_cast<SCEVAddRecExpr>(count);
    if (!c || c->getLoop() != outer || !c->isAffine())
      return rewritten;
    for (const SCEV *op : drop_begin(ar->operands()))
      if (!SE.isLoopInvariant(op, outer))
        return rewritten;
    unsigned degree = ar->getNumOperands() - 1;
    unsigned width = std::max<unsigned>(SE.getTypeSizeInBits(count->getType()),
                                        SE.getTypeSizeInBits(ar->getType()));
    // Binomial polynomials of degree d modulo 2^w have period dividing
    // 2^(w+d). Extra bits preserve division by the powers of two in d!,
    // including samples beyond the actual loop's nonnegative count domain.
    auto *sampleType = IntegerType::get(count->getType()->getContext(), width + degree + 1);
    // Extending the recurrence requires SCEV to prove no unsigned count
    // wrap over the outer loop. A cast left outside means refusal.
    auto *extended = dyn_cast<SCEVAddRecExpr>(SE.getZeroExtendExpr(count, sampleType));
    if (!extended || extended->getLoop() != outer || !extended->isAffine())
      return rewritten;
    SmallVector<const SCEV *, 8> samples;
    SmallVector<SCEVUse, 8> coefficients, operands;
    // The starting value may be the unsolved outer accumulator. Keep it
    // outside the composed recurrence so the caller can subtract it.
    operands.push_back(SE.getZero(sampleType));
    for (const SCEV *op : drop_begin(ar->operands()))
      operands.push_back(SE.getTruncateOrZeroExtend(op, sampleType));
    for (unsigned i = 0; i <= degree; ++i) {
      const SCEV *n = extended->evaluateAtIteration(SE.getConstant(sampleType, i), SE);
      samples.push_back(SE.getTruncateOrZeroExtend(
          SCEVAddRecExpr::evaluateAtIteration(operands, n, SE), ar->getType()));
    }
    while (!samples.empty()) {
      coefficients.push_back(samples.front());
      for (unsigned i = 1; i < samples.size(); ++i)
        samples[i - 1] = SE.getMinusSCEV(samples[i], samples[i - 1]);
      samples.pop_back();
    }
    return SE.getAddExpr(ar->getStart(),
                         SE.getAddRecExpr(coefficients, outer, SCEV::FlagAnyWrap));
  }
};

// SCEV builds no AddRec for a header phi whose back-edge value is an inner
// loop's LCSSA phi. Evaluating that value at l's scope completes the inner
// loops, with their own recurrences substituted; when it is the phi plus a
// value invariant in l, or an AddRec of l once the recurrences already found
// are substituted, the phi is the AddRec {start,+,step}. Repeating until
// nothing changes solves triangular systems, which give polynomial
// recurrences; others stay unknown.
static ValueToSCEVMapTy recurrences(ScalarEvolution &se, const Loop *l) {
  ValueToSCEVMapTy found;
  if (!l->getLoopPreheader() || !l->getLoopLatch())
    return found;
  for (const Loop *sub : *l)
    for (auto &[phi, e] : recurrences(se, sub))
      found[phi] = e;
  for (bool changed = true; changed;) {
    changed = false;
    for (PHINode &phi : l->getHeader()->phis()) {
      if (!phi.getType()->isIntegerTy() || found.contains(&phi))
        continue;
      auto *u = dyn_cast<SCEVUnknown>(se.getSCEV(&phi));
      if (!u || u->getValue() != &phi)
        continue;
      Value *back = phi.getIncomingValueForBlock(l->getLoopLatch());
      while (auto *exitPhi = dyn_cast<PHINode>(back)) {
        if (exitPhi->getNumIncomingValues() != 1)
          break;
        back = exitPhi->getIncomingValue(0);
      }
      const SCEV *next = se.getSCEV(back);
      next = CompletedPolynomial(se, l).visit(next);
      next = se.getSCEVAtScope(next, l);
      next = SCEVParameterRewriter::rewrite(
          se.getSCEVAtScope(SCEVParameterRewriter::rewrite(next, se, found), l), se, found);
      const SCEV *step = se.getMinusSCEV(next, u);
      auto invariant = [&](const SCEV *e) { return se.isLoopInvariant(e, l); };
      auto *ar = dyn_cast<SCEVAddRecExpr>(step);
      if (!invariant(step) && !(ar && ar->getLoop() == l && all_of(ar->operands(), invariant)))
        continue;
      const SCEV *start = se.getSCEV(phi.getIncomingValueForBlock(l->getLoopPreheader()));
      found[&phi] = se.getAddRecExpr(start, step, l, SCEV::FlagAnyWrap);
      changed = true;
    }
  }
  return found;
}

const SCEV *Loops::evolution(const Loop *l, Value *v) {
  if (!se.isSCEVable(v->getType()))
    return nullptr;
  // A completed subloop can hide an outer update from ScalarEvolution.
  // Use the same corrections for full exits and projected register facts.
  auto [it, fresh] = corrections.try_emplace(l);
  if (fresh)
    it->second = recurrences(se, l);
  const SCEV *e = se.getSCEV(v);
  return it->second.empty() ? e : SCEVParameterRewriter::rewrite(e, se, it->second);
}

std::optional<Summary> Loops::match(const Loop *l, const Loop *leaf) {
  BasicBlock *header = l->getHeader();
  if (threads || !l->getLoopPreheader() || !l->getLoopLatch())
    return std::nullopt;
  // Every completed iteration reaches this test. An exit away from the
  // header also executes part of the next iteration, even for zero trips.
  BasicBlock *test = l->isLoopExiting(header) ? header : l->getExitingBlock();
  if (test && !dt.dominates(test, l->getLoopLatch()))
    return std::nullopt;
  if (!test && any_of(l->blocks(), [&](BasicBlock *b) { return l->isLoopExiting(b); }))
    return std::nullopt;
  Summary sum;
  Body body;
  body.cyclic = !test;
  if (leaf)
    body.domain = &sum;
  for (BasicBlock *bb : l->blocks())
    for (Instruction &inst : *bb) {
      if (leaf && (!leaf->contains(bb) ||
                   (bb == leaf->getHeader() && leaf->isLoopExiting(bb))) &&
          (isa<CallBase>(inst) || inst.mayReadOrWriteMemory()))
        return std::nullopt;
      if (!collect(inst, 0, body))
        return std::nullopt;
    }
  if (!test) {
    if (!body.writes.empty() || body.nondet)
      return std::nullopt;
    // The widest integer supplies a candidate period. The walker must
    // prove the initial state, transition and wrap to visit zero before
    // trusting it, including for recurrences inferred through callees.
    unsigned width = 0;
    for (PHINode &phi : header->phis()) {
      if (!phi.getType()->isIntegerTy())
        return std::nullopt;
      width = std::max(width, phi.getType()->getIntegerBitWidth());
    }
    sum.trips = se.getConstant(APInt::getOneBitSet(std::max(2u, width + 1), width));
    sum.exit = nullptr;
    sum.nestedCallees = std::move(body.nested);
    return sum;
  }
  auto *br = dyn_cast<CondBrInst>(test->getTerminator());
  bool exhaustive = false;
  sum.finalVisit = test != header;
  if (br && l->contains(br->getSuccessor(0)) != l->contains(br->getSuccessor(1))) {
    sum.exit = br->getSuccessor(l->contains(br->getSuccessor(0)) ? 1 : 0);
    sum.trips = se.getExitCount(l, test);
  } else if (leaf && sum.finalVisit && test == l->getExitingBlock()) {
    // A switch can dispatch a branch outcome carried through a join.
    // Recover the original condition only if both arms have a single
    // disposition on all incoming edges. Keep the dispatch itself for
    // the final visit, including all exit PHIs.
    auto *sw = dyn_cast<SwitchInst>(test->getTerminator());
    auto *phi = sw ? dyn_cast<PHINode>(sw->getCondition()) : nullptr;
    if (!phi || phi->getParent() != test)
      return std::nullopt;
    auto *split = dt.getNode(test)->getIDom()->getBlock();
    auto *branch = dyn_cast<CondBrInst>(split->getTerminator());
    if (!branch || !l->contains(split) ||
        any_of(l->getSubLoops(), [&](Loop *child) { return child->contains(split); }))
      return std::nullopt;
    BasicBlock *dest[2] = {};
    for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
      auto *key = dyn_cast<ConstantInt>(phi->getIncomingValue(i));
      auto *pred = phi->getIncomingBlock(i);
      if (!key)
        return std::nullopt;
      auto *target = sw->findCaseValue(key)->getCaseSuccessor();
      bool left = dt.dominates(BasicBlockEdge(split, branch->getSuccessor(0)), pred);
      bool right = dt.dominates(BasicBlockEdge(split, branch->getSuccessor(1)), pred);
      if (left == right || (dest[right] && dest[right] != target))
        return std::nullopt;
      dest[right] = target;
    }
    if (!dest[0] || !dest[1] || l->contains(dest[0]) == l->contains(dest[1]))
      return std::nullopt;
    sum.exit = dest[l->contains(dest[0])];
    exhaustive = true;
    sum.trips = se.computeExitLimitFromCond(l, branch->getCondition(), sum.exit == dest[0],
                                           /*ControlsOnlyExit=*/false).ExactNotTaken;
  } else {
    return std::nullopt;
  }
  if (sum.finalVisit && isa<SCEVCouldNotCompute>(sum.trips))
    return std::nullopt;
  // For an inclusive upper bound, a unit induction can wrap if the last value
  // reaches INT_MAX (signed) or UINT_MAX (unsigned). Fall back when a
  // dominating guard or SCEV range excludes that endpoint, or when the bound
  // is a signed quotient by a constant > 1 evaluated in the header.
  if (isa<SCEVCouldNotCompute>(sum.trips)) {
    auto *cmp = dyn_cast<ICmpInst>(br->getCondition());
    if (!cmp)
      return std::nullopt;
    auto pred = sum.exit == br->getSuccessor(0) ? cmp->getInversePredicate()
                                               : cmp->getPredicate();
    bool signedPred = pred == ICmpInst::ICMP_SLE || pred == ICmpInst::ICMP_SLT;
    bool unsignedPred = pred == ICmpInst::ICMP_ULE || pred == ICmpInst::ICMP_ULT;
    if (!signedPred && !unsignedPred)
      return std::nullopt;
    bool inclusive = pred == ICmpInst::ICMP_SLE || pred == ICmpInst::ICMP_ULE;
    auto *ar = dyn_cast<SCEVAddRecExpr>(se.getSCEV(cmp->getOperand(0)));
    if (!ar || ar->getLoop() != l || !ar->getStepRecurrence(se)->isOne())
      return std::nullopt;
    Value *limit = cmp->getOperand(1);
    const SCEV *stop = nullptr;
    if (auto *div = dyn_cast<BinaryOperator>(limit);
        signedPred && div && div->getOpcode() == Instruction::SDiv &&
        l->isLoopInvariant(div->getOperand(0)) && !isa<UndefValue>(div->getOperand(0))) {
      auto *factor = dyn_cast<ConstantInt>(div->getOperand(1));
      if (factor && factor->getValue().sgt(1)) {
        sum.quotient = div;
        stop = se.getSCEV(div);
      }
    }
    if (!stop && l->isLoopInvariant(limit) && !isa<UndefValue>(limit)) {
      const SCEV *limitSCEV = se.getSCEV(limit);
      unsigned w = limit->getType()->getIntegerBitWidth();
      bool safe = !inclusive;
      if (!safe) {
        ConstantRange r = ir::guardedRange(limit, header, nullptr, dt);
        r = r.intersectWith(signedPred ? se.getSignedRange(limitSCEV)
                                       : se.getUnsignedRange(limitSCEV));
        APInt maxVal = signedPred ? APInt::getSignedMaxValue(w) : APInt::getMaxValue(w);
        safe = !r.contains(maxVal);
      }
      if (safe)
        stop = limitSCEV;
    }
    if (!stop)
      return std::nullopt;
    if (inclusive)
      stop = se.getAddExpr(stop, se.getOne(limit->getType()));
    const SCEV *bound = signedPred ? se.getSMaxExpr(ar->getStart(), stop)
                                   : se.getUMaxExpr(ar->getStart(), stop);
    sum.trips = se.getMinusSCEV(bound, ar->getStart());
  }
  if (isa<SCEVCouldNotCompute>(sum.trips) || se.getTypeSizeInBits(sum.trips->getType()) > 128)
    return std::nullopt;

  // The header runs once more than the body. The symbolic iteration
  // excludes that final visit, so even a load could lose an access check.
  if (!sum.finalVisit && any_of(*header, [](Instruction &i) { return i.mayReadOrWriteMemory() || isa<CallBase>(i); }))
    return std::nullopt;
  const DataLayout &dl = header->getDataLayout();
  if (body.filtered && !body.writes.empty()) {
    if (!body.nondet || (!leaf && !l->isInnermost()) || !body.nested.empty() ||
        body.writes.empty() || !body.reads.empty())
      return std::nullopt;
    // The image replaces a rejected input at every output. Each object
    // must therefore have a store on every completed iteration.
    SmallPtrSet<const Value *, 4> destinations;
    for (StoreInst *store : body.writes) {
      if (store->getFunction() != header->getParent() ||
          !dt.dominates(store->getParent(), (leaf ? leaf : l)->getLoopLatch()))
        return std::nullopt;
      auto *destination = base(store->getPointerOperand(), l);
      if (!destination || !destinations.insert(destination).second)
        return std::nullopt;
    }
    sum.filtered = true;
  }
  sum.nondet = body.nondet;
  sum.nestedCallees = std::move(body.nested);
  if (!body.writes.empty()) {
    sum.element = body.writes.front()->getValueOperand()->getType();
    uint64_t size = dl.getTypeStoreSize(sum.element);
    for (auto *st : body.writes) {
      if (st->getValueOperand()->getType() != sum.element)
        return std::nullopt;
      if (!sum.address && st->getFunction() == header->getParent()) {
        auto *ar = dyn_cast<SCEVAddRecExpr>(
            se.getSCEV(st->getPointerOperand()));
        if (ar && ar->getLoop() == l && ar->isAffine())
          sum.address = ar;
      }
    }
    // A reduction revisits an invariant cell instead of advancing by a
    // stride. Restrict the probe to a single full-width, always-executed
    // store and an acyclic body without calls or early exits.
    auto *store = body.writes.front();
    auto *cell = dyn_cast<AllocaInst>(store->getPointerOperand());
    if (body.writes.size() == 1 && cell && cell->isStaticAlloca() &&
        cell->getFunction() == header->getParent() && l->isInnermost() &&
        l->getExitingBlock() == header && dt.dominates(store->getParent(), l->getLoopLatch()) &&
        sum.element->getIntegerBitWidth() == 8 * size &&
        cell->getAllocationSize(dl) == size &&
        all_of(body.reads, [](LoadInst *r) { return r->getType()->isIntegerTy(); }) &&
        any_of(body.reads, [&](LoadInst *r) { return r->getPointerOperand() == cell; }) &&
        all_of(l->blocks(), [](BasicBlock *bb) {
          return none_of(*bb, [](const Instruction &i) {
            return isa<CallBase, FreezeInst, ReturnInst>(i);
          });
        }))
      sum.reduction = store;
    // The walker checks distinct stores together. Several cells can
    // form one contiguous tile of a wider affine recurrence.
    sum.stride = size;
    if (sum.address) {
      auto *step = dyn_cast<SCEVConstant>(sum.address->getStepRecurrence(se));
      if (!step || step->getAPInt().isZero())
        return std::nullopt;
      // A descending stream needs the independent last-writer proof.
      // A single store can bypass that proof, so keep it increasing.
      sum.descending = step->getAPInt().isNegative();
      APInt stride = step->getAPInt().abs();
      if ((sum.descending && body.writes.size() == 1) ||
          stride.getActiveBits() > 32 || stride.ult(size))
        return std::nullopt;
      sum.stride = stride.getZExtValue();
    }
    // Increasing addresses occupy disjoint byte ranges even modulo the
    // pointer width, provided the entire span fits.
    bool overflow;
    APInt count = se.getUnsignedRangeMax(sum.trips).zextOrTrunc(128);
    APInt bytes = count.umul_ov(APInt(128, sum.stride), overflow);
    sum.checkSpan = overflow || bytes.getActiveBits() > dl.getPointerSizeInBits();

    // A single affine write and reads at the same address or in separate
    // static objects discharge the frame directly. Otherwise check the
    // actual accesses under the iteration guard in the walker.
    sum.proveFrame = !sum.address || body.writes.size() != 1;
    if (!sum.proveFrame) {
      const Value *object = base(body.writes.front()->getPointerOperand(), l);
      sum.proveFrame = !object;
      for (auto *ld : body.reads) {
        if (ld->getFunction() != header->getParent()) {
          sum.proveFrame = true;
          break;
        }
        auto *p = ld->getPointerOperand();
        if (se.getSCEV(p) == sum.address && dl.getTypeStoreSize(ld->getType()) <= size)
          continue;
        auto *from = base(p, l);
        if (!object || !from || from == object) {
          sum.proveFrame = true;
          break;
        }
      }
    }
  }

  // Any other way out reports a violation and ends the path there.
  SmallVector<BasicBlock *, 4> exits;
  l->getExitBlocks(exits);
  for (BasicBlock *bb : exits) {
    if (bb == sum.exit || exhaustive)
      continue;
    if (!isa<UnreachableInst>(bb->getTerminator()))
      return std::nullopt;
    Body failure;
    for (Instruction &inst : *bb)
      if (!collect(inst, 0, failure))
        return std::nullopt;
    if (failure.filtered || !failure.writes.empty() || !failure.nested.empty() ||
        (sum.element && !failure.reads.empty()))
      return std::nullopt;
  }
  if (any_of(predecessors(sum.exit), [&](BasicBlock *p) { return p != test; }))
    return std::nullopt;
  // Only skip the representative walk when no instruction can observe
  // intermediate states. Require a finite exact count for every subloop.
  if (auto *n = dyn_cast<SCEVConstant>(sum.trips);
      n && n->getAPInt().ugt(Summary::UnrolledChecks) &&
      body.reads.empty() && body.writes.empty() &&
      all_of(l->blocks(), [](BasicBlock *bb) {
        return none_of(*bb, [](Instruction &i) { return isa<CallBase>(i); });
      })) {
    auto finite = [&](const Loop *sub) {
      return sub->getExitingBlock() == sub->getHeader() &&
             isa<SCEVConstant>(se.getExitCount(sub, sub->getHeader()));
    };
    if (all_of(l->getLoopsInPreorder(), finite)) {
      sum.finalValues = finalValues(se, l, n->getAPInt());
      if (!sum.finalValues.empty())
        return sum;
    }
  }
  // An overflow check, a with.overflow intrinsic whose flag only branches
  // to a violation, keeps its branch: the walker bounds the representative
  // partial total by the addend's range so that the check stays exact.
  auto overflowCheck = [&](const Value *v) {
    auto *ii = dyn_cast_if_present<WithOverflowInst>(v);
    bool tested = false;
    return ii &&
           all_of(ii->users(),
                  [&](const User *u) {
                    auto *ev = dyn_cast<ExtractValueInst>(u);
                    if (!ev)
                      return false;
                    if (ev->getIndices()[0] == 0)
                      return true;
                    tested |= !ev->use_empty();
                    return all_of(ev->users(), [&](const User *b) {
                      auto *br = dyn_cast<CondBrInst>(b);
                      return br && br->getCondition() == ev &&
                             !l->contains(br->getSuccessor(0)) &&
                             l->contains(br->getSuccessor(1));
                    });
                  }) &&
           tested;
  };
  for (PHINode &phi : header->phis()) {
    if (!phi.getType()->isIntegerTy() || !isa<SCEVUnknown>(se.getSCEV(&phi)) ||
        !isa<SCEVUnknown>(evolution(l, &phi)))
      continue;
    // Both reductions bind the accumulator as a bit-vector. An i1 PHI
    // is a Boolean in the encoder, including when it guards its own update.
    if (phi.getType()->isIntegerTy(1) || sum.bounded || sum.fold)
      return std::nullopt;
    auto *update = dyn_cast<BinaryOperator>(phi.getIncomingValueForBlock(l->getLoopLatch()));
    // Follow the accumulator through the body. What it may do to the next
    // value is the walker's to prove; here only find who else sees it.
    bool plain = true, unchecked = false;
    SmallSetVector<Instruction *, 8> chain;
    chain.insert(&phi);
    for (unsigned n = 0; n < chain.size(); ++n)
      for (User *user : chain[n]->users()) {
        auto *i = dyn_cast<Instruction>(user);
        if (!i || i == &phi || (isa<PHINode>(i) && i->getParent() == sum.exit))
          continue;
        if (!l->contains(i)) {
          sum.observed = true;
          continue;
        }
        if (auto *ii = dyn_cast<WithOverflowInst>(i)) {
          // The bound below needs one check, of the accumulator itself.
          if (sum.checked || ii->getBinaryOp() == Instruction::Mul || !overflowCheck(ii))
            return std::nullopt;
          bool left = chain.contains(dyn_cast<Instruction>(ii->getLHS()));
          if (!left && ii->getBinaryOp() == Instruction::Sub)
            return std::nullopt;
          // An unbounded addend leaves every partial total arbitrary, and
          // its check could only fail.
          const SCEV *e = se.getSCEV(left ? ii->getRHS() : ii->getLHS());
          ConstantRange range = ii->isSigned() ? se.getSignedRange(e) : se.getUnsignedRange(e);
          if (range.isFullSet())
            return std::nullopt;
          unsigned wide = range.getBitWidth() + 1;
          sum.checked = true;
          sum.checkSigned = ii->isSigned();
          sum.low = ii->isSigned() ? range.getSignedMin().sext(wide)
                                   : range.getUnsignedMin().zext(wide);
          sum.high = ii->isSigned() ? range.getSignedMax().sext(wide)
                                    : range.getUnsignedMax().zext(wide);
          if (ii->getBinaryOp() == Instruction::Sub) {
            std::swap(sum.low, sum.high);
            sum.low.negate();
            sum.high.negate();
          }
          if (!dt.dominates(ii->getParent(), l->getLoopLatch())) {
            sum.low = APIntOps::smin(sum.low, APInt::getZero(wide));
            sum.high = APIntOps::smax(sum.high, APInt::getZero(wide));
          }
          chain.insert(i);
        } else if (auto *ev = dyn_cast<ExtractValueInst>(i)) {
          if (ev->getIndices()[0] == 0) // the flag only leaves the loop
            chain.insert(i);
        } else if (isa<BinaryOperator, CastInst, ICmpInst, SelectInst>(i) ||
                   (isa<PHINode>(i) && i->getParent() != header)) {
          plain &= !i->hasPoisonGeneratingFlags();
          unchecked |= isa<BinaryOperator, CastInst>(i);
          chain.insert(i);
        } else {
          sum.observed = true;
        }
      }
    // A read-only scan can have an assumption, a conditional update or
    // several arithmetic operations between the accumulator and the latch.
    // Every candidate still needs a proof over the actual transition.
    if (body.writes.empty() && !body.nondet && !body.reads.empty() &&
        body.nested.empty() && l->isInnermost() && l->getExitingBlock() == header &&
        !sum.checked &&
        (body.filtered || !update || !is_contained(update->operands(), &phi))) {
      sum.bounded = &phi;
      // A contiguous read proposes an element for a min/max proof.
      // It need not dominate the latch. The walker checks the relation
      // even on paths that bypass this load.
      for (LoadInst *load : body.reads) {
        if (load->getType() != phi.getType() || load->getFunction() != header->getParent())
          continue;
        auto *ar = dyn_cast<SCEVAddRecExpr>(se.getSCEV(load->getPointerOperand()));
        if (!ar || ar->getLoop() != l || !ar->isAffine())
          continue;
        auto *step = dyn_cast<SCEVConstant>(ar->getStepRecurrence(se));
        unsigned bytes = dl.getTypeStoreSize(phi.getType());
        if (step && step->getAPInt() == bytes && phi.getType()->isIntegerTy(bytes * 8)) {
          sum.scan = ar;
          break;
        }
      }
    }
    // The bound on a checked total counts one checked addend per iteration
    // and nothing else.
    if (plain && !(sum.checked && unchecked) && !body.filtered && body.writes.empty() && !body.nondet && body.nested.empty() &&
        l->isInnermost())
      sum.fold = &phi;
    if (!sum.fold && !sum.bounded)
      return std::nullopt;
  }
  if (sum.finalVisit && (sum.fold || sum.bounded || sum.filtered))
    return std::nullopt;
  if (body.filtered && body.writes.empty() && !sum.bounded)
    return std::nullopt;
  return sum;
}

const SCEV *addressOf(ScalarEvolution &se, const Value *pointer) {
  return ExtendedRecurrences(se).visit(se.getSCEV(const_cast<Value *>(pointer)));
}

} // namespace vereda::analysis
