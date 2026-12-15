#include "walker/ranking.h"
#include "walker/synthesis.h"
#include "ir/callee.h"
#include "analysis/loops.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <algorithm>
#include <optional>

using namespace llvm;
namespace vereda::walker {

namespace {
// A finite dataflow proof over SSA definitions. A bit denotes a possible
// sign of *any* dynamic instance, including later enclosing iterations.
// Start with no instances and add signs until every incoming edge and
// transfer is closed. Thus induction on the executed instructions covers
// every visit, even for mutually recursive phis. Unknown producers (in
// particular loads and calls) supply all signs. Never consult nowrap flags.
class EntrySigns {
  enum : unsigned { Negative = 1, Zero = 2, Positive = 4, All = 7 };
  DominatorTree &dt;
  DenseMap<Value *, unsigned> signs;
  DenseSet<Value *> unaudited;

  static unsigned classify(const ConstantRange &r) {
    if (r.isEmptySet())
      return 0;
    return (r.getSignedMin().isNegative() ? Negative : 0) |
           (r.contains(APInt(r.getBitWidth(), 0)) ? Zero : 0) |
           (r.getSignedMax().isStrictlyPositive() ? Positive : 0);
  }

  unsigned possible(Value *v) const {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return classify(ConstantRange(c->getValue()));
    return isa<Instruction>(v) ? signs.lookup(v) : All;
  }

  unsigned filtered(Value *v, ICmpInst *cmp, bool taken) const {
    unsigned mask = possible(v);
    if (!cmp || unaudited.contains(v))
      return mask;
    bool swapped = cmp->getOperand(1) == v;
    if (cmp->getOperand(swapped ? 1 : 0) != v)
      return mask;
    auto *c = dyn_cast<ConstantInt>(cmp->getOperand(swapped ? 0 : 1));
    if (!c)
      return mask;
    auto pred = swapped ? cmp->getSwappedPredicate() : cmp->getPredicate();
    return mask & classify(ConstantRange::makeExactICmpRegion(
        taken ? pred : CmpInst::getInversePredicate(pred), c->getValue()));
  }

  // A branch testing this very SSA value constrains it on its taken
  // edge and at uses dominated by that edge. The definition dominates
  // the test, so re-executing the definition en route to such a use
  // would require passing the test again. No facts transfer to a reload.
  unsigned at(Value *v, BasicBlock *block, BasicBlock *to = nullptr) const {
    unsigned mask = possible(v);
    if (!isa<Instruction, Argument>(v) || unaudited.contains(v))
      return mask;
    for (User *user : v->users()) {
      auto *cmp = dyn_cast<ICmpInst>(user);
      if (!cmp)
        continue;
      for (User *test : cmp->users()) {
        auto *br = dyn_cast<CondBrInst>(test);
        if (!br || br->getSuccessor(0) == br->getSuccessor(1))
          continue;
        for (unsigned edge : {0u, 1u}) {
          auto *dest = br->getSuccessor(edge);
          if ((br->getParent() == block && dest == to) ||
              dt.dominates(BasicBlockEdge(br->getParent(), dest), block))
            mask &= filtered(v, cmp, edge == 0);
        }
      }
    }
    return mask;
  }

  // Keep literals exact. Apply modular operations to each pair of sign
  // classes separately, so adding a sign can only add possible outputs.
  template <class Fn> void ranges(Value *v, Fn visit) const {
    if (auto *c = dyn_cast<ConstantInt>(v)) {
      visit(ConstantRange(c->getValue()));
      return;
    }
    unsigned mask = possible(v), width = v->getType()->getIntegerBitWidth();
    APInt zero(width, 0), min = APInt::getSignedMinValue(width);
    if (mask & Negative)
      visit(ConstantRange(min, zero));
    if (mask & Zero)
      visit(ConstantRange(zero));
    if ((mask & Positive) && width > 1)
      visit(ConstantRange(APInt(width, 1), min));
  }

