#include "analysis/entry_ranges.h"
#include "analysis/cells.h"
#include "analysis/numerical.h"
#include <llvm/ADT/DenseSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <map>

using namespace llvm;
namespace vereda::analysis {
namespace {
// Compute a disjunction of simultaneous ranges at each block entry.
// Forget definitions inside the loop being ranked. This covers all finite
// exits from it without having to bound its iterations or assume progress.
// Only use the result after every edge is closed, including outer backedges.
static std::optional<std::vector<EntryFacts::Clause>>
entryRanges(Loop &loop, ArrayRef<Value *> inputs, function_ref<bool(Instruction &)> total) {
  using State = DenseMap<Value *, ConstantRange>;
  auto &f = *loop.getHeader()->getParent();
  if (inputs.empty() || !loop.getParentLoop() || f.getInstructionCount() > 128)
    return std::nullopt;
  for (auto &i : instructions(f)) {
    if (total(i))
      continue;
    if (!i.isShift() || !i.getType()->isIntegerTy() ||
        !isa<Instruction, Argument, ConstantInt>(i.getOperand(0)))
      return std::nullopt;
    auto *count = dyn_cast<ConstantInt>(i.getOperand(1));
    if (!count || count->getValue().uge(i.getType()->getIntegerBitWidth()))
      return std::nullopt;
  }

  // Project away unrelated recurrences such as a long-running counter.
  // An omitted operand is always read as the full range. Direct comparisons
  // may still refine a tracked operand on either outgoing edge.
  DenseSet<Value *> tracked;
  SmallVector<Value *> pending(inputs);
  while (!pending.empty()) {
    auto *v = pending.pop_back_val();
    if (!isa<Instruction, Argument>(v) || !loop.isLoopInvariant(v) ||
        !tracked.insert(v).second)
      continue;
    if (auto *i = dyn_cast<Instruction>(v))
      pending.append(i->op_begin(), i->op_end());
  }

  auto get = [](const State &state, Value *v) {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return ConstantRange(c->getValue());
    auto it = state.find(v);
    return it == state.end() ? ConstantRange::getFull(v->getType()->getIntegerBitWidth())
                             : it->second;
  };
  auto filter = [&](State &state, Value *condition, bool taken) {
    if (!get(state, condition).contains(APInt(1, taken)))
      return false;
    auto *cmp = dyn_cast<ICmpInst>(condition);
    if (!cmp || loop.contains(cmp))
      return true;
    auto pred = taken ? cmp->getPredicate() : cmp->getInversePredicate();
    for (unsigned k : {0u, 1u}) {
      auto *v = cmp->getOperand(k);
      auto allowed = ConstantRange::makeAllowedICmpRegion(pred, get(state, cmp->getOperand(1 - k)));
      auto range = get(state, v).intersectWith(allowed);
      if (range.isEmptySet())
        return false;
      if (tracked.contains(v))
        state.insert_or_assign(v, range);
      pred = CmpInst::getSwappedPredicate(pred);
    }
    return true;
  };
  auto evaluate = [&](const State &state, Instruction &i) {
    unsigned width = i.getType()->getIntegerBitWidth();
    if (auto *op = dyn_cast<BinaryOperator>(&i))
      return get(state, op->getOperand(0)).binaryOp(op->getOpcode(), get(state, op->getOperand(1)));
    if (auto *cast = dyn_cast<CastInst>(&i))
      return get(state, cast->getOperand(0)).castOp(cast->getOpcode(), width);
    if (auto *cmp = dyn_cast<ICmpInst>(&i)) {
      auto a = get(state, cmp->getOperand(0)), b = get(state, cmp->getOperand(1));
      if (a.icmp(cmp->getPredicate(), b))
        return ConstantRange(APInt(1, 1));
      if (a.icmp(cmp->getInversePredicate(), b))
        return ConstantRange(APInt(1, 0));
    }
    if (auto *sel = dyn_cast<SelectInst>(&i)) {
      auto result = ConstantRange::getEmpty(width);
      for (bool taken : {true, false}) {
        State arm = state;
        if (filter(arm, sel->getCondition(), taken))
          result = result.unionWith(get(arm, taken ? sel->getTrueValue() : sel->getFalseValue()));
      }
      return result;
    }
    return ConstantRange::getFull(width);
  };

  DenseMap<BasicBlock *, std::vector<State>> seen;
  SmallVector<std::pair<BasicBlock *, unsigned>> work;
  auto enqueue = [&](BasicBlock *block, State state) {
    auto &states = seen[block];
    if (!is_contained(states, state)) {
      work.emplace_back(block, states.size());
      states.push_back(std::move(state));
    }
  };
  enqueue(&f.getEntryBlock(), State{});
  unsigned budget = 1024;
  while (!work.empty()) {
    if (!budget--)
      return std::nullopt;
    auto [block, index] = work.pop_back_val();
    State state = seen[block][index];
    if (!loop.contains(block))
      for (auto &i : *block)
        if (!isa<PHINode>(i) && tracked.contains(&i))
          state.insert_or_assign(&i, evaluate(state, i));
    auto *term = block->getTerminator();
    for (unsigned k = 0; k < term->getNumSuccessors(); ++k) {
      State edge = state;
      if (auto *br = dyn_cast<CondBrInst>(term))
        if (!filter(edge, br->getCondition(), k == 0))
          continue;
      auto *dest = term->getSuccessor(k);
      State next = edge;
      if (!loop.contains(dest))
        for (auto &phi : dest->phis())
          if (tracked.contains(&phi))
            next.insert_or_assign(&phi, get(edge, phi.getIncomingValueForBlock(block)));
      enqueue(dest, std::move(next));
    }
  }

  std::vector<EntryFacts::Clause> ranges;
  for (const State &state : seen[loop.getHeader()]) {
    auto &clause = ranges.emplace_back();
    for (Value *v : inputs) {
      auto range = get(state, v);
      if (!range.isFullSet())
        clause.emplace_back(v, std::move(range));
    }
  }
  return ranges;
}

// The walker gives these calls fresh objects (possibly null). Free changes
// liveness only. Neither writes bytes of an existing object.
static bool heapCall(const CallBase &call) {
  auto *f = call.getCalledFunction();
  if (!f || !f->isDeclaration() || !isa<CallInst>(call) || call.hasOperandBundles())
    return false;
  if (f->getName() == "free")
    return call.getType()->isVoidTy() && call.arg_size() == 1 &&
           call.getArgOperand(0)->getType()->isPointerTy();
  return call.getType()->isPointerTy() &&
         ((f->getName() == "malloc" && call.arg_size() == 1) ||
          (f->getName() == "calloc" && call.arg_size() == 2)) &&
         all_of(call.args(), [](Value *v) { return v->getType()->isIntegerTy(); });
}

// Audit every destination together. A tracked integer cell cannot flow
// through a phi, select or pointer store because its own use audit rejects
// those edges. The same holds for the pointer slots audited below. Thus
// by induction on writes, each slot still contains an audited pointer at
// every reload, and indirect stores cannot clobber either kind of cell.
static bool separatedStores(SmallVectorImpl<Value *> &work) {
  SmallPtrSet<Value *, 32> seen;
  SmallPtrSet<GlobalVariable *, 8> slots;
  while (!work.empty()) {
    Value *p = work.pop_back_val();
    if (!seen.insert(p).second)
      continue;
    if (!p->getType()->isPointerTy() || p->getType()->getPointerAddressSpace())
      return false;
    if (isa<GlobalVariable, AllocaInst, ConstantPointerNull>(p))
      continue;
    if (auto *c = dyn_cast<CallBase>(p); c && heapCall(*c))
      continue;
    if (auto *g = dyn_cast<GEPOperator>(p)) {
      // Memory::advance changes only the offset, even on wraparound.
      work.push_back(g->getPointerOperand());
      continue;
    }
    if (auto *phi = dyn_cast<PHINode>(p)) {
      for (Value *v : phi->incoming_values())
        work.push_back(v);
      continue;
    }
    if (auto *sel = dyn_cast<SelectInst>(p)) {
      work.push_back(sel->getTrueValue());
      work.push_back(sel->getFalseValue());
      continue;
    }

    auto *load = dyn_cast<LoadInst>(p);
    if (!load || !load->isSimple())
      return false;
    auto *slot = load->getPointerOperand();
    auto *global = dyn_cast<GlobalVariable>(slot);
    auto *local = dyn_cast<AllocaInst>(slot);
    if (global) {
      if (!slots.insert(global).second)
        continue;
      if (!global->hasInitializer() || global->isExternallyInitialized() ||
          global->isThreadLocal() || global->getValueType() != p->getType() ||
          !isa<GlobalVariable, ConstantPointerNull>(global->getInitializer()))
        return false;
      work.push_back(global->getInitializer());
    } else if (!local || !local->isStaticAlloca() || local->isArrayAllocation() ||
               local->getAllocatedType() != p->getType())
      return false;

    bool initialized = global;
    for (User *u : slot->users()) {
      if (auto *l = dyn_cast<LoadInst>(u); l && l->isSimple() && l->getType() == p->getType())
        continue;
      auto *s = dyn_cast<StoreInst>(u);
      if (!s || !s->isSimple() || s->getPointerOperand() != slot ||
          s->getValueOperand() == slot || s->getValueOperand()->getType() != p->getType())
        return false;
      if (local && s->getParent()->isEntryBlock() &&
          (s->getParent() != load->getParent() || s->comesBefore(load)))
        initialized = true;
      // A GEP off a null base can become an integer address when spilled.
      // Admit only complete object pointers or null across a reload.
      auto *v = s->getValueOperand();
      if (!isa<GlobalVariable, AllocaInst, ConstantPointerNull, CallBase>(v))
        return false;
      work.push_back(v);
    }
    if (!initialized)
      return false;
  }
  return true;
}

} // namespace

// A finite monotone dataflow proof over SSA definitions and private
// constant-offset memory cells using a sign-partitioned ConstantRange domain
// {neg in [INT_MIN, 0), zero, pos in [1, INT_MAX]}. Partitioning by sign keeps
// non-zero invariants exact (joining +1 and -1 never invents 0), preserves
// exact arithmetic ranges on acyclic code, and widens any non-empty sign half
// directly to its sign boundary on growth without any magic delay threshold.
// Unknown producers supply the full domain. Never consult nowrap flags.
class EntrySigns {
  struct Domain {
    ConstantRange neg;
    ConstantRange pos;
    bool zero = false;

