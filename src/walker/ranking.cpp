#include "walker/ranking.h"
#include "ir/callee.h"
#include "analysis/loops.h"
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <algorithm>
#include <optional>

using namespace llvm;
namespace vereda::walker {

bool ranking(Loop &target, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             function_ref<bool(encode::Term, ArrayRef<encode::Term>, std::vector<APInt> &)>
                 unsatisfiable) {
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
  DominatorTree dt(entry);
  LoopInfo li(dt);
  TargetLibraryInfoImpl tli(entry.getParent()->getTargetTriple());
  analysis::Loops loops(entry, dt, li, tli, {}, false);
  std::vector<unsigned> candidates;
  std::vector<unsigned> otherPhis;
  unsigned index = 0;
  for (PHINode &phi : loop->getHeader()->phis()) {
    if (phi.getType()->isIntegerTy() && !phi.getType()->isIntegerTy(1)) {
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
  bool totalFunction = all_of(instructions(entry), total);
  bool prefix = li.getTopLevelLoops().size() == 1 &&
                li.getTopLevelLoops().front()->getHeader() == loop->getHeader() && totalFunction;
  bool entryGuards = !loop->getParentLoop() && totalFunction;
  if (Error e = prefix ? transitions(entry, *loop->getHeader(), opts, enc, mem, checks, trace, relations)
                       : scalarLoopTransition(*loop->getHeader(), opts, enc, mem, checks, trace,
                                              relations, entryGuards)) {
    consumeError(std::move(e));
    return false;
  }
  if (relations.size() != 1)
    return false;
  auto &tr = relations.front();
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
                    bool subtract, bool increasing) {
    unsigned width = tr.pre[a].width();
    if (b)
      width = std::max(width, tr.pre[*b].width());
    width += 2; // room for either sum or difference, including negation
    auto rank = [&](const APInt *state) {
      auto extend = [&](unsigned i) {
        return signedValues ? state[i].sext(width) : state[i].zext(width);
      };
      return !b ? extend(a) : subtract ? extend(a) - extend(*b) : extend(a) + extend(*b);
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
  return false;
}
} // namespace vereda::walker
