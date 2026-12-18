#include "analysis/thread_invariant.h"
#include "ir/callee.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PatternMatch.h"
#include <deque>
#include <map>
#include <optional>

using namespace llvm;
using namespace llvm::PatternMatch;

namespace vereda::analysis {
namespace {

// One inductive assertion per tuple of control locations. A waiting thread
// stays at the wait call with its lock released until a reacquisition step.
struct Thread {
  Instruction *pc;
  std::vector<CallInst *> stack;
  bool waiting = false;
  auto operator<=>(const Thread &) const = default;
};

struct Control {
  std::vector<Thread> threads;
  std::map<GlobalVariable *, unsigned> owners;
  std::map<CallInst *, unsigned> children;
  // The thread inside a __VERIFIER_atomic_begin section, and its nesting.
  unsigned atomic = 0, depth = 0;
  auto operator<=>(const Control &) const = default;
};

// Slot zero is shared. Each other slot belongs to one thread, even when
// several threads run the same function. Missing facts are unconstrained.
// A create site stands for an opaque handle, never a numeric thread id.
using Facts = std::map<std::pair<unsigned, Value *>, Value *>;
struct Proof {
  std::map<Control, Facts> invariant;
  std::deque<decltype(invariant)::iterator> pending;

  void arrive(const Control &control, const Facts &facts) {
    auto [it, fresh] = invariant.try_emplace(control, facts);
    auto &known = it->second;
    if (fresh || std::erase_if(known, [&](const auto &kv) {
          auto found = facts.find(kv.first);
          return found == facts.end() || found->second != kv.second;
        }))
      pending.push_back(it);
  }

