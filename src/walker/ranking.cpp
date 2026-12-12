#include "walker/ranking.h"
#include "ir/callee.h"
#include "analysis/loops.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <algorithm>
#include <optional>
#include <limits>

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
      bool swapped = cmp->getOperand(1) == v;
      auto *c = dyn_cast<ConstantInt>(cmp->getOperand(swapped ? 0 : 1));
      if (!c)
        continue;
      auto pred = swapped ? cmp->getSwappedPredicate() : cmp->getPredicate();
      for (User *test : cmp->users()) {
        auto *br = dyn_cast<CondBrInst>(test);
        if (!br || br->getSuccessor(0) == br->getSuccessor(1))
          continue;
        for (unsigned edge : {0u, 1u}) {
          auto *dest = br->getSuccessor(edge);
          if ((br->getParent() == block && dest == to) ||
              dt.dominates(BasicBlockEdge(br->getParent(), dest), block))
            mask &= classify(ConstantRange::makeExactICmpRegion(
                edge ? CmpInst::getInversePredicate(pred) : pred, c->getValue()));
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
    if (auto *s = dyn_cast<SelectInst>(inst))
      return possible(s->getTrueValue()) | possible(s->getFalseValue());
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
} // namespace

bool ranking(Loop &target, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             function_ref<bool(encode::Term, ArrayRef<encode::Term>, std::vector<APInt> &)>
                 unsatisfiable, RankingAnalysis *analysis) {
  Function &entry = *target.getHeader()->getParent();
  // In particular, exclude main(argc, argv): the ordinary walker models
  // argc >= 1, whereas C also permits argc == 0. This new proof must not
  // turn that environment convention into a termination invariant.
  for (const Argument &arg : entry.args())
    if (!arg.getType()->isIntegerTy())
      return false;
  // The transition walker truncates an inner loop while recording an
  // outer iteration. That is not its complete effect, so refuse outer ranks.
  if (!target.getSubLoops().empty())
    return false;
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
  if (!all_of(loop->blocks(), [&](BasicBlock *b) { return all_of(*b, total); }))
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
  auto &loops = analysis->loops;
  DenseMap<const Value *, unsigned> phiIndex;
  std::vector<unsigned> candidates;
  std::vector<unsigned> otherPhis;
  unsigned index = 0;
  for (PHINode &phi : loop->getHeader()->phis()) {
    if (phi.getType()->isIntegerTy() && !phi.getType()->isIntegerTy(1)) {
      phiIndex[&phi] = index;
      auto *ar = dyn_cast<SCEVAddRecExpr>(loops.scev().getSCEV(&phi));
      if (ar && ar->getLoop()->getHeader() == loop->getHeader() && ar->isAffine())
        candidates.push_back(index);
      else
        otherPhis.push_back(index);
    }
    ++index;
  }
  candidates.insert(candidates.end(), otherPhis.begin(), otherPhis.end());
  if (candidates.empty())
    return false;
  struct Weighted {
    unsigned a, b;
    APInt coefficient;
    bool subtract;
  };
  std::vector<Weighted> weighted;
  auto propose = [&](Value *scaled, Value *other, bool subtract) {
    auto *mul = dyn_cast<BinaryOperator>(scaled);
    if (!mul || mul->getOpcode() != Instruction::Mul)
      return;
    auto *coefficient = dyn_cast<ConstantInt>(mul->getOperand(1));
    Value *value = mul->getOperand(0);
    if (!coefficient) {
      coefficient = dyn_cast<ConstantInt>(mul->getOperand(0));
      value = mul->getOperand(1);
    }
    if (!coefficient || !coefficient->getValue().isStrictlyPositive() ||
        coefficient->isOne())
      return;
    auto a = phiIndex.find(value), b = phiIndex.find(other);
    if (a == phiIndex.end() || b == phiIndex.end() || a->second == b->second)
      return;
    if (!any_of(weighted, [&](const Weighted &w) {
          return w.a == a->second && w.b == b->second && w.subtract == subtract &&
                 w.coefficient == coefficient->getValue();
        }))
      weighted.push_back({a->second, b->second, coefficient->getValue(), subtract});
  };
  // Discover weights from existing exit comparisons, rather than multiplying
  // the old candidate grid by a coefficient set. Other affine shapes wait.
  for (BasicBlock *block : loop->blocks()) {
    auto *branch = dyn_cast<CondBrInst>(block->getTerminator());
    if (!branch || loop->contains(branch->getSuccessor(0)) ==
                       loop->contains(branch->getSuccessor(1)))
      continue;
    auto *cmp = dyn_cast<ICmpInst>(branch->getCondition());
    if (!cmp)
      continue;
    for (Value *operand : cmp->operands())
      if (auto *sum = dyn_cast<BinaryOperator>(operand);
          sum && (sum->getOpcode() == Instruction::Add ||
                  sum->getOpcode() == Instruction::Sub)) {
        bool subtract = sum->getOpcode() == Instruction::Sub;
        propose(sum->getOperand(0), sum->getOperand(1), subtract);
        // Reversing subtraction negates the rank; both directions are tried.
        propose(sum->getOperand(1), sum->getOperand(0), subtract);
      }
  }
  checks::Checks checks;
  Trace trace;
  std::vector<Transition> relations;
  Options opts = options;
  opts.property = Property::Termination;
  opts.unwind = 1;
  opts.showIterations = false;
  opts.summarise = false;
  // When this is the function's only loop and the whole function is total
  // integer code, every entry starts from arbitrary arguments, so the facts
  // its prefix establishes hold on each entry and may support the rank.
  if (!analysis->totalFunction)
    analysis->totalFunction = all_of(instructions(entry), total);
  bool totalFunction = *analysis->totalFunction;
  bool prefix = li.getTopLevelLoops().size() == 1 &&
                li.getTopLevelLoops().front()->getHeader() == loop->getHeader() && totalFunction;
  bool entryGuards = !loop->getParentLoop() && totalFunction;
  if (Error e = prefix ? transitions(entry, *loop->getHeader(), opts, enc, mem, checks, trace,
                                    relations, analysis->transition.get())
                       : scalarLoopTransition(*loop->getHeader(), opts, enc, mem, checks, trace,
                                              relations, entryGuards, analysis->transition.get())) {
    consumeError(std::move(e));
    return false;
  }
  if (relations.size() != 1)
    return false;
  auto &tr = relations.front();
  EntrySigns(analysis->dt, total).constrain(target, tr, enc, prefix);
  auto &t = enc.terms();
  // The transitions that refuted earlier candidates: the values of every
  // pre term, then of every post term. One that also fails a later candidate
  // is a model of that candidate's query, so the solver is not asked. This
  // only rejects; a candidate is still accepted by an unsatisfiable query.
  std::vector<encode::Term> states = tr.pre;
  states.insert(states.end(), tr.post.begin(), tr.post.end());
  std::vector<std::vector<APInt>> refuting;
  // Signed and unsigned interpretations each have a finite lower bound.
  // Strict descent on integer-valued ranks is descent by at least one.
  // Extend BEFORE combining: the C updates retain their original modular
  // arithmetic, while the ranking expression itself must never wrap.
  auto proves = [&](unsigned a, std::optional<unsigned> b, bool signedValues,
                    bool subtract, bool increasing, const APInt *coefficient = nullptr) {
    unsigned width = tr.pre[a].width();
    if (b)
      width = std::max(width, tr.pre[*b].width());
    unsigned extra = 2; // preserve the old sum/difference widths
    if (coefficient) {
      unsigned bits = coefficient->getActiveBits();
      if (bits > std::numeric_limits<unsigned>::max() - 2)
        return false;
      extra = bits + 2; // product, other phi, and signed headroom
    }
    if (width > std::numeric_limits<unsigned>::max() - extra)
      return false;
    width += extra;
    auto rank = [&](const APInt *state) {
      auto extend = [&](unsigned i) {
        return signedValues ? state[i].sext(width) : state[i].zext(width);
      };
      APInt x = extend(a);
      if (coefficient)
        x *= coefficient->zextOrTrunc(width);
      return !b ? x : subtract ? x - extend(*b) : x + extend(*b);
    };
    for (const std::vector<APInt> &model : refuting) {
      APInt before = rank(model.data()), after = rank(model.data() + tr.pre.size());
      if (!(increasing ? before.slt(after) : after.slt(before)))
        return false;
    }
    auto extend = [&](encode::Term v) {
      return signedValues ? t.sext(v, width - v.width()) : t.zext(v, width - v.width());
    };
    auto before = extend(tr.pre[a]), after = extend(tr.post[a]);
    if (coefficient) {
      auto k = t.bv(coefficient->zextOrTrunc(width));
      before = t.mul(before, k);
      after = t.mul(after, k);
    }
    if (b) {
      auto x = extend(tr.pre[*b]), y = extend(tr.post[*b]);
      before = subtract ? t.sub(before, x) : t.add(before, x);
      after = subtract ? t.sub(after, y) : t.add(after, y);
    }
    auto decreases = increasing ? t.slt(before, after) : t.slt(after, before);
    std::vector<APInt> model;
    if (unsatisfiable(t.land(tr.next, t.lnot(decreases)), states, model))
      return true;
    if (!model.empty())
      refuting.push_back(std::move(model));
    return false;
  };
  // The finite candidate family is every signed/unsigned integer header
  // phi (SCEV affine recurrences first), its negative, and every sum or
  // difference of two phis.
  // Candidate discovery is incomplete; acceptance is an exact BV query.
  for (bool signedValues : {true, false})
    for (bool increasing : {false, true})
      for (unsigned a : candidates) {
        if (proves(a, std::nullopt, signedValues, false, increasing))
          return true;
        for (unsigned b : candidates)
          if (b > a)
            for (bool subtract : {false, true})
              if (proves(a, b, signedValues, subtract, increasing))
                return true;
      }
  for (const Weighted &w : weighted)
    for (bool signedValues : {true, false})
      for (bool increasing : {false, true})
        if (proves(w.a, w.b, signedValues, w.subtract, increasing, &w.coefficient))
          return true;
  return false;
}
} // namespace vereda::walker
