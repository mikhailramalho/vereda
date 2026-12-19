#include "analysis/state_closure.h"
#include "ir/callee.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include <memory>
#include <set>
#include <vector>

using namespace llvm;

namespace vereda::analysis {
namespace {

// Missing register facts stand for all bit patterns. Keep disjuncts separate
// instead of joining each global independently and losing their correlations.
// A nondeterministic input and its copies can travel through several
// locations before a comparison. Keep their modular offsets together.
struct Fact {
  ConstantInt *offset = nullptr;
  CallInst *input = nullptr;
  Fact(ConstantInt *k = nullptr, CallInst *v = nullptr) : offset(k), input(v) {}
  ConstantInt *constant() const { return input ? nullptr : offset; }
  auto operator<=>(const Fact &) const = default;
};
using Values = DenseMap<Value *, Fact>;
struct State {
  Instruction *pc;
  Values globals, locals;
  std::vector<std::pair<CallInst *, Values>> stack;

  Fact read(Value *v) const {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return c;
    return locals.lookup(v);
  }

  void fresh(CallInst *call) {
    // Invalidate copies from a previous invocation before reusing the
    // symbolic name. Otherwise two unrelated inputs could compare equal.
    auto forget = [call](Values &v) {
      for (auto &item : v)
        if (item.second.input == call)
          item.second = {};
    };
    forget(globals);
    forget(locals);
    for (auto &frame : stack)
      forget(frame.second);
    locals[call] = Fact(ConstantInt::get(cast<IntegerType>(call->getType()), 0), call);
  }

  void jump(BasicBlock *to) {
    SmallVector<std::pair<PHINode *, Fact>, 4> incoming;
    for (PHINode &p : to->phis())
      incoming.emplace_back(&p, read(p.getIncomingValueForBlock(pc->getParent())));
    for (auto [p, value] : incoming)
      locals[p] = value;
    pc = &*to->getFirstNonPHIIt();
  }