  bool step(Control c, Facts f, unsigned id) {
    auto &t = c.threads[id - 1];
    Instruction *i = t.pc;
    auto get = [&](Value *v) -> Value * {
      // The fact keyed by an alloca describes its contents, never its address.
      if (!v->getType()->isIntegerTy())
        return nullptr;
      if (isa<ConstantInt>(v))
        return v;
      auto it = f.find({id, v});
      return it == f.end() ? nullptr : it->second;
    };
    auto put = [&](Value *v, Value *value) {
      if (value)
        f[{id, v}] = value;
      else
        f.erase({id, v});
    };
    auto advance = [&](Value *result = nullptr) {
      put(i, result);
      t.pc = i->getNextNode();
      arrive(c, f);
      return true;
    };
    if (isa<CondBrInst, UncondBrInst, SwitchInst>(i)) {
      auto *b = dyn_cast<CondBrInst>(i);
      auto *cond = b ? dyn_cast_or_null<ConstantInt>(get(b->getCondition())) : nullptr;
      auto *sw = dyn_cast<SwitchInst>(i);
      auto *selector = sw ? dyn_cast_or_null<ConstantInt>(get(sw->getCondition())) : nullptr;
      unsigned first = 0, end = i->getNumSuccessors();
      if (selector) {
        first = sw->findCaseValue(selector)->getSuccessorIndex();
        end = first + 1;
      }
      for (unsigned n = first; n < end; ++n) {
        if (cond && n != unsigned(cond->isZero()))
          continue;
        BasicBlock *to = i->getSuccessor(n);
        auto next = f;
        // The successor where an equality holds learns the compared value.
        CmpPredicate pred;
        Value *v;
        ConstantInt *k;
        if (b && match(b->getCondition(), m_ICmp(pred, m_Value(v), m_ConstantInt(k))) &&
            pred == (n ? ICmpInst::ICMP_NE : ICmpInst::ICMP_EQ))
          next[{id, v}] = k;
        // A switch can have several edges to one block. Refine per edge,
        // then let arrive intersect their facts. The default adds no fact.
        if (sw && n)
          next[{id, sw->getCondition()}] = (sw->case_begin() + (n - 1))->getCaseValue();
        for (auto &p : to->phis()) {
          Value *v = get(p.getIncomingValueForBlock(i->getParent()));
          if (v)
            next[{id, &p}] = v;
          else
            next.erase({id, &p});
        }
        t.pc = &*to->getFirstNonPHIIt();
        arrive(c, next);
      }
      return true;
    }
    if (auto *r = dyn_cast<ReturnInst>(i)) {
      if (c.atomic == id && t.stack.empty())
        return false;
      t.pc = nullptr;
      if (!t.stack.empty()) {
        auto *site = t.stack.back();
        t.stack.pop_back();
        put(site, r->getReturnValue() ? get(r->getReturnValue()) : nullptr);
        t.pc = site->getNextNode();
      }
      arrive(c, f);
      return true;
    }
    if (auto *a = dyn_cast<AllocaInst>(i))
      return a->isStaticAlloca() && advance();
    if (auto *l = dyn_cast<LoadInst>(i); l || isa<StoreInst>(i)) {
      auto *s = dyn_cast<StoreInst>(i);
      Value *ptr = l ? l->getPointerOperand() : s->getPointerOperand();
      Type *ty = l ? l->getType() : s->getValueOperand()->getType();
      if (!ty->isIntegerTy() || ty->getIntegerBitWidth() % 8)
        return false;
      if (i->isAtomic() &&
          ((l ? l->getOrdering() : s->getOrdering()) != AtomicOrdering::SequentiallyConsistent ||
           (l ? l->getSyncScopeID() : s->getSyncScopeID()) != SyncScope::System))
        return false;
      auto *g = dyn_cast<GlobalVariable>(ptr);
      auto *a = dyn_cast<AllocaInst>(ptr);
      if (g ? (g->getValueType() != ty || g->isThreadLocal() || !g->hasInitializer())
            : (!a || a->getAllocatedType() != ty))
        return false;
      auto key = std::make_pair(g ? 0u : id, ptr);
      if (l)
        return advance(f.contains(key) ? f.at(key) : nullptr);
      if (auto *value = get(s->getValueOperand()))
        f[key] = value;
      else
        f.erase(key);
      return advance();
    }
    // Under SC an atomic read-modify-write of a global is one step.
    if (auto *rmw = dyn_cast<AtomicRMWInst>(i)) {
      auto *g = dyn_cast<GlobalVariable>(rmw->getPointerOperand());
      Type *ty = rmw->getType();
      if (!g || g->getValueType() != ty || !ty->isIntegerTy() || ty->getIntegerBitWidth() % 8 ||
          g->isThreadLocal() || !g->hasInitializer() ||
          rmw->getOrdering() != AtomicOrdering::SequentiallyConsistent ||
          rmw->getSyncScopeID() != SyncScope::System)
        return false;
      auto key = std::make_pair(0u, (Value *)g);
      Value *old = f.contains(key) ? f.at(key) : nullptr;
      Value *operand = get(rmw->getValOperand());
      Constant *next = nullptr;
      auto *a = dyn_cast_or_null<ConstantInt>(old), *b = dyn_cast_or_null<ConstantInt>(operand);
      std::optional<Instruction::BinaryOps> op;
      switch (rmw->getOperation()) {
      case AtomicRMWInst::Add: op = Instruction::Add; break;
      case AtomicRMWInst::Sub: op = Instruction::Sub; break;
      case AtomicRMWInst::And: op = Instruction::And; break;
      case AtomicRMWInst::Or: op = Instruction::Or; break;
      case AtomicRMWInst::Xor: op = Instruction::Xor; break;
      default: break;
      }
      if (rmw->getOperation() == AtomicRMWInst::Xchg)
        next = dyn_cast_or_null<ConstantInt>(operand);
      else if (a && b && op)
        next = ConstantFoldBinaryOpOperands(*op, a, b, i->getModule()->getDataLayout());
      if (auto *k = dyn_cast_or_null<ConstantInt>(next))
        f[key] = k;
      else
        f.erase(key);
      return advance(old);
    }
    if (isa<BinaryOperator, ICmpInst, CastInst, SelectInst>(i) && i->getType()->isIntegerTy()) {
      SmallVector<Constant *> operands;
      for (Value *v : i->operands()) {
        auto *k = dyn_cast_or_null<ConstantInt>(get(v));
        if (!k)
          return advance();
        operands.push_back(k);
      }
      return advance(dyn_cast_or_null<ConstantInt>(
          ConstantFoldInstOperands(i, operands, i->getModule()->getDataLayout())));
    }
    auto *call = dyn_cast<CallInst>(i);
    // Old-style declarations may disagree with the call's type. Only a body
    // the thread enters needs its parameters to match the arguments.
    Function *fn = call ? ir::calledFunction(*call) : nullptr;
    if (!fn || call->hasOperandBundles())
      return false;
    auto name = fn->getName();
    if (name == "reach_error" || name == "__vereda_error_label")
      return false;
    bool library = fn->isDeclaration() || fn->getMetadata("vereda.linked.model");
    if (library && name.starts_with("__VERIFIER_nondet_") && call->arg_empty())
      return advance();
    // The process ends: no thread takes another step.
    if (library && (name == "abort" || name == "exit" || name == "_Exit"))
      return true;
    // The thread ends as if its start function returned.
    if (library && name == "pthread_exit" && c.atomic != id) {
      t.pc = nullptr;
      t.stack.clear();
      arrive(c, f);
      return true;
    }
    if (call->isLifetimeStartOrEnd() || name == "__vereda_uninitialised") {
      auto *a = dyn_cast<AllocaInst>(call->getArgOperand(0));
      if (!a)
        return false;
      put(a, nullptr);
      return advance();
    }
    if (name.starts_with("pthread_") && !library)
      return false;
    // Another thread runs only once the section ends, and a thread that
    // blocks or ends inside one abandons the proof.
    bool blocking = name == "pthread_join" || name == "pthread_mutex_lock" ||
                    name == "pthread_cond_wait";
    if (c.atomic && blocking)
      return false;
    if (library && name == "__VERIFIER_atomic_begin" && call->arg_empty()) {
      // Deeper nesting would require revisiting a begin site or calling
      // the same helper repeatedly without unwinding its atomic section.
      if (c.depth >= fn->getNumUses())
        return false;
      c.atomic = id;
      ++c.depth;
      return advance();
    }
    if (library && name == "__VERIFIER_atomic_end" && call->arg_empty()) {
      if (c.atomic != id)
        return false;
      if (!--c.depth)
        c.atomic = 0;
      return advance();
    }
    if (name == "pthread_create" && call->arg_size() == 4) {
      auto *a = dyn_cast<AllocaInst>(call->getArgOperand(0));
      auto *worker = dyn_cast<Function>(call->getArgOperand(2));
      if (!a ||
          !a->getAllocatedType()->isIntegerTy(
              i->getModule()->getDataLayout().getPointerSizeInBits()) ||
          !worker || worker->isDeclaration() || worker->getName() == "reach_error" ||
          !isa<ConstantPointerNull>(call->getArgOperand(1)) || c.children.contains(call))
        return false;
      unsigned child = c.threads.size() + 1;
      c.children.emplace(call, child);
      put(a, call);
      put(i, nullptr);
      t.pc = i->getNextNode();
      c.threads.push_back({&worker->getEntryBlock().front(), {}});
      arrive(c, f);
      return true;
    }
    if (name == "pthread_join" && call->arg_size() == 2) {
      auto *site = dyn_cast_or_null<CallInst>(get(call->getArgOperand(0)));
      if (!site || !c.children.contains(site) || !isa<ConstantPointerNull>(call->getArgOperand(1)))
        return false;
      return c.threads[c.children.at(site) - 1].pc || advance();
    }
    if ((name == "pthread_mutex_init" || name == "pthread_mutex_destroy") &&
        call->arg_size() == 1u + (name == "pthread_mutex_init")) {
      auto *m = dyn_cast<GlobalVariable>(call->getArgOperand(0));
      // Only a free mutex may be (re)initialized or destroyed.
      if (!m || m->isThreadLocal() || !m->hasInitializer() ||
          !m->getInitializer()->isNullValue() || !m->getValueType()->isAggregateType() ||
          c.owners.contains(m) ||
          (call->arg_size() == 2 && !isa<ConstantPointerNull>(call->getArgOperand(1))))
        return false;
      return advance();
    }
    if (name == "pthread_mutex_lock" || name == "pthread_mutex_unlock" ||
        name == "pthread_cond_wait") {
      bool wait = name == "pthread_cond_wait";
      if (call->arg_size() != 1u + wait || (wait && !fn->getMetadata("vereda.linked.model")))
        return false;
      auto *m = dyn_cast<GlobalVariable>(call->getArgOperand(wait));
      if (!m || m->isThreadLocal() || !m->hasInitializer() || !m->getInitializer()->isNullValue() ||
          !m->getValueType()->isAggregateType())
        return false;
      if (name == "pthread_mutex_unlock" || (wait && !t.waiting)) {
        if (!c.owners.contains(m) || c.owners.at(m) != id)
          return false;
        c.owners.erase(m);
        if (wait) {
          t.waiting = true;
          arrive(c, f);
          return true;
        }
      } else {
        if (c.owners.contains(m))
          return true;
        c.owners[m] = id;
        t.waiting = false;
      }
      return advance();
    }
    // Spurious wakeups already allow every waiter to resume at any time.
    if (library && (name == "pthread_cond_signal" || name == "pthread_cond_broadcast"))
      return advance();
    if (fn->isDeclaration() || fn->getMetadata("vereda.linked.model") || name.starts_with("__vereda_") ||
        name.starts_with("pthread_") || fn == i->getFunction() || fn->isVarArg() ||
        call->getFunctionType() != fn->getFunctionType() ||
        llvm::any_of(t.stack, [&](auto *site) { return site->getFunction() == fn; }))
      return false;
    for (auto &arg : fn->args())
      put(&arg, get(call->getArgOperand(arg.getArgNo())));
    t.stack.push_back(call);
    t.pc = &fn->getEntryBlock().front();
    arrive(c, f);
    return true;
  }
};
} // namespace

bool threadInvariant(Function &entry) {
  Proof proof;
  Facts initial;
  for (auto &g : entry.getParent()->globals())
    if (g.hasInitializer() && isa<ConstantInt>(g.getInitializer()))
      initial[{0, &g}] = g.getInitializer();
  Control root;
  root.threads.push_back({&entry.getEntryBlock().front(), {}});
  proof.arrive(root, initial);
  // A loop can keep nesting atomic sections. Even with balanced sections
  // the control product can dwarf the bounded walk. Limit the work copied
  // for enabled steps and never certify a partially explored product.
  size_t budget = 4'000'000;
  while (!proof.pending.empty()) {
    auto it = proof.pending.front();
    proof.pending.pop_front();
    const auto &[control, facts] = *it;
    for (unsigned id = 1; id <= control.threads.size(); ++id) {
      if ((control.atomic && control.atomic != id) || !control.threads[id - 1].pc)
        continue;
      size_t cost = control.threads.size() + control.owners.size() + control.children.size() +
                    facts.size();
      for (const auto &thread : control.threads)
        cost += thread.stack.size();
      if (cost > budget || !proof.step(control, facts, id))
        return false;
      budget -= cost;
    }
  }
  return true;
}
} // namespace vereda::analysis
