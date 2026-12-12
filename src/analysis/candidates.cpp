#include "analysis/candidates.h"
#include "ir/callee.h"
#include "analysis/differences.h"
#include "analysis/intervals.h"
#include "analysis/path_equalities.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <set>

using namespace llvm;

namespace vereda::analysis {

static std::vector<Candidate> comparisonRanges(Loop &loop, bool variableBoundsOnly) {
  const BasicBlock &selected = *loop.getHeader();
  std::vector<Candidate> out;
  for (BasicBlock *block : loop.blocks())
    for (Instruction &inst : *block) {
      auto *cmp = dyn_cast<ICmpInst>(&inst);
      if (!cmp || !cmp->isSigned() || !cmp->getOperand(0)->getType()->isIntegerTy())
        continue;
      Value *value = cmp->getOperand(0), *base = cmp->getOperand(1);
      auto predicate = cmp->getPredicate();
      auto atHeader = [&](Value *v) {
        auto *phi = dyn_cast<PHINode>(v);
        return phi && phi->getParent() == &selected;
      };
      if (!atHeader(value)) {
        std::swap(value, base);
        predicate = ICmpInst::getSwappedPredicate(predicate);
      }
      if (!atHeader(value) || !loop.isLoopInvariant(base) ||
          (variableBoundsOnly && isa<ConstantInt>(base)))
        continue;
      unsigned width = value->getType()->getIntegerBitWidth();
      APInt one(width, 1), right(width, 0);
      Candidate c{&selected, {{value, one}}, {}};
      if (auto *constant = dyn_cast<ConstantInt>(base))
        right = constant->getValue();
      else
        c.terms.push_back({base, -one});
      // A signed difference can wrap, so a variable comparison is only a
      // proposal. Entry and preservation must establish the modular range.
      for (auto pred : {predicate, ICmpInst::getInversePredicate(predicate)}) {
        c.allowed = {ConstantRange::makeExactICmpRegion(pred, right)};
        if (llvm::none_of(out, [&](const Candidate &old) {
              return old.terms == c.terms && old.allowed == c.allowed;
            }))
          out.push_back(c);
      }
    }
  // The predicate and its inverse are distinct claims even though they were
  // built by changing the same Candidate. Copies retained between steps keep
  // their ids; proposals in this newly built list each need their own.
  for (Candidate &c : out)
    c.id = nextCandidateId();
  return out;
}

std::vector<Candidate> comparisonCandidates(const BasicBlock &selected) {
  Function &f = *const_cast<Function *>(selected.getParent());
  DominatorTree dt(f);
  LoopInfo li(dt);
  Loop *loop = li.getLoopFor(&selected);
  if (!loop || loop->getHeader() != &selected)
    return {};
  return comparisonRanges(*loop, false);
}

// Follow carried phis through nested exits. Resets on a nested loop's entry
// do not identify its counter with the enclosing carried value. These links
// select proposal operands only; they do not establish an equality.
static std::vector<Candidate> relationalAtHeader(const BasicBlock &selected) {
  Function &f = *const_cast<Function *>(selected.getParent());
  DominatorTree dt(f);
  LoopInfo li(dt);
  Loop *selectedLoop = li.getLoopFor(&selected);
  if (!selectedLoop || selectedLoop->getHeader() != &selected)
    return {};
  std::vector<Candidate> out;
  DenseMap<const Value *, const PHINode *> carried;
  SmallPtrSet<const Value *, 8> ambiguous;
  for (const PHINode &phi : selected.phis()) {
    SmallPtrSet<const Value *, 16> seen;
    SmallVector<const PHINode *, 16> work{&phi};
    while (!work.empty()) {
      const PHINode *p = work.pop_back_val();
      if (!seen.insert(p).second)
        continue;
      auto [it, inserted] = carried.try_emplace(p, &phi);
      if (!inserted && it->second != &phi)
        ambiguous.insert(p);
      Loop *owner = li.getLoopFor(p->getParent());
      bool header = owner && owner->getHeader() == p->getParent();
      for (unsigned i = 0; i < p->getNumIncomingValues(); ++i) {
        if (header && !owner->contains(p->getIncomingBlock(i)))
          continue;
        if (auto *next = dyn_cast<PHINode>(p->getIncomingValue(i));
            next && selectedLoop->contains(next->getParent()))
          work.push_back(next);
      }
    }
  }
  auto unitIncrement = [](const PHINode &phi, const Loop &loop) {
    bool back = false;
    for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i) {
      if (!loop.contains(phi.getIncomingBlock(i)))
        continue;
      auto *add = dyn_cast<BinaryOperator>(phi.getIncomingValue(i));
      if (!add || add->getOpcode() != Instruction::Add)
        return false;
      auto *constant = dyn_cast<ConstantInt>(add->getOperand(1));
      if (!constant || !constant->isOne() || add->getOperand(0) != &phi)
        return false;
      back = true;
    }
    return back;
  };
  auto propose = [&](Value *left, Value *right, ICmpInst::Predicate predicate) {
    unsigned width = left->getType()->getIntegerBitWidth();
    Candidate c{&selected, {}, {}};
    APInt offset(width, 0), one(width, 1);
    auto expand = [&](auto &&self, const Value *v, APInt scale) -> bool {
      if (!v->getType()->isIntegerTy(width))
        return false;
      if (auto *constant = dyn_cast<ConstantInt>(v)) {
        offset += scale * constant->getValue();
        return true;
      }
      if (auto *op = dyn_cast<BinaryOperator>(v)) {
        if (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub)
          return self(self, op->getOperand(0), scale) &&
                 self(self, op->getOperand(1), op->getOpcode() == Instruction::Sub ? -scale : scale);
        if (op->getOpcode() == Instruction::Mul || op->getOpcode() == Instruction::Shl)
          if (auto *constant = dyn_cast<ConstantInt>(op->getOperand(1))) {
            APInt factor = constant->getValue();
            if (op->getOpcode() == Instruction::Shl) {
              if (factor.uge(width))
                return false;
              factor = one.shl(factor.getZExtValue());
            }
            return self(self, op->getOperand(0), scale * factor);
          }
      }
      if (auto *inst = dyn_cast<Instruction>(v)) {
        bool available = (inst->getParent() == &selected && isa<PHINode>(inst)) ||
                         (inst->getParent() != &selected && dt.dominates(inst->getParent(), &selected));
        if (!available) {
          auto it = carried.find(v);
          if (it == carried.end() || ambiguous.contains(v))
            return false;
          v = it->second;
        }
      } else if (!isa<Argument>(v))
        return false;
      auto it = llvm::find_if(c.terms, [&](const auto &term) { return term.first == v; });
      if (it == c.terms.end())
        c.terms.push_back({v, scale});
      else
        it->second += scale;
      return true;
    };
    if (!expand(expand, left, one) || !expand(expand, right, -one))
      return;
    llvm::erase_if(c.terms, [](const auto &term) { return term.second.isZero(); });
    if (!llvm::any_of(c.terms, [&](const auto &term) {
          auto *phi = dyn_cast<PHINode>(term.first);
          return phi && phi->getParent() == &selected;
        }))
      return;
    c.allowed = {ConstantRange::makeExactICmpRegion(predicate, -offset)};
    if (llvm::none_of(out, [&](const Candidate &old) {
          return old.terms == c.terms && old.allowed == c.allowed;
        }))
      out.push_back(std::move(c));
  };
  // Initial values of enclosing counters supply constant lower-bound
  // proposals for derived starts such as j = 2*i and k = j. Modular
  // differences alone admit negative aliases and cannot express signed order.
  SmallPtrSet<const Value *, 16> visiting;
  auto initial = [&](auto &&self, Value *value) -> ConstantInt * {
    if (auto *constant = dyn_cast<ConstantInt>(value))
      return constant;
    if (!visiting.insert(value).second)
      return nullptr;
    ConstantInt *result = nullptr;
    if (auto *phi = dyn_cast<PHINode>(value)) {
      Loop *owner = li.getLoopFor(phi->getParent());
      if (owner && owner->getHeader() == phi->getParent())
        if (BasicBlock *preheader = owner->getLoopPreheader())
          result = self(self, phi->getIncomingValueForBlock(preheader));
    } else if (auto *op = dyn_cast<BinaryOperator>(value)) {
      if (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub ||
          op->getOpcode() == Instruction::Mul || op->getOpcode() == Instruction::Shl) {
        ConstantInt *left = self(self, op->getOperand(0));
        ConstantInt *right = self(self, op->getOperand(1));
        if (left && right)
          result = dyn_cast_or_null<ConstantInt>(ConstantExpr::get(op->getOpcode(), left, right));
      }
    }
    visiting.erase(value);
    return result;
  };
  for (BasicBlock *block : selectedLoop->blocks()) {
    Loop *owner = li.getLoopFor(block);
    if (owner && owner->getHeader() == block)
      for (PHINode &phi : block->phis()) {
        if (!phi.getType()->isIntegerTy() || !unitIncrement(phi, *owner))
          continue;
        for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i)
          if (!owner->contains(phi.getIncomingBlock(i)))
            propose(&phi, phi.getIncomingValue(i), ICmpInst::ICMP_SGE);
        if (ConstantInt *start = initial(initial, &phi))
          propose(&phi, start, ICmpInst::ICMP_SGE);
      }
    for (Instruction &inst : *block) {
      auto *cmp = dyn_cast<ICmpInst>(&inst);
      if (!cmp || !cmp->isSigned())
        continue;
      propose(cmp->getOperand(0), cmp->getOperand(1), cmp->getPredicate());
      propose(cmp->getOperand(0), cmp->getOperand(1), ICmpInst::getInversePredicate(cmp->getPredicate()));
      // A unit increment approaching a strict upper exit bound suggests an
      // inclusive header bound and an exact exit value at enclosing headers.
      // Wrapping and resets can invalidate either; both remain checked claims.
      auto *branch = dyn_cast<CondBrInst>(block->getTerminator());
      if (!owner || !branch || branch->getCondition() != cmp ||
          owner->contains(branch->getSuccessor(0)) == owner->contains(branch->getSuccessor(1)))
        continue;
      Value *value = cmp->getOperand(0), *limit = cmp->getOperand(1);
      auto predicate = cmp->getPredicate();
      if (!isa<PHINode>(value)) {
        std::swap(value, limit);
        predicate = ICmpInst::getSwappedPredicate(predicate);
      }
      auto *phi = dyn_cast<PHINode>(value);
      if (!phi || phi->getParent() != owner->getHeader() || !unitIncrement(*phi, *owner) ||
          !owner->isLoopInvariant(limit))
        continue;
      if (!owner->contains(branch->getSuccessor(0)))
        predicate = ICmpInst::getInversePredicate(predicate);
      if (predicate == ICmpInst::ICMP_SLT) {
        propose(value, limit, ICmpInst::ICMP_SLE);
        if (owner != selectedLoop)
          propose(value, limit, ICmpInst::ICMP_EQ);
      }
    }
  }
  return out;
}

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

