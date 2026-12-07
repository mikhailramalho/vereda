#include "walker/ranking.h"
#include "analysis/loops.h"
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <algorithm>
#include <iterator>
#include <optional>

using namespace llvm;
namespace vereda::walker {

bool ranking(Function &entry, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             function_ref<bool(encode::Term)> unsatisfiable) {
  // In particular, exclude main(argc, argv): the ordinary walker models
  // argc >= 1, whereas C also permits argc == 0. This new proof must not
  // turn that environment convention into a termination invariant.
  for (const Argument &arg : entry.args())
    if (!arg.getType()->isIntegerTy())
      return false;
  DominatorTree dt(entry);
  LoopInfo li(dt);
  // With another loop, a bounded prefix could omit later entries. With an
  // outer loop, invariant values could change on reentry. Do not use such a
  // prefix as an invariant until those loops have their own proofs.
  if (std::distance(li.begin(), li.end()) != 1 || !(*li.begin())->getSubLoops().empty())
    return false;
  Loop *loop = *li.begin();
  // Keep this first client independent of memory invariants and callbacks.
  // The caller has already audited unseen control flow with termination().
  for (Instruction &inst : instructions(entry)) {
    if (!inst.getType()->isVoidTy() && !inst.getType()->isIntegerTy())
      return false;
    if (auto *call = dyn_cast<CallBase>(&inst)) {
      Function *f = call->getCalledFunction();
      if (!f || !f->isDeclaration() ||
          !(f->getName().starts_with("__VERIFIER_nondet_") ||
            f->getName() == "__VERIFIER_assume" || isa<DbgInfoIntrinsic>(call)))
        return false;
    }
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
  }
  TargetLibraryInfoImpl tli(entry.getParent()->getTargetTriple());
  analysis::Loops loops(entry, dt, li, tli, {}, false);
  std::vector<unsigned> candidates;
  std::vector<unsigned> otherPhis;
  unsigned index = 0;
  for (PHINode &phi : loop->getHeader()->phis()) {
    if (phi.getType()->isIntegerTy() && !phi.getType()->isIntegerTy(1)) {
      auto *ar = dyn_cast<SCEVAddRecExpr>(loops.scev().getSCEV(&phi));
      if (ar && ar->getLoop() == loop && ar->isAffine())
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
  if (Error e = transitions(entry, *loop->getHeader(), opts, enc, mem, checks, trace, relations)) {
    consumeError(std::move(e));
    return false;
  }
  if (relations.size() != 1)
    return false;
  auto &tr = relations.front();
  auto &t = enc.terms();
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
    return unsatisfiable(t.land(tr.next, t.lnot(decreases)));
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