  unsigned transfer(Instruction *inst) const {
    unsigned result = 0;
    if (auto *phi = dyn_cast<PHINode>(inst)) {
      for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
        result |= at(phi->getIncomingValue(i), phi->getIncomingBlock(i), phi->getParent());
      return result;
    }
    if (auto *s = dyn_cast<SelectInst>(inst)) {
      // Each operand is used only under its own condition. As with a
      // branch, filter only the tested SSA value, never a related reload.
      auto *cmp = dyn_cast<ICmpInst>(s->getCondition());
      return filtered(s->getTrueValue(), cmp, true) |
             filtered(s->getFalseValue(), cmp, false);
    }
    switch (inst->getOpcode()) {
    case Instruction::Trunc: case Instruction::ZExt: case Instruction::SExt:
      ranges(inst->getOperand(0), [&](const ConstantRange &x) {
        result |= classify(x.castOp(cast<CastInst>(inst)->getOpcode(),
                                    inst->getType()->getIntegerBitWidth()));
      });
      return result;
    case Instruction::Add: case Instruction::Sub: case Instruction::Mul:
    case Instruction::And: case Instruction::Or: case Instruction::Xor:
      ranges(inst->getOperand(0), [&](const ConstantRange &x) {
        ranges(inst->getOperand(1), [&](const ConstantRange &y) {
          result |= classify(x.binaryOp(cast<BinaryOperator>(inst)->getOpcode(), y));
        });
      });
      return result;
    default:
      return All;
    }
  }

public:
  EntrySigns(DominatorTree &dt, function_ref<bool(Instruction &)> total) : dt(dt) {
    // Preserve the guard audit through the full dependency graph, including
    // phi cycles. A simple load is an opaque SSA root. Its address and the
    // contents of memory never participate in the proof.
    SmallVector<Instruction *> work, invalid;
    for (Instruction &i : instructions(*dt.getRoot()->getParent())) {
      if (!i.getType()->isIntegerTy())
        continue;
      work.push_back(&i);
      auto *load = dyn_cast<LoadInst>(&i);
      if (!(load && load->isSimple()) && !total(i))
        invalid.push_back(&i);
    }
    while (!invalid.empty()) {
      Instruction *i = invalid.pop_back_val();
      if (!unaudited.insert(i).second)
        continue;
      for (User *u : i->users())
        if (auto *use = dyn_cast<Instruction>(u); use && use->getType()->isIntegerTy())
          invalid.push_back(use);
    }
    while (!work.empty()) {
      Instruction *i = work.pop_back_val();
      unsigned added = transfer(i) & ~signs.lookup(i);
      if (!added)
        continue;
      signs[i] |= added;
      for (User *u : i->users())
        if (auto *use = dyn_cast<Instruction>(u); use && use->getType()->isIntegerTy())
          work.push_back(use);
    }
  }