std::vector<Candidate> relationalCandidates(const BasicBlock &selected) {
  Function &f = *const_cast<Function *>(selected.getParent());
  DominatorTree dt(f);
  LoopInfo li(dt);
  std::vector<Candidate> out;
  for (Loop *loop = li.getLoopFor(&selected); loop; loop = loop->getParentLoop())
    for (auto &candidate : relationalAtHeader(*loop->getHeader()))
      out.push_back(std::move(candidate));
  return out;
}

// Use only explicit comparisons on edges leading to the value's use. In
// particular, do not infer a divisor range from the division being defined.
static ConstantRange guardedRange(Value *v, BasicBlock *at, BasicBlock *next,
                                  DominatorTree &dt) {
  if (auto *constant = dyn_cast<ConstantInt>(v))
    return ConstantRange(constant->getValue());
  auto range = ConstantRange::getFull(v->getType()->getIntegerBitWidth());
  for (auto *node = dt.getNode(at); node; node = node->getIDom(), next = nullptr) {
    auto *block = node->getBlock();
    if (auto *def = dyn_cast<Instruction>(v); def && !dt.dominates(def->getParent(), block))
      break;
    auto *branch = dyn_cast<CondBrInst>(block->getTerminator());
    if (!branch || branch->getSuccessor(0) == branch->getSuccessor(1))
      continue;
    auto *cmp = dyn_cast<ICmpInst>(branch->getCondition());
    if (!cmp || cmp->getOperand(0) != v)
      continue;
    auto *bound = dyn_cast<ConstantInt>(cmp->getOperand(1));
    if (!bound)
      continue;
    for (unsigned i : {0u, 1u}) {
      auto *succ = branch->getSuccessor(i);
      if (next ? next == succ : dt.dominates(BasicBlockEdge(block, succ), at)) {
        auto pred = i ? cmp->getInversePredicate() : cmp->getPredicate();
        range = range.intersectWith(ConstantRange::makeExactICmpRegion(pred, bound->getValue()));
      }
    }
  }
  return range;
}