    static ConstantRange negAll(unsigned w) {
      return ConstantRange(APInt::getSignedMinValue(w), APInt(w, 0));
    }
    static ConstantRange posAll(unsigned w) {
      return w > 1 ? ConstantRange(APInt(w, 1), APInt::getSignedMinValue(w))
                   : ConstantRange::getEmpty(w);
    }
    static Domain empty(unsigned w) {
      return {ConstantRange::getEmpty(w), ConstantRange::getEmpty(w), false};
    }
    static Domain full(unsigned w) { return {negAll(w), posAll(w), true}; }
    static Domain fromRange(const ConstantRange &r) {
      unsigned w = r.getBitWidth();
      if (r.isEmptySet())
        return empty(w);
      return {r.intersectWith(negAll(w), ConstantRange::Signed),
              r.intersectWith(posAll(w), ConstantRange::Signed),
              r.contains(APInt(w, 0))};
    }
    bool isEmpty() const { return neg.isEmptySet() && !zero && pos.isEmptySet(); }
    bool operator==(const Domain &o) const {
      return zero == o.zero && neg == o.neg && pos == o.pos;
    }
    static ConstantRange joinHalf(const ConstantRange &a, const ConstantRange &b,
                                  const ConstantRange &limit, bool widen) {
      if (a.isEmptySet())
        return b;
      if (b.isEmptySet() || a.contains(b))
        return a;
      return widen ? limit : a.unionWith(b, ConstantRange::Signed);
    }
    static Domain join(const Domain &a, const Domain &b, bool widen) {
      unsigned w = a.neg.getBitWidth();
      return {joinHalf(a.neg, b.neg, negAll(w), widen),
              joinHalf(a.pos, b.pos, posAll(w), widen), a.zero || b.zero};
    }
    Domain intersect(const ConstantRange &guard) const {
      unsigned w = neg.getBitWidth();
      return {neg.intersectWith(guard, ConstantRange::Signed),
              pos.intersectWith(guard, ConstantRange::Signed),
              zero && guard.contains(APInt(w, 0))};
    }
    template <class Fn> void forEachPiece(Fn visit) const {
      if (!neg.isEmptySet())
        visit(neg);
      if (zero)
        visit(ConstantRange(APInt(neg.getBitWidth(), 0)));
      if (!pos.isEmptySet())
        visit(pos);
    }
  };

