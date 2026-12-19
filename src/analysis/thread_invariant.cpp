#include "analysis/thread_invariant.h"
#include "ir/callee.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ConstantRange.h"
#include <deque>
#include <map>
#include <optional>

using namespace llvm;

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
using Key = std::pair<unsigned, Value *>;
using Range = ConstantRange;

// Handles retain their identity but are never treated as numeric constants.
struct Fact {
  std::optional<Range> range;
  CallInst *handle = nullptr;
  Fact() = default;
  Fact(Range r) {
    if (!r.isFullSet() && !r.isEmptySet())
      range = std::move(r);
  }
  Fact(Value *v) {
    if (auto *k = dyn_cast_or_null<ConstantInt>(v))
      range.emplace(k->getValue());
    handle = dyn_cast_or_null<CallInst>(v);
  }
  ConstantInt *constant(LLVMContext &ctx) const {
    if (range && range->isSingleElement())
      return ConstantInt::get(ctx, *range->getSingleElement());
    return nullptr;
  }
};

// Widen on repeated growth at loop headers. A wrapped hull may cross
// zero, so use unsigned extrema here.
static Range hull(const Range &a, const Range &b, bool widen) {
  if (a.contains(b))
    return a;
  Range joined = a.unionWith(b);
  if (!widen)
    return joined;
  APInt lo = a.getUnsignedMin(), hi = a.getUnsignedMax();
  if (joined.getUnsignedMin().ult(lo))
    lo.clearAllBits();
  if (joined.getUnsignedMax().ugt(hi))
    hi.setAllBits();
  return Range::getNonEmpty(lo, hi + 1);
}

struct Facts {
  std::map<Key, Fact> values;
  // A sparse set of modular x-y ranges, canonicalized by key. Keep a
  // bounded number of pairs so the product never carries a dense matrix.
  using Pair = std::pair<Key, Key>;
  std::map<Pair, Range> differences;
  static constexpr size_t maxPairs = 32;

  Fact read(Key k) const {
    if (isa<ConstantInt>(k.second))
      return k.second;
    auto it = values.find(k);
    return it == values.end() ? Fact{} : it->second;
  }
  Range range(Key k) const {
    auto x = read(k);
    return x.range ? *x.range : Range::getFull(k.second->getType()->getIntegerBitWidth());
  }
  static Range neg(const Range &a) {
    return Range(APInt(a.getBitWidth(), 0)).sub(a);
  }
  std::optional<Range> delta(Key a, Key b) const {
    auto it = differences.find(std::minmax(a, b));
    if (it != differences.end())
      return a < b ? it->second : neg(it->second);
    auto x = read(a), y = read(b);
    if (x.range && y.range && x.range->getBitWidth() == y.range->getBitWidth())
      return x.range->sub(*y.range);
    return {};
  }
  void relate(Key a, Key b, Range d) {
    if (a != b && !d.isFullSet() && !d.isEmptySet() && differences.size() < maxPairs)
      differences.insert_or_assign(std::minmax(a, b), a < b ? d : neg(d));
  }
  void forget(Key k) {
    values.erase(k);
    std::erase_if(differences, [&](const auto &r) {
      return r.first.first == k || r.first.second == k;
    });
  }
  void set(Key k, Fact v) {
    forget(k);
    if (v.range || v.handle)
      values.emplace(k, std::move(v));
  }

  // Assignment x := y + offset preserves relations to old neighbours of y.
  // Wrapping is intentional, including at the unsigned maximum.
  void assign(Key x, Key y, Range offset) {
    Fact v = read(y);
    if (v.range)
      v = Fact(v.range->add(offset));
    SmallVector<std::pair<Key, Range>, 4> edges;
    for (auto &[p, d] : differences) {
      if (p.first == y)
        edges.emplace_back(p.second, d.add(offset));
      if (p.second == y)
        edges.emplace_back(p.first, neg(d).add(offset));
    }
    set(x, v);
    if (!v.handle && (!isa<Constant>(y.second) || isa<GlobalVariable>(y.second)))
      relate(x, y, offset);
    for (auto &[z, d] : edges)
      relate(x, z, d);
  }

  bool refine(ICmpInst &cmp, ICmpInst::Predicate pred, unsigned id, Facts &next) const {
    if (!cmp.getOperand(0)->getType()->isIntegerTy())
      return true;
    bool feasible = true;
    for (unsigned j : {0u, 1u}) {
      Key x{id, cmp.getOperand(j)}, y{id, cmp.getOperand(1 - j)};
      auto allowed = Range::makeAllowedICmpRegion(pred, range(y));
      auto refined = range(x).intersectWith(allowed);
      feasible &= !refined.isEmptySet();
      if (!isa<Constant>(x.second) && !refined.isFullSet() && !read(x).handle)
        next.values[x] = Fact(refined);
      // A shared slot can be refined only if the relation to
      // its snapshot survived all intervening stores.
      for (auto &[pair, d] : differences) {
        if (pair.first != x && pair.second != x)
          continue;
        auto z = pair.first == x ? pair.second : pair.first;
        auto r = pair.first == x ? refined.sub(d) : refined.add(d);
        if (auto old = next.read(z); !old.handle && !r.isFullSet()) {
          if (old.range)
            r = old.range->intersectWith(r);
          feasible &= !r.isEmptySet();
          if (!r.isEmptySet())
            next.values[z] = Fact(r);
        }
      }
      pred = ICmpInst::getSwappedPredicate(pred);
    }
    return feasible;
  }