// Follow the acyclic arithmetic that scales a length. At a phi, join
// incoming edge ranges without following recurrences through the back edge.
static ConstantRange divisorRange(Value *v, Instruction &use, DominatorTree &dt) {
  auto range = guardedRange(v, use.getParent(), nullptr, dt);
  if (auto *phi = dyn_cast<PHINode>(v)) {
    auto incoming = ConstantRange::getEmpty(range.getBitWidth());
    for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
      incoming = incoming.unionWith(guardedRange(phi->getIncomingValue(i),
                    phi->getIncomingBlock(i), phi->getParent(), dt));
    return range.intersectWith(incoming);
  }
  if (auto *ext = dyn_cast<ZExtInst>(v))
    return range.intersectWith(divisorRange(ext->getOperand(0), *ext, dt)
                               .zeroExtend(range.getBitWidth()));
  if (auto *shift = dyn_cast<BinaryOperator>(v); shift && shift->getOpcode() == Instruction::Shl)
    if (auto *k = dyn_cast<ConstantInt>(shift->getOperand(1)); k && k->getValue().ult(range.getBitWidth()))
      return range.intersectWith(divisorRange(shift->getOperand(0), *shift, dt)
                                 .shl(ConstantRange(k->getValue())));
  return range;
}

static void quotientProductCandidates(Function &f, std::vector<Candidate> &out) {
  if (none_of(instructions(f), [](const auto &i) { return i.getOpcode() == Instruction::UDiv; }))
    return;
  DominatorTree dt(f);
  SmallPtrSet<Value *, 4> lengths;
  for (Instruction &i : instructions(f)) {
    unsigned op = i.getOpcode();
    bool sign = op == Instruction::SDiv || op == Instruction::SRem;
    // Only reachable code: there an instruction cannot use itself, so the
    // walks over zext and shl below end.
    if ((!sign && op != Instruction::UDiv && op != Instruction::URem) ||
        !dt.isReachableFromEntry(i.getParent()))
      continue;
    Value *v = i.getOperand(1);
    if (!v->getType()->isIntegerTy())
      return;
    auto range = divisorRange(v, i, dt);
    if (range.isEmptySet() || range.contains(APInt(range.getBitWidth(), 0)) ||
        (sign && range.contains(APInt::getAllOnes(range.getBitWidth()))))
      return;
    if (op == Instruction::UDiv) {
      while (true) {
        lengths.insert(v);
        if (auto *ext = dyn_cast<ZExtInst>(v))
          v = ext->getOperand(0);
        else if (auto *shift = dyn_cast<BinaryOperator>(v);
                 shift && shift->getOpcode() == Instruction::Shl && isa<ConstantInt>(shift->getOperand(1)))
          v = shift->getOperand(0);
        else
          break;
      }
    }
  }
  LoopInfo loops(dt);
  for (Instruction &i : instructions(f)) {
    auto *mul = dyn_cast<IntrinsicInst>(&i);
    auto *loop = loops.getLoopFor(i.getParent());
    if (!loop || !mul || mul->getIntrinsicID() != Intrinsic::smul_with_overflow)
      continue;
    Value *x = mul->getArgOperand(0), *y = mul->getArgOperand(1);
    if ((!lengths.contains(x) && !lengths.contains(y)) ||
        !loop->isLoopInvariant(x) || !loop->isLoopInvariant(y))
      continue;
    Candidate c{loop->getHeader(), {}, {}};
    c.positiveProduct = std::make_pair(x, y);
    out.push_back(std::move(c));
  }
}