  DominatorTree &dt;
  DenseMap<Value *, Domain> values;
  DenseSet<Value *> unaudited;
  struct Cell {
    Value *root;
    int64_t offset = 0;
    Type *type = nullptr;
    SmallVector<StoreInst *> stores;
    SmallVector<LoadInst *> loads;
    Domain domain = Domain::empty(1);
    // A pre-store path disqualifies just the headers it reaches.
    SmallPtrSet<BasicBlock *, 2> unwrittenHeaders;
  };
  std::vector<Cell> cells;
  DenseMap<LoadInst *, unsigned> loadCell;

  // These modeled calls do not write program bytes. Lifetime starts on a
  // tracked local are admitted below only in the function entry block.
  static bool marker(const CallBase &call) {
    auto *f = call.getCalledFunction();
    return f && f->isDeclaration() &&
        (f->getName() == "__vereda_uninitialised" ||
         f->getIntrinsicID() == Intrinsic::lifetime_start ||
         f->getIntrinsicID() == Intrinsic::lifetime_end);
  }

  // Follow precisely the CFG paths on which no full-width store has
  // executed yet. A store cuts off that path, even if a different store
  // cuts off another path into the same join. A load in the cut block
  // still needs to follow the first store in instruction order.
  static bool initialized(Cell &cell, BasicBlock *entry, LoopInfo &li) {
    DenseMap<BasicBlock *, StoreInst *> first;
    for (StoreInst *s : cell.stores) {
      auto &store = first[s->getParent()];
      if (!store || s->comesBefore(store))
        store = s;
    }
    SmallPtrSet<BasicBlock *, 16> unwritten;
    SmallVector<BasicBlock *> work{entry};
    while (!work.empty()) {
      auto *block = work.pop_back_val();
      if (!unwritten.insert(block).second || first.count(block))
        continue;
      work.append(succ_begin(block), succ_end(block));
    }
    for (auto *block : unwritten)
      if (li.isLoopHeader(block))
        cell.unwrittenHeaders.insert(block);
    return all_of(cell.loads, [&](LoadInst *l) {
      auto *block = l->getParent();
      auto *s = first.lookup(block);
      return !unwritten.contains(block) || (s && s->comesBefore(l));
    });
  }