  void constrain(Loop &loop, Transition &tr, encode::Encoder &enc, bool prefix) const {
    auto &t = enc.terms();
    BasicBlock *header = loop.getHeader();
    auto restrict = [&](unsigned mask, encode::Term x) {
      if (!mask || mask == All || !x || !x.isBV() || x.width() == 1)
        return;
      auto zero = t.bv(0, x.width());
      if (!(mask & Negative))
        tr.next = t.land(tr.next, t.lnot(t.slt(x, zero)));
      if (!(mask & Zero))
        tr.next = t.land(tr.next, t.lnot(t.eq(x, zero)));
      if (!(mask & Positive))
        tr.next = t.land(tr.next, t.lnot(t.slt(zero, x)));
    };
    unsigned index = 0;
    for (PHINode &phi : header->phis())
      restrict(possible(&phi), tr.pre[index++]);
    // Only the scalar walk keeps outside inputs as stable fresh bindings.
    if (prefix)
      return;
    DenseSet<Value *> seen;
    for (BasicBlock *b : loop.blocks())
      for (Instruction &i : *b)
        for (Value *v : i.operands())
          if (v->getType()->isIntegerTy() && isa<Instruction, Argument>(v) &&
              loop.isLoopInvariant(v) && dt.dominates(v, header->getTerminator()) &&
              seen.insert(v).second)
            restrict(at(v, header), enc.bound(v));
  }
};

static bool sameObject(ICmpInst *cmp) {
  // Do not let an order chosen for laying out unrelated allocations
  // become an invariant of the program. Require one fixed object for
  // both operands, following all arms of recurrent pointers.
  SmallVector<Value *> work{cmp->getOperand(0), cmp->getOperand(1)};
  SmallPtrSet<Value *, 8> seen;
  Value *base = nullptr;
  while (!work.empty()) {
    Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    if (v->getType()->getPointerAddressSpace())
      return false;
    if (auto *g = dyn_cast<GEPOperator>(v))
      work.push_back(g->getPointerOperand());
    else if (auto *phi = dyn_cast<PHINode>(v))
      for (Value *x : phi->incoming_values())
        work.push_back(x);
    else if (auto *sel = dyn_cast<SelectInst>(v)) {
      work.push_back(sel->getTrueValue());
      work.push_back(sel->getFalseValue());
    } else if (isa<GlobalVariable, AllocaInst>(v) && (!base || base == v))
      base = v;
    else
      return false;
  }
  return base != nullptr;
}

// An instruction in unreachable IR can have a cyclic pointer definition.
static Value *addressBase(Value *v) {
  SmallPtrSet<Value *, 8> seen;
  while (auto *g = dyn_cast<GEPOperator>(v)) {
    if (!seen.insert(v).second)
      return nullptr;
    v = g->getPointerOperand();
  }
  return v;
}

static bool supportedBody(Loop &loop, Function &entry, const Value *byteBase,
                          function_ref<bool(Instruction &)> total) {
  // Additional state is read through the ordinary byte memory, including
  // writes through different aliases and calls. Only admit fixed object
  // roots, scalar accesses and fully inspected, nonrecursive callees.
  SmallVector<Function *> helpers;
  SmallPtrSet<Function *, 8> visited;
  auto supported = [&](Instruction &i) {
    if (total(i))
      return true;
    // A pointer argument cannot alias a fresh alloca in this activation.
    // For any other opaque base require a single address space. Decline
    // comparisons or calls that could observe the identity of the root.
    if (byteBase) {
      if (!isa<GetElementPtrInst, LoadInst, StoreInst>(i))
        return false;
      for (Value *v : i.operands()) {
        if (!v->getType()->isPointerTy())
          continue;
        v = addressBase(v);
        if (!v || (v != byteBase && !(isa<Argument>(byteBase) && isa<AllocaInst>(v))))
          return false;
      }
    }
    // Reject undefined operands, pointer casts and other constant
    // expressions outside this audit. GEP constant expressions carry
    // only a global and integer indices.
    for (Value *v : i.operands()) {
      if (isa<Instruction, Argument, ConstantInt, GlobalVariable, Function, BasicBlock>(v))
        continue;
      auto *g = dyn_cast<GEPOperator>(v);
      if (!g || !isa<GlobalVariable>(g->getPointerOperand()) || !g->hasAllConstantIndices())
        return false;
    }
    if (auto *shift = dyn_cast<BinaryOperator>(&i);
        shift && shift->isShift() && shift->getType()->isIntegerTy()) {
      auto *n = dyn_cast<ConstantInt>(shift->getOperand(1));
      return n && n->getValue().ult(shift->getType()->getIntegerBitWidth());
    }
    if (auto *c = dyn_cast<CallInst>(&i)) {
      auto *f = c->getCalledFunction();
      if (!f || f == &entry || f->isDeclaration() || f->isVarArg() || c->hasOperandBundles() ||
          c->getCallingConv() != CallingConv::C || f->getCallingConv() != CallingConv::C ||
          (!c->getType()->isIntegerTy() && !c->getType()->isVoidTy()))
        return false;
      for (auto [index, arg] : enumerate(f->args()))
        if ((!arg.getType()->isIntegerTy() && !arg.getType()->isPointerTy()) ||
            arg.hasPassPointeeByValueCopyAttr() || c->paramHasAttr(index, Attribute::ByVal))
          return false;
      if (visited.insert(f).second)
        helpers.push_back(f);
      return true;
    }
    if (auto *cmp = dyn_cast<ICmpInst>(&i);
        cmp && cmp->getOperand(0)->getType()->isPointerTy()) {
      return sameObject(cmp);
    }
    if (auto *l = dyn_cast<LoadInst>(&i))
      return l->isSimple() && l->getType()->isIntegerTy() && !l->getPointerAddressSpace();
    if (auto *w = dyn_cast<StoreInst>(&i))
      return w->isSimple() && w->getValueOperand()->getType()->isIntegerTy() &&
             !w->getPointerAddressSpace();
    return isa<PHINode, SelectInst, GetElementPtrInst>(i) && i.getType()->isPointerTy() &&
           !i.getType()->getPointerAddressSpace();
  };
  if (!all_of(loop.blocks(), [&](BasicBlock *b) { return all_of(*b, supported); }))
    return false;
  // Prover audits all reachable calls for recursion. Also require the
  // local call graph to be acyclic for standalone ranking clients.
  DenseMap<Function *, unsigned> degree;
  for (size_t i = 0; i < helpers.size(); ++i) {
    Function *f = helpers[i];
    LoopInfo loops{DominatorTree(*f)};
    ReversePostOrderTraversal<Function *> order(f);
    if (!loops.empty() || containsIrreducibleCFG<BasicBlock *>(order, loops) ||
        !all_of(instructions(f), supported))
      return false;
    for (Instruction &inst : instructions(f))
      if (auto *call = dyn_cast<CallInst>(&inst); call && visited.contains(call->getCalledFunction()))
        ++degree[call->getCalledFunction()];
  }
  SmallVector<Function *> ready;
  for (Function *f : helpers)
    if (!degree.lookup(f))
      ready.push_back(f);
  while (!ready.empty()) {
    Function *f = ready.pop_back_val();
    visited.erase(f);
    for (Instruction &inst : instructions(f))
      if (auto *call = dyn_cast<CallInst>(&inst); call && visited.contains(call->getCalledFunction()))
        if (!--degree[call->getCalledFunction()])
          ready.push_back(call->getCalledFunction());
  }
  return visited.empty();
}
} // namespace

bool ranking(Loop &target, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             function_ref<bool(encode::Term, ArrayRef<encode::Term>, std::vector<APInt> &)>
                 unsatisfiable, RankingAnalysis *analysis) {
  Function &entry = *target.getHeader()->getParent();
  // Reject pointer arguments to main. With argv the walker assumes
  // argc >= 1, but C permits zero. An integer-only main, including
  // main(int argc), gets arbitrary inputs without that assumption.
  Value *byteBase = nullptr;
  for (Argument &arg : entry.args()) {
    if (arg.getType()->isIntegerTy())
      continue;
    if (byteBase || entry.getName() == "main" || !arg.getType()->isPointerTy() ||
        arg.getType()->getPointerAddressSpace() || arg.hasPassPointeeByValueCopyAttr())
      return false;
    byteBase = &arg;
  }
  Loop *loop = &target;
  // Total integer SSA with nondet/assume calls, reading nothing else.
  auto total = [](Instruction &inst) {
    for (const Value *operand : inst.operands())
      if (!isa<Instruction, Argument, ConstantInt, BasicBlock, Function>(operand))
        return false;
    if (!inst.getType()->isVoidTy() && !inst.getType()->isIntegerTy())
      return false;
    if (auto *call = dyn_cast<CallBase>(&inst)) {
      Function *f = ir::calledFunction(*call);
      bool builtin = f && f->isDeclaration() && isa<CallInst>(call) &&
          !call->hasOperandBundles() && !f->isVarArg() &&
          call->getFunctionType() == f->getFunctionType() &&
          call->getCallingConv() == CallingConv::C && f->getCallingConv() == CallingConv::C &&
          ((f->getName().starts_with("__VERIFIER_nondet_") && call->arg_empty() &&
            call->getType()->isIntegerTy()) ||
           (f->getName() == "__VERIFIER_assume" && call->arg_size() == 1 &&
            call->getType()->isVoidTy() && call->getArgOperand(0)->getType()->isIntegerTy(32)));
      if (!builtin)
        return false;
    }
    if (auto *cmp = dyn_cast<ICmpInst>(&inst);
        cmp && !cmp->getOperand(0)->getType()->isIntegerTy())
      return false;
    // These instructions are total with poison flags stripped. In
    // particular, do not reason past a C/LLVM assumption with UB on failure.
    switch (inst.getOpcode()) {
    case Instruction::PHI: case Instruction::Add: case Instruction::Sub:
    case Instruction::Mul: case Instruction::And: case Instruction::Or:
    case Instruction::Xor: case Instruction::Select: case Instruction::Trunc:
    case Instruction::ZExt: case Instruction::SExt: case Instruction::ICmp:
    case Instruction::CondBr: case Instruction::UncondBr: case Instruction::Ret:
    case Instruction::Call:
      break;
    default:
      return false;
    }
    return true;
  };
  if (!byteBase) {
    // A root from a prior dynamic allocation or a call need not be
    // disjoint from anything. It can stand for the entire byte address
    // space only when all memory operands derive from that one root.
    for (BasicBlock *b : loop->blocks())
      for (Instruction &i : *b)
        for (Value *v : i.operands()) {
          if (!v->getType()->isPointerTy())
            continue;
          v = addressBase(v);
          if (!v)
            return false;
          auto *a = dyn_cast<AllocaInst>(v);
          if (!isa<CallInst>(v) && (!a || a->isStaticAlloca()))
            continue;
          if ((byteBase && v != byteBase) || v->getType()->getPointerAddressSpace() ||
              !loop->isLoopInvariant(v))
            return false;
          byteBase = v;
        }
  }
  if (!supportedBody(target, entry, byteBase, total))
    return false;
  // Standalone clients may omit a context. The termination prover supplies
  // its own analyses and retains the walk metadata across every loop.
  std::unique_ptr<DominatorTree> ownedDT;
  std::unique_ptr<LoopInfo> ownedLI;
  std::unique_ptr<TargetLibraryInfoImpl> ownedTLI;
  std::unique_ptr<analysis::Loops> ownedLoops;
  std::unique_ptr<RankingAnalysis> ownedAnalysis;
  if (!analysis) {
    ownedDT = std::make_unique<DominatorTree>(entry);
    ownedLI = std::make_unique<LoopInfo>(*ownedDT);
    ownedTLI = std::make_unique<TargetLibraryInfoImpl>(entry.getParent()->getTargetTriple());
    ownedLoops = std::make_unique<analysis::Loops>(
        entry, *ownedDT, *ownedLI, *ownedTLI, analysis::Counted{}, false);
    ownedAnalysis = std::make_unique<RankingAnalysis>(entry, *ownedDT, *ownedLI, *ownedLoops);
    analysis = ownedAnalysis.get();
  }
  auto &li = analysis->li;
  checks::Checks checks;
  Trace trace;
  std::vector<Transition> relations;
  Options opts = options;
  opts.property = Property::Termination;
  // Never discard a path on the strength of a failed memory check.
  opts.pointerCheck = false;
  opts.unwind = 1;
  opts.showIterations = false;
  opts.summarise = false;
  // When this is the function's only loop and the whole function is total
  // integer code, every entry starts from arbitrary arguments, so the facts
  // its prefix establishes hold on each entry and may support the rank.
  if (!analysis->totalFunction)
    analysis->totalFunction = all_of(instructions(entry), total);
  bool totalFunction = *analysis->totalFunction;
  bool prefix = loop->isInnermost() && li.getTopLevelLoops().size() == 1 &&
                li.getTopLevelLoops().front()->getHeader() == loop->getHeader() && totalFunction &&
                !byteBase;
  bool entryGuards = !loop->getParentLoop() && totalFunction;
  if (Error e = prefix ? transitions(entry, *loop->getHeader(), opts, enc, mem, checks, trace,
                                    relations, analysis->transition.get())
                       : scalarLoopTransition(*loop->getHeader(), opts, enc, mem, checks, trace,
                                              relations, entryGuards, analysis->transition.get(),
                                              byteBase)) {
    consumeError(std::move(e));
    return false;
  }
  if (relations.size() != 1)
    return false;
  auto &tr = relations.front();
  EntrySigns(analysis->dt, total).constrain(target, tr, enc, prefix);
  auto &t = enc.terms();
  SmallVector<encode::Term> pre, post;
  auto observe = [&](encode::Term x, encode::Term y) {
    if (x == y)
      return;
    if (x.isBool()) {
      x = t.ite(x, t.bv(1, 1), t.bv(0, 1));
      y = t.ite(y, t.bv(1, 1), t.bv(0, 1));
    }
    pre.push_back(x);
    post.push_back(y);
  };
  unsigned index = 0;
  for (PHINode &phi : loop->getHeader()->phis()) {
    auto x = tr.pre[index], y = tr.post[index];
    if (phi.getType()->isPointerTy()) {
      auto distance = [&](encode::Term p) {
        return t.sub(t.zext(mem.size(mem.object(p)), 1), t.zext(mem.offset(p), 1));
      };
      // A static entry pointer is in its object. This fact survives
      // arbitrary enclosing iterations only if every backedge preserves
      // it. Check preservation, including the original modular GEP; do
      // not infer a valid address from the existence of a dereference.
      auto inside = [&](encode::Term p) {
        return t.ule(mem.offset(p), mem.size(mem.object(p)));
      };
      bool anchored = true;
      for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i) {
        if (loop->contains(phi.getIncomingBlock(i)))
          continue;
        auto *v = phi.getIncomingValue(i);
        if (!isa<AllocaInst, GlobalVariable>(v)) {
          anchored = false;
          break;
        }
      }
      if (anchored) {
        auto valid = t.land(tr.next, inside(x));
        std::vector<APInt> unused;
        if (unsatisfiable(t.land(valid, t.lnot(inside(y))), {}, unused))
          tr.next = valid;
      }
      observe(distance(x), distance(y));
    } else {
      observe(x, y);
    }
    ++index;
  }
  for (; index < tr.pre.size(); ++index)
    observe(tr.pre[index], tr.post[index]);
  // A single alias can undo all memory progress. Check that obstruction
  // before synthesising over the independent symbolic indices.
  return synthesise(t, tr.next, pre, post, unsatisfiable, byteBase != nullptr);
}
} // namespace vereda::walker