// Follow exit values through LCSSA, bypass merges and constant offsets to
// phis on entry to a sibling loop. A merge or an offset can invalidate the
// source range, so each receiving phi needs its own checked claim.
static SmallVector<PHINode *> receivingCounters(Value *counter, Value *tested,
                                                  Loop &source, LoopInfo &loops) {
  SmallVector<PHINode *> receivers;
  SmallVector<Value *> work{counter, tested};
  SmallPtrSet<Value *, 16> seen;
  while (!work.empty()) {
    Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    for (Use &use : v->uses()) {
      auto *i = dyn_cast<Instruction>(use.getUser());
      if (!i || source.contains(i))
        continue;
      auto *phi = dyn_cast<PHINode>(i);
      Loop *owner = loops.getLoopFor(i->getParent());
      if (owner != source.getParentLoop()) {
        if (phi && owner && owner->getParentLoop() == source.getParentLoop() &&
            owner->getHeader() == phi->getParent() && !owner->contains(phi->getIncomingBlock(use)) &&
            !llvm::is_contained(receivers, phi))
          receivers.push_back(phi);
        continue;
      }
      if (phi || (i->getOpcode() == Instruction::Add && isa<ConstantInt>(i->getOperand(1))))
        work.push_back(i);
    }
  }
  return receivers;
}