  // Audit the entire object, not just the target loop. Admit non-overlapping
  // constant-offset integer cells on globals and static allocas. Any escape,
  // overlapping access, atomic operation or callee store declines the object.
  // This is deliberately independent of alias-analysis guesses.
  void discover(Function &f, LoopInfo &li, function_ref<bool(Instruction &)> total) {
    const DataLayout &dl = f.getDataLayout();
    if (!f.getParent()->getModuleInlineAsm().empty())
      return;
    SmallVector<Value *> destinations;
    for (Function &fn : *f.getParent())
      for (Instruction &i : instructions(fn)) {
        if (auto *call = dyn_cast<CallBase>(&i)) {
          auto *callee = call->getCalledFunction();
          if (call->isInlineAsm() ||
              ((!callee || callee->isDeclaration()) && !total(i) && !marker(*call) &&
               !heapCall(*call)))
            return;
          continue;
        }
        if (!i.mayWriteToMemory())
          continue;
        auto *store = dyn_cast<StoreInst>(&i);
        if (!store)
          return;
        destinations.push_back(store->getPointerOperand());
      }
    if (!separatedStores(destinations))
      return;
    SmallVector<Value *> roots;
    for (GlobalVariable &g : f.getParent()->globals())
      if (!g.isThreadLocal() && !g.isExternallyInitialized())
        roots.push_back(&g);
    for (Instruction &i : instructions(f))
      if (auto *a = dyn_cast<AllocaInst>(&i); a && a->isStaticAlloca())
        roots.push_back(a);
    for (Value *root : roots) {
      if (root->getType()->getPointerAddressSpace())
        continue;
      std::optional<TypeSize> rootBytes;
      if (auto *g = dyn_cast<GlobalVariable>(root)) {
        if (!g->hasInitializer())
          continue;
        rootBytes = dl.getTypeAllocSize(g->getValueType());
      } else {
        rootBytes = cast<AllocaInst>(root)->getAllocationSize(dl);
      }
      if (!rootBytes || rootBytes->isScalable())
        continue;
      uint64_t totalSize = rootBytes->getFixedValue();

      // Map byte offset -> (type, loads, stores) for this root object.
      struct Slot {
        Type *type = nullptr;
        uint64_t bytes = 0;
        SmallVector<LoadInst *> loads;
        SmallVector<StoreInst *> stores;
      };
      std::map<int64_t, Slot> slots;
      SmallVector<std::pair<Value *, int64_t>, 8> work{{root, 0}};
      SmallPtrSet<Value *, 8> seen;
      SmallVector<CallBase *, 4> lifetimeStarts;
      bool valid = true;
      while (valid && !work.empty()) {
        auto [p, off] = work.pop_back_val();
        if (!seen.insert(p).second)
          continue;
        for (User *u : p->users()) {
          if (auto *g = dyn_cast<GEPOperator>(u)) {
            APInt delta(dl.getIndexTypeSizeInBits(g->getType()), 0);
            if (g->accumulateConstantOffset(dl, delta)) {
              work.push_back({cast<Value>(u), off + delta.getSExtValue()});
              continue;
            }
          }
          if (auto *c = dyn_cast<CallBase>(u); c && marker(*c) &&
              isa<AllocaInst>(root) && c->getFunction() == &f &&
              (c->getCalledFunction()->getIntrinsicID() != Intrinsic::lifetime_start ||
               c->getParent() == &f.getEntryBlock())) {
            if (c->getCalledFunction()->getIntrinsicID() == Intrinsic::lifetime_start)
              lifetimeStarts.push_back(c);
            continue;
          }
          Type *ty = nullptr;
          LoadInst *load = nullptr;
          StoreInst *store = nullptr;
          if (auto *l = dyn_cast<LoadInst>(u);
              l && l->getPointerOperand() == p && l->isSimple() && l->getFunction() == &f) {
            ty = l->getType();
            load = l;
          } else if (auto *s = dyn_cast<StoreInst>(u);
                     s && s->getPointerOperand() == p && s->isSimple() && s->getFunction() == &f) {
            ty = s->getValueOperand()->getType();
            store = s;
          }
          if (!ty || !ty->isIntegerTy() || off < 0) {
            valid = false;
            break;
          }
          TypeSize sz = dl.getTypeStoreSize(ty);
          if (sz.isScalable() || uint64_t(off) + sz.getFixedValue() > totalSize) {
            valid = false;
            break;
          }
          Slot &slot = slots[off];
          if (slot.type && slot.type != ty) {
            valid = false;
            break;
          }
          slot.type = ty;
          slot.bytes = sz.getFixedValue();
          if (load)
            slot.loads.push_back(load);
          if (store)
            slot.stores.push_back(store);
        }
      }
      if (!valid || slots.empty())
        continue;
      // Reject any overlapping cells within the object.
      uint64_t prevEnd = 0;
      for (const auto &[off, slot] : slots) {
        if (uint64_t(off) < prevEnd) {
          valid = false;
          break;
        }
        prevEnd = uint64_t(off) + slot.bytes;
      }
      if (!valid)
        continue;
      for (auto &[off, slot] : slots) {
        if (slot.loads.empty())
          continue;
        if (!all_of(lifetimeStarts, [&](CallBase *c) {
              return all_of(slot.stores, [&](StoreInst *s) { return dt.dominates(c, s); });
            }))
          continue;
        unsigned w = slot.type->getIntegerBitWidth();
        Cell cell{root, off, slot.type, std::move(slot.stores), std::move(slot.loads),
                  Domain::empty(w), {}};
        if (auto *g = dyn_cast<GlobalVariable>(root)) {
          Constant *init = analysis::initialField(*g, uint64_t(off), slot.type);
          if (!init)
            continue;
          cell.domain = possible(init);
        } else {
          if (!initialized(cell, &f.getEntryBlock(), li))
            continue;
        }
        for (LoadInst *l : cell.loads)
          loadCell[l] = cells.size();
        cells.push_back(std::move(cell));
      }
    }
  }

