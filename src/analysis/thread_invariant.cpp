#include "analysis/thread_invariant.h"
#include "analysis/andersen.h"
#include "analysis/numerical.h"
#include "ir/address_integers.h"
#include "ir/callee.h"
#include "ir/mutex.h"
#include "ir/recurrent.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/Support/KnownBits.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ConstantRange.h"
#include <deque>
#include <map>
#include <optional>
#include <set>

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

// Control keys are copied on each interleaving. Most contain only a
// few owners and spawn sites. Keep their order independent of scheduling.
template <class T> struct Bindings {
  using Entry = std::pair<T *, unsigned>;
  SmallVector<Entry, 2> entries;

  auto position(T *key) {
    return llvm::lower_bound(entries, key, [](const Entry &entry, T *key) {
      return std::less<T *>{}(entry.first, key);
    });
  }
  unsigned lookup(T *key) {
    auto it = position(key);
    return it != entries.end() && it->first == key ? it->second : 0;
  }
  void insert(T *key, unsigned id) { entries.insert(position(key), Entry{key, id}); }
  void erase(T *key) { entries.erase(position(key)); }
  size_t size() const { return entries.size(); }
  auto operator<=>(const Bindings &other) const {
    return std::lexicographical_compare_three_way(entries.begin(), entries.end(),
                                                  other.entries.begin(), other.entries.end());
  }
  bool operator==(const Bindings &) const = default;
};

// Shared locations use a byte offset. For a local aggregate result
// the component is its extractvalue index (old value or success bit).
struct Key {
  unsigned thread;
  Value *value;
  uint64_t component = 0;
  auto operator<=>(const Key &) const = default;
};

struct Control {
  std::vector<Thread> threads;
  Bindings<GlobalVariable> owners;
  // The C11 objects that mtx_init or cnd_init has reached.
  Bindings<GlobalVariable> initialized;
  Bindings<CallInst> children;
  // The thread inside a __VERIFIER_atomic_begin section, and its nesting.
  unsigned atomic = 0, depth = 0;
  // Exact observations partition the numeric domain instead of joining away
  // correlations between protocol flags and snapshots read by each thread.
  std::vector<std::pair<Key, uint64_t>> observations;
  auto operator<=>(const Control &) const = default;
};

// Slot zero is shared. Each other slot belongs to one thread, even when
// several threads run the same function. Missing facts are unconstrained.
// A create site stands for an opaque handle, never a numeric thread id.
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

struct Facts {
  std::map<Key, Fact> values;
  // A sparse set of modular x-y ranges, canonicalized by key. Keep a
  // bounded number of pairs so the product never carries a dense matrix.
  numerical::SparseDifferences<Key, 32> differences;