static void sequentialRanges(Loop &loop, LoopInfo &loops, DominatorTree &dt,
                             std::vector<Candidate> &out) {
  BasicBlock *entry = loop.getLoopPreheader();
  if (!entry)
    return;
  SmallVector<BasicBlock *> exits;
  loop.getExitingBlocks(exits);
  for (BasicBlock *exit : exits) {
    auto *branch = dyn_cast<CondBrInst>(exit->getTerminator());
    auto *cmp = branch ? dyn_cast<ICmpInst>(branch->getCondition()) : nullptr;
    if (!cmp)
      continue;
    auto pred = loop.contains(branch->getSuccessor(0)) ? cmp->getPredicate() : cmp->getInversePredicate();
    Value *tested = cmp->getOperand(0), *limit = cmp->getOperand(1);
    if (loop.isLoopInvariant(tested)) {
      std::swap(tested, limit);
      pred = ICmpInst::getSwappedPredicate(pred);
    }
    if (!loop.isLoopInvariant(limit) || (pred != ICmpInst::ICMP_NE && pred != ICmpInst::ICMP_SLT))
      continue;
    Value *counter = tested;
    if (auto *inc = dyn_cast<BinaryOperator>(tested); inc && inc->getOpcode() == Instruction::Add)
      if (auto *stride = dyn_cast<ConstantInt>(inc->getOperand(1)); stride && stride->isOne())
        counter = inc->getOperand(0);
    auto *phi = dyn_cast<PHINode>(counter);
    if (!phi || phi->getParent() != loop.getHeader() || !phi->getType()->isIntegerTy())
      continue;
    auto *start = dyn_cast<ConstantInt>(phi->getIncomingValueForBlock(entry));
    if (!start)
      continue;
    auto receivers = receivingCounters(phi, tested, loop, loops);
    if (receivers.empty())
      continue;
    auto step = constantStep(*phi, loop);
    if (!step || !step->isOne())
      continue;
    APInt one = *step;
    auto propose = [&](PHINode *value, ICmpInst::Predicate upper) {
      BasicBlock *header = value->getParent();
      out.push_back({header, {{value, one}},
                     {ConstantRange::makeExactICmpRegion(ICmpInst::ICMP_SGE, start->getValue())}});
      if (auto *def = dyn_cast<Instruction>(limit); def && !dt.properlyDominates(def->getParent(), header))
        return;
      out.push_back({header, {{value, one}, {limit, -one}},
                     {ConstantRange::makeExactICmpRegion(upper, APInt(one.getBitWidth(), 0))}});
    };
    // A test of the increment can keep the source strictly below the
    // limit. Its exit value, or a later header value, may equal the limit.
    propose(phi, counter == tested ? ICmpInst::ICMP_SLE : ICmpInst::ICMP_SLT);
    for (PHINode *receiver : receivers)
      propose(receiver, ICmpInst::ICMP_SLE);
  }
}