  bool join(const Facts &other, bool widen) {
    bool changed = false;
    // A pair of changing constants can acquire a common relative bound
    // even when neither variable keeps a constant value after the join.
    SmallVector<Key, 8> varying;
    for (auto &[k, x] : values) {
      if (varying.size() == 8)
        break;
      auto y = other.read(k);
      if (x.range && y.range && x.range->isSingleElement() && y.range->isSingleElement() &&
          x.range != y.range)
        varying.push_back(k);
    }
    for (Key a : varying)
      for (Key b : varying)
        if (a < b && !differences.contains({a, b}))
          if (auto d = delta(a, b))
            relate(a, b, *d);
    // A first singleton arrival may already imply a relation from a
    // subsequent path, even if that path no longer knows the constants.
    for (const auto &[pair, incoming] : other.differences) {
      if (differences.contains(pair))
        continue;
      if (auto old = delta(pair.first, pair.second); old && old->isSingleElement())
        relate(pair.first, pair.second, *old);
    }
    for (auto it = differences.begin(); it != differences.end();) {
      auto &[p, d] = *it;
      auto incoming = other.delta(p.first, p.second);
      if (incoming)
        incoming = hull(d, *incoming, widen);
      if (!incoming || incoming->isFullSet()) {
        it = differences.erase(it);
        changed = true;
      } else {
        changed |= d != *incoming;
        d = *incoming;
        ++it;
      }
    }
    for (auto it = values.begin(); it != values.end();) {
      auto &[k, x] = *it;
      auto y = other.read(k);
      if (x.handle && x.handle == y.handle) {
        ++it;
        continue;
      }
      if (x.range && y.range) {
        auto joined = hull(*x.range, *y.range, widen);
        if (!joined.isFullSet()) {
          changed |= joined != *x.range;
          x.range = joined;
          ++it;
          continue;
        }
      }
      it = values.erase(it);
      changed = true;
    }
    return changed;
  }
};

struct Assertion {
  Facts facts;
  unsigned updates = 0;
  explicit Assertion(const Facts &f) : facts(f) {}
};

struct Proof {
  std::map<Control, Assertion> invariant;
  std::deque<decltype(invariant)::iterator> pending;

  DenseMap<Function *, SmallPtrSet<const BasicBlock *, 4>> headers;

  bool header(BasicBlock *b) {
    auto [it, fresh] = headers.try_emplace(b->getParent());
    if (fresh) {
      SmallVector<std::pair<const BasicBlock *, const BasicBlock *>> edges;
      FindFunctionBackedges(*b->getParent(), edges);
      for (auto edge : edges)
        it->second.insert(edge.second);
    }
    return it->second.contains(b);
  }

  void arrive(const Control &control, const Facts &facts, bool loop = false) {
    auto [it, fresh] = invariant.try_emplace(control, facts);
    auto &known = it->second;
    if (fresh || known.facts.join(facts, loop && known.updates >= 3)) {
      ++known.updates;
      pending.push_back(it);
    }
  }