  Domain possible(Value *v) const {
    unsigned w = v->getType()->getIntegerBitWidth();
    if (auto *c = dyn_cast<ConstantInt>(v))
      return Domain::fromRange(ConstantRange(c->getValue()));
    if (isa<Instruction>(v)) {
      auto it = values.find(v);
      return it == values.end() ? Domain::empty(w) : it->second;
    }
    return Domain::full(w);
  }

  std::optional<ConstantRange> guardRange(Value *v, ICmpInst *cmp, bool taken) const {
    if (!cmp || unaudited.contains(v))
      return std::nullopt;
    bool swapped = cmp->getOperand(1) == v;
    if (cmp->getOperand(swapped ? 1 : 0) != v)
      return std::nullopt;
    auto *c = dyn_cast<ConstantInt>(cmp->getOperand(swapped ? 0 : 1));
    if (!c)
      return std::nullopt;
    auto pred = swapped ? cmp->getSwappedPredicate() : cmp->getPredicate();
    return ConstantRange::makeExactICmpRegion(
        taken ? pred : CmpInst::getInversePredicate(pred), c->getValue());
  }

  Domain filtered(Value *v, ICmpInst *cmp, bool taken) const {
    Domain d = possible(v);
    if (d.isEmpty())
      return d;
    if (auto g = guardRange(v, cmp, taken))
      return d.intersect(*g);
    return d;
  }