  Fact read(Key k) const {
    if (isa<ConstantInt>(k.value))
      return k.value;
    auto it = values.find(k);
    return it == values.end() ? Fact{} : it->second;
  }
  Range range(Key k) const {
    auto x = read(k);
    return x.range ? *x.range : Range::getFull(k.value->getType()->getIntegerBitWidth());
  }
  std::optional<Range> delta(Key a, Key b) const {
    if (auto found = differences.find(a, b))
      return found;
    auto x = read(a), y = read(b);
    if (x.range && y.range)
      return numerical::differenceFromRanges(*x.range, *y.range);
    return {};
  }
  void relate(Key a, Key b, Range d) {
    differences.relate(a, b, d);
  }
  void forget(Key k) {
    values.erase(k);
    differences.forget(k);
  }
  // No recursive frames are admitted. A caller has already captured
  // the returned value. Shared cells and other threads remain live.
  void forgetFrame(unsigned id, Function *frame = nullptr) {
    auto dead = [&](Key k) {
      if (k.thread != id) return false;
      if (!frame) return true;
      if (auto *i = dyn_cast<Instruction>(k.value))
        return i->getFunction() == frame;
      auto *a = dyn_cast<Argument>(k.value);
      return a && a->getParent() == frame;
    };
    std::erase_if(values, [&](const auto &entry) { return dead(entry.first); });
    std::erase_if(differences.pairs, [&](const auto &entry) {
      return dead(entry.first.first) || dead(entry.first.second);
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
    // Opaque pthread handles survive copies, never numeric adjustment.
    if (v.handle && (!offset.isSingleElement() || !offset.getSingleElement()->isZero()))
      v = Fact{};
    if (v.range)
      v = Fact(v.range->add(offset));
    auto edges = differences.shiftedFrom(y, offset);
    set(x, v);
    if (!v.handle && (!isa<Constant>(y.value) || isa<GlobalVariable>(y.value)))
      relate(x, y, offset);
    for (auto &[z, d] : edges)
      relate(x, z, d);
  }

  bool refine(ICmpInst &cmp, ICmpInst::Predicate pred, unsigned id, Facts &next) const {
    if (!cmp.getOperand(0)->getType()->isIntegerTy())
      return true;
    Key lhsKey{id, cmp.getOperand(0)}, rhsKey{id, cmp.getOperand(1)};
    auto refined = numerical::refineICmp(pred, range(lhsKey), range(rhsKey));
    bool feasible = refined.feasible;
    std::pair<Key, Range> sides[2] = {{lhsKey, refined.lhs}, {rhsKey, refined.rhs}};
    for (const auto &[x, side] : sides) {
      if (!isa<Constant>(x.value) && !side.isFullSet() && !read(x).handle)
        next.values[x] = Fact(side);
      // A shared slot can be refined only if the relation to
      // its snapshot survived all intervening stores.
      for (const auto &[pair, d] : differences.pairs) {
        if (pair.first != x && pair.second != x)
          continue;
        bool xFirst = pair.first == x;
        auto z = xFirst ? pair.second : pair.first;
        auto r = numerical::projectDifference(side, d, xFirst);
        if (auto old = next.read(z); !old.handle && !r.isFullSet()) {
          if (old.range)
            r = old.range->intersectWith(r);
          feasible &= !r.isEmptySet();
          if (!r.isEmptySet())
            next.values[z] = Fact(r);
        }
      }
    }
    return feasible;
  }

  bool join(const Facts &other, numerical::WidenPolicy policy) {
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
    for (const auto &[pair, incoming] : other.differences.pairs) {
      if (differences.contains(pair))
        continue;
      if (auto old = delta(pair.first, pair.second); old && old->isSingleElement())
        relate(pair.first, pair.second, *old);
    }
    changed |= differences.joinWith(
        [&](Key a, Key b) { return other.delta(a, b); }, policy);
    for (auto it = values.begin(); it != values.end();) {
      auto &[k, x] = *it;
      auto y = other.read(k);
      if (x.handle && x.handle == y.handle) {
        ++it;
        continue;
      }
      if (x.range && y.range) {
        auto joined = numerical::joinOrWiden(*x.range, *y.range, policy);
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
  bool queued = false;
  explicit Assertion(const Facts &f) : facts(f) {}
};

struct Proof {
  bool race = false, refused = false;
  std::map<GlobalVariable *, std::set<uint64_t>> domains;
  SmallPtrSet<Value *, 16> finite;
  explicit Proof(bool r = false) : race(r) {}

  static bool wholeMutex(const GlobalVariable &g) {
    return ir::defaultMutex(g) || ir::c11SyncType(g.getValueType());
  }
  std::map<Control, Assertion> invariant;
  std::deque<decltype(invariant)::iterator> pending;

  DenseMap<Function *, SmallPtrSet<const BasicBlock *, 4>> headers;

  // Only whole scalar cells and homogeneous integer array elements.
  // Different GEP spellings for the same byte must share facts. Refuse
  // partial, misaligned, dynamic or out-of-bounds accesses.
  DenseMap<Instruction *, Key> cells;
  void recordCell(Instruction &i, Value *ptr, Type *ty, Facts &initial) {
    if (!ty->isIntegerTy() || ty->getIntegerBitWidth() % 8 ||
        ptr->getType()->getPointerAddressSpace())
      return;
    const auto &dl = i.getModule()->getDataLayout();
    int64_t offset = 0;
    auto *g = dyn_cast<GlobalVariable>(GetPointerBaseWithConstantOffset(ptr, offset, dl));
    if (!g || g->getAddressSpace() || offset < 0 || g->isThreadLocal() ||
        g->isExternallyInitialized() || !g->hasInitializer())
      return;
    Key key{0, g, uint64_t(offset)};
    if (g->getValueType() != ty || offset) {
      auto *a = dyn_cast<ArrayType>(g->getValueType());
      uint64_t stride = dl.getTypeAllocSize(ty).getFixedValue();
      if (!a || a->getElementType() != ty || offset % stride ||
          offset / stride >= a->getNumElements() || offset / stride > UINT_MAX)
        return;
      if (auto *v = dyn_cast_or_null<ConstantInt>(
              g->getInitializer()->getAggregateElement(unsigned(offset / stride))))
        initial.set(key, v);
      if (race && ty->getIntegerBitWidth() <= 64) {
        finite.insert(g);
        if (isa<LoadInst, AtomicRMWInst>(i)) finite.insert(&i);
      }
    }
    cells.try_emplace(&i, key);
  }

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

  Control observed(const Control &control, const Facts &facts) const {
    Control partition = control;
    partition.observations.clear();
    for (const auto &[key, fact] : facts.values)
      if ((finite.contains(key.value) || (key.thread && key.component)) &&
          fact.range && fact.range->isSingleElement())
        partition.observations.emplace_back(key,
            fact.range->getSingleElement()->getZExtValue());
    return partition;
  }

  void arrive(const Control &control, const Facts &facts, bool loop = false) {
    if (race) {
      if (refused) return;
      if (invariant.size() >= 100000) { refused = true; return; }
      // Enumerate all feasible finite values, never truncate a range. The
      // discovery fixpoint proves that every tracked store stays in domain.
      for (const auto &[g, domain] : domains) {
        auto value = facts.read({0, g});
        if (value.range && value.range->isSingleElement()) continue;
        for (uint64_t n : domain) {
          APInt bits(g->getValueType()->getIntegerBitWidth(), n);
          if (value.range && !value.range->contains(bits)) continue;
          auto branch = facts;
          branch.set({0, g}, Range(bits));
          arrive(control, branch, loop);
          if (refused) break;
        }
        return;
      }
    }
    auto [it, fresh] = race ? invariant.try_emplace(observed(control, facts), facts)
                            : invariant.try_emplace(control, facts);
    auto &known = it->second;
    auto policy = loop && known.updates >= 3 ? numerical::WidenPolicy::UnsignedExtrema
                                             : numerical::WidenPolicy::JoinOnly;
    if (fresh || known.facts.join(facts, policy)) {
      ++known.updates;
      // Each visit consumes the latest join, including intervening arrivals.
      if (!known.queued) {
        known.queued = true;
        pending.push_back(it);
      }
    }
  }

  bool step(Control c, Facts f, unsigned id) {
    auto &t = c.threads[id - 1];
    Instruction *i = t.pc;
    auto keyOf = [&](Value *v) { return Key{id, v}; };
    // Small integers passed to a thread as a pointer keep their value.
    auto get = [&](Value *v) -> Fact {
      if (v->getType()->isIntegerTy())
        return f.read(keyOf(v));
      if (!v->getType()->isPointerTy() || v->getType()->getPointerAddressSpace())
        return {};
      unsigned bits = i->getModule()->getDataLayout().getPointerSizeInBits();
      if (isa<ConstantPointerNull>(v))
        return Range(APInt::getZero(bits));
      if (auto *e = dyn_cast<ConstantExpr>(v); e && e->getOpcode() == Instruction::IntToPtr)
        if (auto *k = dyn_cast<ConstantInt>(e->getOperand(0)))
          return Range(k->getValue().zextOrTrunc(bits));
      // The slot of a local holds its contents, not its address.
      return isa<Constant, AllocaInst>(v) ? Fact{} : f.read(keyOf(v));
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
    auto zero = [](Type *ty) { return numerical::zeroRange(ty->getIntegerBitWidth()); };
    if (isa<CondBrInst, UncondBrInst, SwitchInst>(i)) {
      auto *b = dyn_cast<CondBrInst>(i);
      auto *cond = b ? get(b->getCondition()).constant(i->getContext()) : nullptr;
      auto *sw = dyn_cast<SwitchInst>(i);
      auto *selector = sw ? get(sw->getCondition()).constant(i->getContext()) : nullptr;
      unsigned first = 0, end = i->getNumSuccessors();
      if (selector) {
        first = sw->findCaseValue(selector)->getSuccessorIndex();
        end = first + 1;
      } else if (auto *phi = sw ? dyn_cast<PHINode>(sw->getCondition()) : nullptr;
                 phi && all_of(phi->incoming_values(), [&](Value *v) {
                   auto *k = dyn_cast<ConstantInt>(v);
                   return k && sw->findCaseValue(k) != sw->case_default();
                 }))
        first = 1; // every value the selector can hold has a case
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
            if (!p.getType()->isIntegerTy()) {
              next.forget(keyOf(&p));
              continue;
            }
            Key src = keyOf(p.getIncomingValueForBlock(i->getParent()));
            next.set(keyOf(&p), before.read(src));
            for (auto &q : to->phis()) {
              if (&q == &p)
                break;
              if (q.getType() == p.getType())
                if (auto d = before.delta(src, keyOf(q.getIncomingValueForBlock(i->getParent()))))
                  next.relate(keyOf(&p), keyOf(&q), *d);
            }
          }
        }
        if (race && b) {
          // Forget single-use observations after committing the branch. Even
          // if a loop reuses the SSA definition, havoc is an over-approximation.
          SmallVector<Value *, 8> dead{b->getCondition()};
          while (!dead.empty()) {
            auto *def = dyn_cast<Instruction>(dead.pop_back_val());
            if (!def || !def->hasOneUse()) continue;
            if (finite.contains(def)) next.forget(keyOf(def));
            for (Value *operand : def->operands()) dead.push_back(operand);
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
        f.forgetFrame(id, i->getFunction());
      } else {
        f.forgetFrame(id);
      }
      arrive(c, f);
      return true;
    }
    if (auto *gep = dyn_cast<GetElementPtrInst>(i))
      return gep->hasAllConstantIndices() && advance();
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
      auto cell = cells.find(i);
      auto *a = dyn_cast<AllocaInst>(ptr);
      if (cell == cells.end() && (!a || a->getAllocatedType() != ty))
        return false;
      Key key = cell == cells.end() ? keyOf(ptr) : cell->second;
      if (l)
        return move(key, zero(ty));
      f.assign(key, keyOf(s->getValueOperand()), zero(ty));
      return advance();
    }
    // Under SC an atomic read-modify-write of a global is one step.
    if (auto *rmw = dyn_cast<AtomicRMWInst>(i)) {
      auto cell = cells.find(i);
      if (cell == cells.end() || rmw->getOrdering() != AtomicOrdering::SequentiallyConsistent ||
          rmw->getSyncScopeID() != SyncScope::System)
        return false;
      Key key = cell->second;
      auto old = f.read(key);
      auto operand = get(rmw->getValOperand());
      auto op = numerical::atomicRMWBinaryOp(rmw->getOperation());
      Fact result;
      if (rmw->getOperation() == AtomicRMWInst::Xchg)
        result = operand;
      else if (op && old.range && operand.range)
        result = numerical::evalBinary(*op, *old.range, *operand.range);
      f.set(key, result);
      return advance(old);
    }
    if (auto *cas = dyn_cast<AtomicCmpXchgInst>(i)) {
      auto cell = cells.find(i);
      if (cell == cells.end() || cas->getSyncScopeID() != SyncScope::System ||
          cas->getSuccessOrdering() != AtomicOrdering::SequentiallyConsistent ||
          cas->getFailureOrdering() != AtomicOrdering::SequentiallyConsistent)
        return false;
      Key key = cell->second;
      auto old = f.read(key), expected = get(cas->getCompareOperand());
      auto equal = old.range && expected.range
          ? old.range->intersectWith(*expected.range)
          : Range::getFull(cas->getCompareOperand()->getType()->getIntegerBitWidth());
      // One indivisible step. Even equal operands can fail a weak CAS.
      t.pc = i->getNextNode();
      if (!equal.isEmptySet()) {
        auto success = f;
        success.set(keyOf(i), Fact(equal));
        success.set({id, i, 1}, ConstantInt::getTrue(i->getContext()));
        success.set(key, get(cas->getNewValOperand()));
        arrive(c, success);
      }
      // Only identical singleton operands rule out a strong failure.
      if (cas->isWeak() || !equal.isSingleElement() || old.range != expected.range) {
        put(i, old);
        f.set({id, i, 1}, ConstantInt::getFalse(i->getContext()));
        arrive(c, f);
      }
      return true;
    }
    if (auto *extract = dyn_cast<ExtractValueInst>(i)) {
      auto *cas = dyn_cast<AtomicCmpXchgInst>(extract->getAggregateOperand());
      if (!cas || extract->getNumIndices() != 1) return false;
      return advance(f.read({id, cas, extract->getIndices().front()}));
    }
    if (isa<BinaryOperator, ICmpInst, CastInst, SelectInst>(i) && i->getType()->isIntegerTy()) {
      SmallVector<Constant *> operands;
      for (Value *v : i->operands()) {
        auto *k = v->getType()->isIntegerTy() ? get(v).constant(i->getContext()) : nullptr;
        if (!k)
          break;
        operands.push_back(k);
      }
      if (operands.size() == i->getNumOperands())
        return advance(dyn_cast_or_null<ConstantInt>(
            ConstantFoldInstOperands(i, operands, i->getModule()->getDataLayout())));
      if (!i->getOperand(0)->getType()->isIntegerTy()) {
        auto a = get(i->getOperand(0));
        if (a.range && ir::addressOperand(i))
          return advance(a.range->zextOrTrunc(i->getType()->getIntegerBitWidth()));
        auto *cmp = dyn_cast<ICmpInst>(i);
        auto b = cmp ? get(cmp->getOperand(1)) : Fact{};
        if (a.range && b.range) {
          auto res = numerical::evalICmp(cmp->getPredicate(), *a.range, *b.range, nullptr);
          if (const APInt *known = res.getSingleElement())
            return advance(ConstantInt::getBool(i->getContext(), known->isOne()));
        }
        return advance();
      }
      Key x = keyOf(i->getOperand(0));
      auto a = f.range(x);
      if (auto *cast = dyn_cast<CastInst>(i))
        return advance(numerical::evalCast(cast->getOpcode(), a, i->getType()->getIntegerBitWidth()));
      Key y = keyOf(i->getOperand(1));
      auto b = f.range(y);
      if (auto *cmp = dyn_cast<ICmpInst>(i)) {
        auto diff = cmp->isEquality() ? f.delta(x, y) : std::nullopt;
        auto res = numerical::evalICmp(cmp->getPredicate(), a, b, diff ? &*diff : nullptr);
        if (const APInt *known = res.getSingleElement())
          return advance(ConstantInt::getBool(i->getContext(), known->isOne()));
        return advance();
      }
      if (isa<SelectInst>(i))
        return advance(numerical::evalSelect(a, b, f.range(keyOf(i->getOperand(2)))));
      auto op = cast<BinaryOperator>(i)->getOpcode();
      if (op == Instruction::Sub)
        if (auto d = f.delta(x, y))
          return advance(*d);
      if ((op == Instruction::Add || op == Instruction::Sub) && b.isSingleElement() &&
          !f.read(x).handle)
        return move(x, op == Instruction::Add ? b : numerical::negateRange(b));
      return advance(numerical::evalBinary(op, a, b));
    }
    auto *call = dyn_cast<CallInst>(i);
    // Old-style declarations may disagree with the call's type. Only a body
    // the thread enters needs its parameters to match the arguments.
    Function *fn = call ? ir::calledFunction(*call) : nullptr;
    if (race && call)
      for (unsigned a = 0; a < call->arg_size(); ++a)
        if (call->isByValArgument(a)) return false;
    if (!fn || call->hasOperandBundles() ||
        (race && llvm::any_of(fn->args(), [](Argument &a) { return a.hasByValAttr(); })))
      return false;
    auto name = fn->getName();
    // Zero bytes are no C11 mutex or condition: each needs its init call
    // first. In a program with such calls, refuse storage that cannot be told
    // to be a whole initialised global.
    if (ir::usesC11Sync(*fn->getParent()) &&
        (name.starts_with("pthread_mutex_") || name.starts_with("pthread_cond_"))) {
      auto *sync = call->arg_empty() ? nullptr : dyn_cast<GlobalVariable>(call->getArgOperand(0));
      auto valid = [&](GlobalVariable *g, bool init) {
        return g && ir::c11SyncType(g->getValueType()) && (init || c.initialized.lookup(g));
      };
      if (!valid(sync, name.ends_with("_init")) ||
          (name.contains("wait") &&
           !valid(dyn_cast<GlobalVariable>(call->getArgOperand(1)), false)))
        return false;
      if (name.ends_with("_init") && !c.initialized.lookup(sync))
        c.initialized.insert(sync, 1);
      if (name.ends_with("_destroy"))
        c.initialized.erase(sync);
    }
    // Destruction needs a separate lifecycle domain. A condition variable
    // reached only by these calls has no ordinary access to race with, once
    // its initialization precedes every creation.
    if (race && name.starts_with("pthread_cond_")) {
      auto *cond = call->arg_empty() ? nullptr : dyn_cast<GlobalVariable>(call->getArgOperand(0));
      if (!cond || cond->isThreadLocal() || !all_of(cond->users(), [&](User *u) {
            auto *user = dyn_cast<CallInst>(u);
            auto *target = user ? ir::calledFunction(*user) : nullptr;
            return target && ir::hasLibrarySemantics(*target) && user->getArgOperand(0) == cond &&
                   count(user->args(), cond) == 1 &&
                   is_contained<StringRef>({"pthread_cond_init", "pthread_cond_wait",
                                            "pthread_cond_signal", "pthread_cond_broadcast"},
                                           target->getName());
          }))
        return false;
      if (name == "pthread_cond_init")
        return call->arg_size() == 2 && isa<ConstantPointerNull>(call->getArgOperand(1)) &&
               !c.children.size() && advance();
    } else if (race && name == "pthread_mutex_destroy")
      return false;
    if (race && name == "pthread_exit" &&
        (call->arg_size() != 1 || !call->getArgOperand(0)->getType()->isPointerTy() ||
         !call->getType()->isVoidTy())) return false;
    if (race && name.starts_with("pthread_") && name != "pthread_exit" &&
        !call->getType()->isIntegerTy(32)) return false;
    if (race && (name == "__VERIFIER_atomic_begin" || name == "__VERIFIER_atomic_end") &&
        (!call->arg_empty() || !call->getType()->isVoidTy())) return false;
    // A race proof does not need the assertions to hold: a failing one ends
    // the program, as its body says.
    if ((name == "reach_error" && !(race && !fn->isDeclaration())) ||
        name == "__vereda_error_label")
      return false;
    if (race && fn->isDeclaration() && isAssertFail(name, call->arg_size()))
      return true;
    bool library = fn->isDeclaration() || fn->getMetadata("vereda.linked.model");
    if (library && name.starts_with("__VERIFIER_nondet_") && call->arg_empty())
      return advance();
    if (library && ir::assumeSignature(*call, *fn)) {
      Value *v = call->getArgOperand(0);
      if (auto *k = get(v).constant(i->getContext()))
        return k->isZero() || advance();
      while (isa<ZExtInst, SExtInst>(v))
        v = cast<Instruction>(v)->getOperand(0);
      if (auto *cmp = dyn_cast<ICmpInst>(v)) {
        auto before = f;
        if (!before.refine(*cmp, cmp->getPredicate(), id, f))
          return true;
      }
      return advance();
    }
    // The process ends: no thread takes another step.
    if (library && ir::endsProcess(name))
      return true;
    // The thread ends as if its start function returned.
    if (library && name == "pthread_exit" && c.atomic != id) {
      t.pc = nullptr;
      t.stack.clear();
      f.forgetFrame(id);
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
          (race && (!call->getArgOperand(3)->getType()->isPointerTy() ||
                    worker->arg_size() != 1 || !worker->getArg(0)->getType()->isPointerTy() ||
                    !worker->getReturnType()->isPointerTy())) ||
          !isa<ConstantPointerNull>(call->getArgOperand(1)) || c.children.lookup(call))
        return false;
      unsigned child = c.threads.size() + 1;
      c.children.insert(call, child);
      put(a, call);
      put(i, nullptr);
      t.pc = i->getNextNode();
      if (auto passed = get(call->getArgOperand(3));
          passed.range && worker->arg_size() && worker->getArg(0)->getType()->isPointerTy())
        f.set({child, worker->getArg(0)}, passed);
      c.threads.push_back({&worker->getEntryBlock().front(), {}});
      arrive(c, f);
      return true;
    }
    if (name == "pthread_join" && call->arg_size() == 2) {
      auto *site = get(call->getArgOperand(0)).handle;
      unsigned child = site ? c.children.lookup(site) : 0;
      if (!child || !isa<ConstantPointerNull>(call->getArgOperand(1)))
        return false;
      return c.threads[child - 1].pc || advance();
    }
    if ((name == "pthread_mutex_init" || name == "pthread_mutex_destroy") &&
        call->arg_size() == 1u + (name == "pthread_mutex_init")) {
      auto *m = dyn_cast<GlobalVariable>(call->getArgOperand(0));
      // Concurrent initialization needs lifecycle ordering from the SC ledger.
      if (race && c.children.size()) return false;
      // Only a free mutex may be (re)initialized or destroyed.
      if (!m || (race && !wholeMutex(*m)) || m->isThreadLocal() || !m->hasInitializer() ||
          !m->getInitializer()->isNullValue() || !m->getValueType()->isAggregateType() ||
          c.owners.lookup(m) ||
          (call->arg_size() == 2 && !isa<ConstantPointerNull>(call->getArgOperand(1))))
        return false;
      return advance();
    }
    bool attempt = name == "pthread_mutex_trylock";
    if (attempt || name == "pthread_mutex_lock" || name == "pthread_mutex_unlock" ||
        name == "pthread_cond_wait") {
      bool wait = name == "pthread_cond_wait";
      if (call->arg_size() != 1u + wait || (wait && !fn->getMetadata("vereda.linked.model")))
        return false;
      auto *m = dyn_cast<GlobalVariable>(call->getArgOperand(wait));
      if (!m || (race && !wholeMutex(*m)) || m->isThreadLocal() || !m->hasInitializer() || !m->getInitializer()->isNullValue() ||
          !m->getValueType()->isAggregateType())
        return false;
      if (attempt) {
        if (!call->getType()->isIntegerTy(32) || !ir::defaultMutex(*m))
          return false;
        bool busy = c.owners.lookup(m) != 0;
        if (!busy)
          c.owners.insert(m, id);
        // Linux EBUSY, matching the SC ledger. A failed attempt advances
        // the caller without acquiring or releasing the existing lock.
        return advance(ConstantInt::get(call->getType(), busy ? 16 : 0));
      }
      if (name == "pthread_mutex_unlock" || (wait && !t.waiting)) {
        if (c.owners.lookup(m) != id)
          return false;
        c.owners.erase(m);
        if (wait) {
          t.waiting = true;
          arrive(c, f);
          return true;
        }
      } else {
        if (c.owners.lookup(m))
          return true;
        c.owners.insert(m, id);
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

static bool invariantProof(Function &entry, bool race) {
  Proof proof(race);
  Module &m = *entry.getParent();
  if (!m.getModuleInlineAsm().empty() || m.getNamedGlobal("llvm.global_ctors") ||
      m.getNamedGlobal("llvm.global_dtors")) return false;
  for (auto &g : m.globals())
    if (g.isThreadLocal() || g.isExternallyInitialized()) return false;
  if (race) {
    for (auto &g : m.globals()) {
      auto *init = dyn_cast_or_null<ConstantInt>(g.hasInitializer() ? g.getInitializer() : nullptr);
      if (init && init->getBitWidth() <= 64)
        proof.domains[&g].insert(init->getZExtValue());
    }
    // A finite lattice: values only accumulate, and more than eight values
    // becomes top permanently. Copies propagate domains to a closed fixpoint;
    // known bits cover Boolean expressions and masked small enums.
    size_t discoveryBudget = 1'000'000;
    bool changed;
    do {
      changed = false;
      for (auto it = proof.domains.begin(); it != proof.domains.end();) {
        auto *g = it->first;
        auto domain = it->second;
        bool exact = true;
        for (auto *u : g->users()) {
          if (!discoveryBudget--) return false;
          if (auto *l = dyn_cast<LoadInst>(u); l && l->getPointerOperand() == g) continue;
          auto *store = dyn_cast<StoreInst>(u);
          // An exchange stores its operand whatever it reads.
          auto *swap = dyn_cast<AtomicRMWInst>(u);
          if (swap && swap->getOperation() != AtomicRMWInst::Xchg)
            swap = nullptr;
          Value *value = store ? store->getValueOperand() : swap ? swap->getValOperand() : nullptr;
          if (!value || (store ? store->getPointerOperand() : swap->getPointerOperand()) != g ||
              value->getType() != g->getValueType()) {
            exact = false;
            break;
          }
          auto *load = dyn_cast<LoadInst>(value);
          auto *source = load ? dyn_cast<GlobalVariable>(load->getPointerOperand()) : nullptr;
          if (source) {
            auto found = proof.domains.find(source);
            if (found == proof.domains.end()) { exact = false; break; }
            domain.insert(found->second.begin(), found->second.end());
          } else {
            auto bits = computeKnownBits(value, m.getDataLayout());
            APInt unknown = ~(bits.Zero | bits.One);
            if (unknown.popcount() > 3) { exact = false; break; }
            SmallVector<unsigned, 3> positions;
            for (unsigned n = 0; n < unknown.getBitWidth(); ++n)
              if (unknown[n]) positions.push_back(n);
            for (unsigned mask = 0; mask < (1u << positions.size()); ++mask) {
              APInt v = bits.One;
              for (unsigned n = 0; n < positions.size(); ++n)
                if (mask & (1u << n)) v.setBit(positions[n]);
              domain.insert(v.getZExtValue());
            }
          }
          if (domain.size() > 8) { exact = false; break; }
        }
        if (!exact) {
          it = proof.domains.erase(it);
          changed = true;
        } else {
          changed |= domain != it->second;
          it->second = std::move(domain);
          ++it;
        }
      }
    } while (changed);
    for (const auto &[g, domain] : proof.domains) {
      proof.finite.insert(g);
      for (auto *u : g->users())
        if (isa<LoadInst, AtomicRMWInst>(u))
          proof.finite.insert(u);
    }
    // Comparisons preserve the selected control alternative across branches.
    for (auto &f : m) for (auto &i : instructions(f))
      if (isa<ICmpInst>(i)) proof.finite.insert(&i);
  }
  Facts initial;
  for (auto &g : entry.getParent()->globals())
    if (g.hasInitializer() && isa<ConstantInt>(g.getInitializer()))
      initial.set({0, &g}, g.getInitializer());
  for (auto &fn : m) for (auto &i : instructions(fn)) {
    if (auto *l = dyn_cast<LoadInst>(&i))
      proof.recordCell(i, l->getPointerOperand(), l->getType(), initial);
    else if (auto *s = dyn_cast<StoreInst>(&i))
      proof.recordCell(i, s->getPointerOperand(), s->getValueOperand()->getType(), initial);
    else if (auto *r = dyn_cast<AtomicRMWInst>(&i))
      proof.recordCell(i, r->getPointerOperand(), r->getType(), initial);
    else if (auto *cas = dyn_cast<AtomicCmpXchgInst>(&i)) {
      proof.recordCell(i, cas->getPointerOperand(), cas->getCompareOperand()->getType(), initial);
      if (race)
        for (auto *u : cas->users())
          if (isa<ExtractValueInst>(u) && u->getType()->isIntegerTy(1))
            proof.finite.insert(u);
    }
  }
  Control root;
  root.threads.push_back({&entry.getEntryBlock().front(), {}});
  proof.arrive(root, initial);
  // A loop can keep nesting atomic sections. Even with balanced sections
  // the control product can dwarf the bounded walk. Limit the work copied
  // for enabled steps and never certify a partially explored product.
  size_t budget = race ? 40'000'000 : 4'000'000;
  std::optional<PointsTo> points;
  if (race) {
    points.emplace(entry);
    if (!points->valid()) return false;
  }
  while (!proof.pending.empty()) {
    if (proof.refused) return false;
    auto it = proof.pending.front();
    proof.pending.pop_front();
    it->second.queued = false;
    const auto &[control, state] = *it;
    const auto &facts = state.facts;
    if (race) {
      // A refusal is never a counterexample: the bounded search remains
      // responsible for reporting violations. Private allocas belong to the
      // dynamic thread, even when two threads execute the same function.
      struct Access { Value *pointer; bool write, atomic; };
      auto access = [](Instruction *i) -> std::optional<Access> {
        if (auto *l = dyn_cast_or_null<LoadInst>(i))
          return Access{l->getPointerOperand(), false, l->isAtomic()};
        if (auto *s = dyn_cast_or_null<StoreInst>(i))
          return Access{s->getPointerOperand(), true, s->isAtomic()};
        if (auto *cas = dyn_cast_or_null<AtomicCmpXchgInst>(i))
          return Access{cas->getPointerOperand(), true, true};
        if (auto *r = dyn_cast_or_null<AtomicRMWInst>(i))
          return Access{r->getPointerOperand(), true, true};
        return {};
      };
      for (unsigned a = 0; a < control.threads.size(); ++a) {
        auto x = access(control.threads[a].pc);
        if (!x) continue;
        for (unsigned b = 0; b < a; ++b) {
          auto y = access(control.threads[b].pc);
          if (!y || (!x->write && !y->write)) continue;
          // Atomic sections restrict scheduling, but a plain access poised
          // outside a section can still race with an access inside it.
          // Classify the owner's access as atomic without suppressing peers.
          if ((x->atomic || control.atomic == a + 1) &&
              (y->atomic || control.atomic == b + 1)) continue;
          auto left = proof.cells.find(control.threads[a].pc);
          auto right = proof.cells.find(control.threads[b].pc);
          if (left != proof.cells.end() && right != proof.cells.end() &&
              left->second.value == right->second.value &&
              left->second.component != right->second.component)
            continue;
          auto px = points->targets(x->pointer), py = points->targets(y->pointer);
          if (!px.complete || !py.complete) return false;
          for (auto *obj : px.objects)
            if (is_contained(py.objects, obj) && !isa<AllocaInst>(obj)) return false;
        }
      }
    }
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
  return !proof.refused;
}
bool threadInvariant(Function &entry) { return invariantProof(entry, false); }
bool protocolRaceInvariant(Function &entry) { return invariantProof(entry, true); }
} // namespace vereda::analysis