std::vector<Candidate> reachableCandidates(Function &entry, bool additionalRecurrences,
                                           bool quotientProducts,
                                           CandidateCallOptions calls) {
  std::vector<Candidate> out =
      additionalRecurrences ? std::vector<Candidate>{} : intervalCandidates(entry, calls);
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
    if (!additionalRecurrences) {
      if (quotientProducts)
        quotientProductCandidates(*f, out);
      for (auto &c : differenceCandidates(*f))
        out.push_back(std::move(c));
    } else {
      // A property inside the nest may fail in the abstract step before it
      // reaches an inner cut. Propose the enclosing counter comparisons at
      // their own header, where entry and preservation can check them.
      DominatorTree dt(*f);
      LoopInfo loops(dt);
      for (Loop *loop : loops.getLoopsInPreorder())
        if (!loop->getSubLoops().empty())
          for (auto &c : comparisonRanges(*loop, true))
            out.push_back(std::move(c));
      for (Loop *loop : loops.getLoopsInPreorder())
        sequentialRanges(*loop, loops, dt, out);
      for (auto &c : pathEqualityCandidates(*f))
        out.push_back(std::move(c));
    }
    for (auto &c : recurrenceCandidates(*f, additionalRecurrences))
      out.push_back(std::move(c));
    if (!additionalRecurrences)
      for (auto &c : sizeCandidates(*f))
        if (!bounded.contains(c.terms.front().first))
          out.push_back(std::move(c));
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i))
        if (Function *callee = ir::calledFunction(*call))
          work.push_back(callee);
  }
  // Producers can propose the same claim; the step would check it twice. They
  // can also write it in two forms: the differences keep constant starts as
  // terms where the recurrences fold them into the allowed values. So compare
  // candidates with constant terms of the sum's width folded into the allowed
  // values (exact under wrapping, but not under a remainder) and the terms
  // sorted. The first form proposed stays.
  ModuleSlotTracker slots(entry.getParent(), false);
  auto normal = [&](Candidate c) {
    unsigned w = c.allowed.empty() ? 1 : c.allowed.front().getBitWidth();
    if (!c.modulus &&
        all_of(c.allowed, [&](const ConstantRange &r) { return r.getBitWidth() == w; })) {
      APInt offset(w, 0);
      erase_if(c.terms, [&](const auto &term) {
        auto *constant = dyn_cast<ConstantInt>(term.first);
        if (!constant || constant->getBitWidth() != w || term.second.getBitWidth() != w)
          return false;
        offset += term.second * constant->getValue();
        return true;
      });
      for (ConstantRange &r : c.allowed)
        r = r.subtract(offset);
    }
    stable_sort(c.terms, [](const auto &l, const auto &r) { return l.first < r.first; });
    return c.describe(slots);
  };
  std::set<std::pair<const BasicBlock *, std::string>> unique;
  erase_if(out, [&](const Candidate &c) { return !unique.emplace(c.header, normal(c)).second; });
  return out;
}

} // namespace vereda::analysis