  // A branch testing this very SSA value constrains it on its taken
  // edge and at uses dominated by that edge. The definition dominates
  // the test, so re-executing the definition en route to such a use
  // would require passing the test again. Guard facts alone never transfer to a reload.
  Domain at(Value *v, BasicBlock *block, BasicBlock *to = nullptr) const {
    Domain d = possible(v);
    if (!isa<Instruction, Argument>(v) || unaudited.contains(v) || d.isEmpty())
      return d;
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
            if (auto g = guardRange(v, cmp, edge == 0))
              d = d.intersect(*g);
        }
      }
    }
    return d;
  }

  Domain transfer(Instruction *inst) const {
    unsigned w = inst->getType()->getIntegerBitWidth();
    if (auto *load = dyn_cast<LoadInst>(inst)) {
      auto it = loadCell.find(load);
      return it == loadCell.end() ? Domain::full(w) : cells[it->second].domain;
    }
    if (auto *phi = dyn_cast<PHINode>(inst)) {
      Domain result = Domain::empty(w);
      for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
        result = Domain::join(
            result, at(phi->getIncomingValue(i), phi->getIncomingBlock(i), phi->getParent()),
            /*widen=*/false);
      return result;
    }
    if (auto *s = dyn_cast<SelectInst>(inst)) {
      auto *cmp = dyn_cast<ICmpInst>(s->getCondition());
      return Domain::join(filtered(s->getTrueValue(), cmp, true),
                          filtered(s->getFalseValue(), cmp, false), /*widen=*/false);
    }
    if (auto *cast = dyn_cast<CastInst>(inst);
        cast && isa<TruncInst, ZExtInst, SExtInst>(cast)) {
      Domain result = Domain::empty(w);
      possible(cast->getOperand(0)).forEachPiece([&](const ConstantRange &x) {
        result = Domain::join(
            result, Domain::fromRange(analysis::numerical::evalCast(cast->getOpcode(), x, w)),
            /*widen=*/false);
      });
      return result;
    }
    if (auto *bin = dyn_cast<BinaryOperator>(inst)) {
      Domain result = Domain::empty(w);
      Domain lhs = possible(bin->getOperand(0)), rhs = possible(bin->getOperand(1));
      lhs.forEachPiece([&](const ConstantRange &x) {
        rhs.forEachPiece([&](const ConstantRange &y) {
          result = Domain::join(
              result,
              Domain::fromRange(analysis::numerical::evalBinary(bin->getOpcode(), x, y)),
              /*widen=*/false);
        });
      });
      return result;
    }
    return Domain::full(w);
  }