  // Only refine the actual fresh input on an equality edge. In particular,
  // never refine a global from a comparison of an earlier load of it.
  void refine(Value *v, ConstantInt *c) {
    auto *call = dyn_cast<CallInst>(v);
    if (call && call->getCalledFunction() && call->getCalledFunction()->isDeclaration() &&
        call->getCalledFunction()->getName().starts_with("__VERIFIER_nondet_"))
      locals[v] = c;
  }
};

// The key includes suspended callers, since their saved values and return
// locations affect what happens after a loop exits.
using Key = std::vector<std::pair<Value *, Fact>>;
void append(Key &key, const Values &values) {
  auto start = key.size();
  for (auto [v, c] : values)
    if (c.offset)
      key.emplace_back(v, c);
  llvm::sort(key.begin() + start, key.end());
}

bool scalar(GlobalVariable *g, Type *t) {
  return g && g->hasDefinitiveInitializer() && !g->getAddressSpace() && !g->isThreadLocal() &&
         !g->getName().starts_with("__vereda_") && g->getValueType() == t && t->isIntegerTy() &&
         t->getIntegerBitWidth() % 8 == 0;
}

} // namespace

bool stateClosure(Function &entry) {
  Module &m = *entry.getParent();
  State initial{&entry.getEntryBlock().front(), Values(), Values(), {}};
  unsigned mutableScalars = 0;
  for (auto &g : m.globals())
    if (scalar(&g, g.getValueType())) {
      initial.globals[&g] = dyn_cast<ConstantInt>(g.getInitializer());
      mutableScalars += !g.isConstant();
    }
  // Reserve the extra pass for interacting state variables and fresh inputs.
  if (mutableScalars < 2 || !llvm::any_of(m, [](const Function &f) {
        return f.isDeclaration() && f.getName().starts_with("__VERIFIER_nondet_") &&
               f.arg_empty() && f.getReturnType()->isIntegerTy();
      }))
    return false;

  SmallPtrSet<const BasicBlock *, 8> headers;
  SmallPtrSet<Function *, 8> scanned;
  DenseMap<Function *, std::unique_ptr<DominatorTree>> trees;
  auto scan = [&](Function *f) {
    if (scanned.insert(f).second) {
      SmallVector<std::pair<const BasicBlock *, const BasicBlock *>, 4> edges;
      FindFunctionBackedges(*f, edges);
      for (auto edge : edges)
        headers.insert(edge.second);
    }
  };
  scan(&entry);
  std::set<Key> seen;
  std::vector<State> pending;
  pending.push_back(std::move(initial));
  unsigned steps = 0;
  size_t saved = 0, copied = 0;
  // Charge the whole live stack before forking, including values we
  // currently know nothing about. Large switches can otherwise multiply
  // a large caller state before we even reach a loop header.
  auto affordable = [&](const State &s, size_t copies) {
    size_t size = 1 + s.globals.size() + s.locals.size();
    for (const auto &frame : s.stack)
      size += 1 + frame.second.size();
    copied += copies * size;
    return copied <= 1000000;
  };
  // Every successor is either explored, represented by an identical
  // previously explored header state, or forces fallback to ordinary BMC.
  while (!pending.empty()) {
    State s = std::move(pending.back());
    pending.pop_back();
    while (Instruction *i = s.pc) {
      if (++steps > 50000000 || pending.size() > 2048 || s.stack.size() > 32)
        return false;
      if (headers.contains(i->getParent()) &&
          i->getIterator() == i->getParent()->getFirstNonPHIIt()) {
        // Only arguments, incoming phis and dominating definitions
        // can still be live from the previous iteration.
        auto &dt = trees[i->getFunction()];
        if (!dt)
          dt = std::make_unique<DominatorTree>(*i->getFunction());
        s.locals.remove_if([&](const auto &item) {
          auto *def = dyn_cast<Instruction>(item.first);
          return def && (def->getParent() == i->getParent()
                             ? !isa<PHINode>(def)
                             : !dt->dominates(def->getParent(), i->getParent()));
        });
        Key key;
        append(key, s.globals);
        for (const auto &[caller, values] : s.stack) {
          key.emplace_back(caller, nullptr);
          append(key, values);
        }
        key.emplace_back(i, nullptr);
        append(key, s.locals);
        if (!seen.insert(key).second)
          break;
        saved += key.size();
        if (saved > 500000 || seen.size() > 4096)
          return false;
      }
      if (auto *b = dyn_cast<UncondBrInst>(i)) {
        s.jump(b->getSuccessor(0));
        continue;
      }
      if (auto *b = dyn_cast<CondBrInst>(i)) {
        auto *cond = b->getCondition();
        auto *known = s.read(cond).constant();
        if (!known) {
          if (!affordable(s, 1))
            return false;
          auto &other = pending.emplace_back(s);
          if (auto *cmp = dyn_cast<ICmpInst>(cond);
              cmp && cmp->isEquality() && cmp->getParent() == i->getParent())
            if (auto *c = dyn_cast<ConstantInt>(cmp->getOperand(1)))
              (cmp->getPredicate() == ICmpInst::ICMP_EQ ? s : other).refine(cmp->getOperand(0), c);
          other.jump(b->getSuccessor(1));
        }
        s.jump(b->getSuccessor(known && known->isZero()));
        continue;
      }
      if (auto *sw = dyn_cast<SwitchInst>(i)) {
        auto *v = sw->getCondition();
        if (auto *c = s.read(v).constant())
          s.jump(sw->findCaseValue(c)->getCaseSuccessor());
        else {
          if (sw->getNumCases() > 128 || !affordable(s, sw->getNumCases()))
            return false;
          for (auto item : sw->cases()) {
            auto &other = pending.emplace_back(s);
            other.refine(v, item.getCaseValue());
            other.jump(item.getCaseSuccessor());
          }
          s.jump(sw->getDefaultDest());
        }
        continue;
      }
      if (auto *r = dyn_cast<ReturnInst>(i)) {
        if (s.stack.empty())
          break;
        Fact value = r->getReturnValue() ? s.read(r->getReturnValue()) : Fact{};
        auto [caller, locals] = std::move(s.stack.back());
        s.stack.pop_back();
        s.locals = std::move(locals);
        s.locals[caller] = value;
        s.pc = caller->getNextNode();
        continue;
      }
      if (auto *call = dyn_cast<CallInst>(i)) {
        auto *f = call->getCalledFunction();
        if (!f || call->hasOperandBundles() || ir::libraryName(*f) == "reach_error" ||
            ir::libraryName(*f) == "__vereda_error_label" || f->getName().starts_with("llvm.") ||
            f->getMetadata("vereda.linked.model"))
          return false;
        if (f->isDeclaration()) {
          if ((f->getName() == "exit" && call->arg_size() == 1) ||
              (f->getName() == "abort" && call->arg_empty()))
            break;
          if (!f->getName().starts_with("__VERIFIER_nondet_") || !call->arg_empty() ||
              !call->getType()->isIntegerTy())
            return false;
          s.fresh(call);
        } else {
          // The walker can substitute builtin semantics regardless of
          // whether the input module supplies a definition.
          if (f->getName().starts_with("__VERIFIER_") || f->getName().starts_with("__vereda_") ||
              f->getName().starts_with("__ubsan_") || f->getName().starts_with("pthread_"))
            return false;
          Values args;
          for (Argument &a : f->args())
            args[&a] = s.read(call->getArgOperand(a.getArgNo()));
          s.stack.emplace_back(call, std::move(s.locals));
          s.locals = std::move(args);
          scan(f);
          s.pc = &f->getEntryBlock().front();
          continue;
        }
      } else if (auto *load = dyn_cast<LoadInst>(i)) {
        auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
        if (!load->isSimple() || !scalar(g, load->getType()))
          return false;
        s.locals[i] = s.globals.lookup(g);
      } else if (auto *store = dyn_cast<StoreInst>(i)) {
        auto *g = dyn_cast<GlobalVariable>(store->getPointerOperand());
        auto *v = store->getValueOperand();
        if (!store->isSimple() || !scalar(g, v->getType()))
          return false;
        s.globals[g] = s.read(v);
      } else if (auto *cmp = dyn_cast<ICmpInst>(i)) {
        auto a = s.read(cmp->getOperand(0)), b = s.read(cmp->getOperand(1));
        bool comparable =
            a.offset && b.offset && a.input == b.input && (!a.input || cmp->isEquality());
        s.locals[i] =
            comparable
                ? ConstantInt::getBool(m.getContext(),
                                       ICmpInst::compare(a.offset->getValue(), b.offset->getValue(),
                                                         cmp->getPredicate()))
                : nullptr;
      } else if (isa<BinaryOperator, CastInst, SelectInst>(i) && i->getType()->isIntegerTy()) {
        SmallVector<Constant *, 3> ops;
        CallInst *base = nullptr;
        for (Value *operand : i->operands()) {
          auto x = s.read(operand);
          if (!x.offset || (x.input && (base || i->getOpcode() != Instruction::Add)))
            break;
          if (x.input)
            base = x.input;
          ops.push_back(x.offset);
        }
        auto *k =
            ops.size() == i->getNumOperands()
                ? dyn_cast_or_null<ConstantInt>(ConstantFoldInstOperands(i, ops, m.getDataLayout()))
                : nullptr;
        s.locals[i] = Fact(k, k ? base : nullptr);
      } else
        return false;
      s.pc = i->getNextNode();
    }
  }
  return !seen.empty();
}
} // namespace vereda::analysis