  bool step(Control c, Facts f, unsigned id) {
    auto &t = c.threads[id - 1];
    Instruction *i = t.pc;
    auto keyOf = [&](Value *v) { return Key{id, v}; };
    auto get = [&](Value *v) {
      return v->getType()->isIntegerTy() ? f.read(keyOf(v)) : Fact{};
    };
    auto put = [&](Value *v, Fact value) { f.set(keyOf(v), value); };
    auto advance = [&](Fact result = {}) {
      put(i, result);
      t.pc = i->getNextNode();
      arrive(c, f);
      return true;
    };
    auto move = [&](Key from, Range offset) {
      f.assign(keyOf(i), from, offset);
      t.pc = i->getNextNode();
      arrive(c, f);
      return true;
    };
    auto zero = [](Type *ty) { return Range(APInt(ty->getIntegerBitWidth(), 0)); };
    if (isa<CondBrInst, UncondBrInst, SwitchInst>(i)) {
      auto *b = dyn_cast<CondBrInst>(i);
      auto *cond = b ? get(b->getCondition()).constant(i->getContext()) : nullptr;
      auto *sw = dyn_cast<SwitchInst>(i);
      auto *selector = sw ? get(sw->getCondition()).constant(i->getContext()) : nullptr;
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
        if (auto *cmp = b ? dyn_cast<ICmpInst>(b->getCondition()) : nullptr) {
          auto pred = n ? cmp->getInversePredicate() : cmp->getPredicate();
          if (!f.refine(*cmp, pred, id, next))
            continue;
        }
        if (sw && n)
          next.set(keyOf(sw->getCondition()), (sw->case_begin() + (n - 1))->getCaseValue());
        // PHIs read the old state simultaneously. Forget old edges before
        // copying, then recover pair differences from the incoming values.
        if (!to->phis().empty()) {
          auto before = next;
          for (auto &p : to->phis()) {
            Key src = keyOf(p.getIncomingValueForBlock(i->getParent()));
            next.set(keyOf(&p), before.read(src));
            if (!p.getType()->isIntegerTy())
              continue;
            for (auto &q : to->phis()) {
              if (&q == &p)
                break;
              if (q.getType() == p.getType())
                if (auto d = before.delta(src, keyOf(q.getIncomingValueForBlock(i->getParent()))))
                  next.relate(keyOf(&p), keyOf(&q), *d);
            }
          }
        }
        t.pc = &*to->getFirstNonPHIIt();
        arrive(c, next, header(to));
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
        put(site, r->getReturnValue() ? get(r->getReturnValue()) : Fact{});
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
        return move(key, zero(ty));
      f.assign(key, keyOf(s->getValueOperand()), zero(ty));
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
      auto old = f.read(key);
      auto operand = get(rmw->getValOperand());
      std::optional<Instruction::BinaryOps> op;
      switch (rmw->getOperation()) {
      case AtomicRMWInst::Add: op = Instruction::Add; break;
      case AtomicRMWInst::Sub: op = Instruction::Sub; break;
      case AtomicRMWInst::And: op = Instruction::And; break;
      case AtomicRMWInst::Or: op = Instruction::Or; break;
      case AtomicRMWInst::Xor: op = Instruction::Xor; break;
      default: break;
      }
      Fact result;
      if (rmw->getOperation() == AtomicRMWInst::Xchg)
        result = operand;
      else if (op && old.range && operand.range)
        result = old.range->binaryOp(*op, *operand.range);
      f.set(key, result);
      return advance(old);
    }
    if (isa<BinaryOperator, ICmpInst, CastInst, SelectInst>(i) && i->getType()->isIntegerTy()) {
      SmallVector<Constant *> operands;
      for (Value *v : i->operands()) {
        auto *k = get(v).constant(i->getContext());
        if (!k)
          break;
        operands.push_back(k);
      }
      if (operands.size() == i->getNumOperands())
        return advance(dyn_cast_or_null<ConstantInt>(
            ConstantFoldInstOperands(i, operands, i->getModule()->getDataLayout())));
      if (!i->getOperand(0)->getType()->isIntegerTy())
        return advance();
      Key x = keyOf(i->getOperand(0));
      auto a = f.range(x);
      if (auto *cast = dyn_cast<CastInst>(i))
        return advance(a.castOp(cast->getOpcode(), i->getType()->getIntegerBitWidth()));
      Key y = keyOf(i->getOperand(1));
      auto b = f.range(y);
      if (auto *cmp = dyn_cast<ICmpInst>(i)) {
        if (a.icmp(cmp->getPredicate(), b))
          return advance(ConstantInt::getTrue(i->getContext()));
        if (a.icmp(cmp->getInversePredicate(), b))
          return advance(ConstantInt::getFalse(i->getContext()));
        if (cmp->isEquality()) {
          if (auto d = f.delta(x, y)) {
            bool mayEqual = d->contains(APInt(d->getBitWidth(), 0));
            if (!mayEqual || d->isSingleElement())
              return advance(ConstantInt::getBool(
                  i->getContext(), mayEqual == (cmp->getPredicate() == ICmpInst::ICMP_EQ)));
          }
        }
        return advance();
      }
      if (isa<SelectInst>(i))
        return advance(b.unionWith(f.range(keyOf(i->getOperand(2)))));
      auto op = cast<BinaryOperator>(i)->getOpcode();
      if (op == Instruction::Sub)
        if (auto d = f.delta(x, y))
          return advance(*d);
      if ((op == Instruction::Add || op == Instruction::Sub) && b.isSingleElement() &&
          !f.read(x).handle)
        return move(x, op == Instruction::Add ? b : Facts::neg(b));
      return advance(a.binaryOp(op, b));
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
      auto *site = get(call->getArgOperand(0)).handle;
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
      initial.set({0, &g}, g.getInitializer());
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
    const auto &[control, state] = *it;
    const auto &facts = state.facts;
    for (unsigned id = 1; id <= control.threads.size(); ++id) {
      if ((control.atomic && control.atomic != id) || !control.threads[id - 1].pc)
        continue;
      size_t cost = control.threads.size() + control.owners.size() + control.children.size() +
                    facts.values.size() + facts.differences.size();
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