public:
  EntrySigns(DominatorTree &dt, LoopInfo &li, function_ref<bool(Instruction &)> total)
      : dt(dt) {
    discover(*dt.getRoot()->getParent(), li, total);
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
    DenseMap<StoreInst *, Cell *> destinations;
    auto update = [&](StoreInst *s, Cell &cell) {
      Value *value = s->getValueOperand();
      unsigned w = value->getType()->getIntegerBitWidth();
      Domain incoming =
          unaudited.contains(value) ? Domain::full(w) : at(value, s->getParent());
      if (incoming.isEmpty())
        return;
      Domain next = Domain::join(cell.domain, incoming, /*widen=*/true);
      if (next != cell.domain) {
        cell.domain = next;
        work.append(cell.loads.begin(), cell.loads.end());
      }
    };
    for (Cell &cell : cells)
      for (StoreInst *s : cell.stores) {
        destinations[s] = &cell;
        update(s, cell);
      }
    while (!work.empty()) {
      Instruction *i = work.pop_back_val();
      unsigned w = i->getType()->getIntegerBitWidth();
      Domain now = transfer(i);
      auto [it, fresh] = values.try_emplace(i, Domain::empty(w));
      Domain next = Domain::join(it->second, now, /*widen=*/true);
      if (next == it->second)
        continue;
      it->second = next;
      for (User *u : i->users()) {
        if (auto *use = dyn_cast<Instruction>(u); use && use->getType()->isIntegerTy())
          work.push_back(use);
        if (auto *store = dyn_cast<StoreInst>(u))
          if (Cell *cell = destinations.lookup(store))
            update(store, *cell);
      }
    }
  }

  EntryFacts facts(Loop &loop, bool prefix, function_ref<bool(Instruction &)> total) const {
    EntryFacts result;
    BasicBlock *header = loop.getHeader();
    auto signs = [](const Domain &d) {
      // Empty domains impose no constraint on the encoded transition.
      return d.isEmpty() ? EntryFacts::Signs{true, true, true}
                         : EntryFacts::Signs{!d.neg.isEmptySet(), d.zero, !d.pos.isEmptySet()};
    };
    // The cell invariant holds at a header only after initialization. Locals
    // allocated or initialized inside the target are not pre-state facts.
    for (const Cell &cell : cells) {
      if (auto *a = dyn_cast<AllocaInst>(cell.root))
        if (!dt.dominates(a, header) || cell.unwrittenHeaders.contains(header))
          continue;
      result.cells.push_back({cell.root, cell.offset, cell.type, signs(cell.domain)});
    }
    unsigned index = 0;
    for (PHINode &phi : header->phis()) {
      if (phi.getType()->isIntegerTy())
        result.phis.emplace_back(index, signs(possible(&phi)));
      ++index;
    }
    // Only the scalar walk keeps outside inputs as stable fresh bindings.
    if (prefix)
      return result;
    DenseSet<Value *> seen;
    SmallVector<Value *> inputs;
    for (BasicBlock *b : loop.blocks())
      for (Instruction &i : *b)
        for (Value *v : i.operands())
          if (v->getType()->isIntegerTy() && isa<Instruction, Argument>(v) &&
              loop.isLoopInvariant(v) && dt.dominates(v, header->getTerminator()) &&
              seen.insert(v).second) {
            result.inputs.emplace_back(v, signs(at(v, header)));
            inputs.push_back(v);
          }
    result.ranges = entryRanges(loop, inputs, total);
    return result;
  }
};

std::shared_ptr<const EntrySigns>
entrySigns(DominatorTree &dt, LoopInfo &li, function_ref<bool(Instruction &)> total) {
  return std::make_shared<EntrySigns>(dt, li, total);
}

EntryFacts entryFacts(const EntrySigns &signs, Loop &loop, bool prefix,
                      function_ref<bool(Instruction &)> total) {
  return signs.facts(loop, prefix, total);
}
} // namespace vereda::analysis
