// Stage walker: audited exact scalar transition-system extraction.
#include "walker/walker.h"
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <set>

using namespace llvm;
namespace vereda::walker {
bool scalarSystem(Function &entry, encode::Encoder &enc, memory::Memory &mem,
                  ScalarSystem &out, checks::Checks *properties) {
  DominatorTree dt(entry);
  LoopInfo li(dt);
  if (entry.getName() != "main" || li.getTopLevelLoops().size() != 1 ||
      !(*li.begin())->isInnermost())
    return false;
  Loop *loop = *li.begin();
  BasicBlock *header = loop->getHeader();
  // All cross-iteration information must be in integer header phis.
  // Invariant prefix values require extra persistent state; refuse them.
  std::set<Function *> active, audited;
  auto audit = [&](auto &&self, Function &fn) -> bool {
    if (audited.contains(&fn))
      return true;
    if (!active.insert(&fn).second)
      return false;
    DominatorTree fnDT(fn);
    LoopInfo fnLI(fnDT);
    if (&fn != &entry && !fnLI.empty())
      return false;
    for (Instruction &i : instructions(fn)) {
      if (!i.getType()->isVoidTy() && !i.getType()->isIntegerTy())
        return false;
      if (auto *cmp = dyn_cast<ICmpInst>(&i);
          cmp && !cmp->getOperand(0)->getType()->isIntegerTy())
        return false;
      for (Value *v : i.operands()) {
        if (!isa<Instruction, ConstantInt, BasicBlock, Function>(v) &&
            !(&fn != &entry && isa<Argument>(v) && v->getType()->isIntegerTy()))
          return false;
        if (auto *def = dyn_cast<Instruction>(v))
          if (&fn == &entry && dt.dominates(header, i.getParent()) &&
              !dt.dominates(header, def->getParent())) {
            auto *phi = dyn_cast<PHINode>(&i);
            if (!phi || phi->getParent() != header)
              return false;
            for (unsigned incoming = 0; incoming < phi->getNumIncomingValues();
                 ++incoming)
              if (phi->getIncomingValue(incoming) == def &&
                  loop->contains(phi->getIncomingBlock(incoming)))
                return false;
          }
      }
      switch (i.getOpcode()) {
      case Instruction::PHI:
      case Instruction::Add:
      case Instruction::Sub:
      case Instruction::Mul:
      case Instruction::And:
      case Instruction::Or:
      case Instruction::Xor:
      case Instruction::Select:
      case Instruction::Trunc:
      case Instruction::ZExt:
      case Instruction::SExt:
      case Instruction::ICmp:
      case Instruction::CondBr:
      case Instruction::UncondBr:
      case Instruction::Ret:
      case Instruction::Unreachable:
        break;
      case Instruction::Shl:
      case Instruction::LShr:
      case Instruction::AShr: {
        auto *n = dyn_cast<ConstantInt>(i.getOperand(1));
        if (!n || !n->getValue().ult(i.getType()->getIntegerBitWidth()))
          return false;
        break;
      }
      case Instruction::Call: {
        auto &call = cast<CallInst>(i);
        Function *f = call.getCalledFunction();
        if (!f || call.hasOperandBundles() ||
            call.getCallingConv() != CallingConv::C)
          return false;
        StringRef name = f->getName();
        if (name == "reach_error" && call.arg_empty() &&
            call.getType()->isVoidTy())
          break;
        // Old-style C declarations such as nondet_uint() are variadic in
        // LLVM. A zero-argument verifier input still has exact semantics.
        if (f->isDeclaration() && name.starts_with("__VERIFIER_nondet_") &&
            call.arg_empty() && f->arg_empty() &&
            call.getType()->isIntegerTy() &&
            f->getReturnType() == call.getType())
          break;
        if (f->isVarArg() || call.getFunctionType() != f->getFunctionType())
          return false;
        if (!f->isDeclaration()) {
          if (!self(self, *f))
            return false;
          break;
        }
        if (name == "abort" && call.arg_empty() && call.getType()->isVoidTy())
          break;
        if (name == "__VERIFIER_assume" && call.arg_size() == 1 &&
            call.getArgOperand(0)->getType()->isIntegerTy() &&
            call.getType()->isVoidTy())
          break;
        return false;
      }
      default:
        return false;
      }
    }
    active.erase(&fn);
    audited.insert(&fn);
    return true;
  };
  if (!audit(audit, entry))
    return false;
  Options opts;
  opts.scalarSystem = true;
  opts.property = Property::UnreachCall;
  opts.pointerCheck = false;
  opts.summarise = false;
  opts.showIterations = false;
  checks::Checks checks;
  Trace trace;
  std::vector<Transition> relations;
  auto &t = enc.terms();
  auto epoch = t.constraintsEpoch();
  if (Error e = transitions(entry, *header, opts, enc, mem, checks, trace,
                            relations)) {
    consumeError(std::move(e));
    return false;
  }
  // No hidden solver assumptions are part of this interface.
  if (relations.size() != 1 || t.constraintsEpoch() != epoch)
    return false;
  auto &tr = relations.front();
  if (!tr.initial || tr.pre.empty() || tr.pre.size() != tr.post.size())
    return false;
  auto bad = t.boolean(false);
  auto bypass = t.boolean(false);
  for (const auto &check : checks) {
    if (check.isUnwinding())
      return false;
    // A check may join paths through the header with paths bypassing it.
    // Project its path marker, rather than classifying by visitation order.
    bypass = t.lor(bypass,
                   t.substitute(check.violated, tr.entered, t.boolean(false)));
    bad = t.lor(bad, t.substitute(check.violated, tr.entered, t.boolean(true)));
  }
  auto next = t.substitute(tr.next, tr.entered, t.boolean(true));
  auto post = tr.post;
  for (auto &value : post)
    value = t.substitute(value, tr.entered, t.boolean(true));
  out = {tr.pre, std::move(post), tr.initial, next, bad, bypass};
  if (properties)
    *properties = std::move(checks);
  return true;
}
} // namespace vereda::walker
