#include "walker/ranking.h"
#include "walker/synthesis.h"
#include "ir/callee.h"
#include "ir/recurrent.h"
#include "util/assert.h"
#include "analysis/loops.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <algorithm>
#include <optional>

using namespace llvm;
namespace vereda::walker {

namespace {
// Compute a disjunction of simultaneous ranges at each block entry.
// Forget definitions inside the loop being ranked. This covers all finite
// exits from it without having to bound its iterations or assume progress.
// Only use the result after every edge is closed, including outer backedges.
static void entryRanges(Loop &loop, Transition &tr, encode::Encoder &enc,
                        ArrayRef<Value *> inputs, function_ref<bool(Instruction &)> total) {
  using State = DenseMap<Value *, ConstantRange>;
  auto &f = *loop.getHeader()->getParent();
  if (inputs.empty() || !loop.getParentLoop() || f.getInstructionCount() > 128)
    return;
  for (auto &i : instructions(f)) {
    if (total(i))
      continue;
    if (!i.isShift() || !i.getType()->isIntegerTy() ||
        !isa<Instruction, Argument, ConstantInt>(i.getOperand(0)))
      return;
    auto *count = dyn_cast<ConstantInt>(i.getOperand(1));
    if (!count || count->getValue().uge(i.getType()->getIntegerBitWidth()))
      return;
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
      return;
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

  auto &t = enc.terms();
  auto invariant = t.boolean(false);
  for (const State &state : seen[loop.getHeader()]) {
    auto clause = t.boolean(true);
    for (auto *v : inputs) {
      auto range = get(state, v);
      if (range.isFullSet())
        continue;
      auto x = enc.bound(v);
      if (x && x.isBool())
        x = t.ite(x, t.bv(1, 1), t.bv(0, 1));
      if (!x || !x.isBV())
        continue;
      auto lo = t.bv(range.getLower());
      auto size = t.bv(range.getUpper() - range.getLower());
      clause = t.land(clause, t.ult(t.sub(x, lo), size));
    }
    invariant = t.lor(invariant, clause);
  }
  tr.next = t.land(tr.next, invariant);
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

// A finite dataflow proof over SSA definitions. A bit denotes a possible
// sign of *any* dynamic instance, including later enclosing iterations.
// Start with no instances and add signs until every incoming edge and
// transfer is closed. Thus induction on the executed instructions covers
// every visit, even for mutually recursive phis. Unknown producers (in
// particular unaudited loads and calls) supply all signs. Never consult nowrap flags.
class EntrySigns {
  enum : unsigned { Negative = 1, Zero = 2, Positive = 4, All = 7 };
  DominatorTree &dt;
  DenseMap<Value *, unsigned> signs;
  DenseSet<Value *> unaudited;
  struct Cell {
    Value *root;
    Type *type;
    SmallVector<StoreInst *> stores;
    SmallVector<LoadInst *> loads;
    unsigned mask = 0;
    // A pre-store path disqualifies just the headers it reaches.
    SmallPtrSet<BasicBlock *, 2> unwrittenHeaders;
  };
  SmallVector<Cell> cells;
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

  // Audit the entire object, not just the target loop. Only one full-width
  // integer cell is admitted; every derived address must have offset zero.
  // Any escape, overlapping access, atomic operation or callee store declines
  // the object. This is deliberately independent of alias-analysis guesses.
  void discover(Function &f, LoopInfo &li, function_ref<bool(Instruction &)> total) {
    const DataLayout &dl = f.getDataLayout();
    if (!f.getParent()->getModuleInlineAsm().empty())
      return;
    SmallVector<Value *> destinations;
    // An address need not escape for a forged or otherwise opaque pointer
    // to designate it. Account for every module write as well as every use
    // of the candidate root. Other stores must have known provenance;
    // callees are covered by inspecting their bodies, never by attributes.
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
      Cell cell{root, nullptr, {}, {}, 0, {}};
      SmallVector<Value *> work{root};
      SmallPtrSet<Value *, 8> seen;
      bool valid = !root->getType()->getPointerAddressSpace();
      while (valid && !work.empty()) {
        Value *p = work.pop_back_val();
        if (!seen.insert(p).second)
          continue;
        for (User *u : p->users()) {
          if (auto *g = dyn_cast<GEPOperator>(u)) {
            APInt offset(dl.getIndexTypeSizeInBits(g->getType()), 0);
            if (g->accumulateConstantOffset(dl, offset) && offset.isZero()) {
              work.push_back(cast<Value>(u));
              continue;
            }
          }
          if (auto *c = dyn_cast<CallBase>(u); c && marker(*c) &&
              isa<AllocaInst>(root) && c->getFunction() == &f &&
              (c->getCalledFunction()->getIntrinsicID() != Intrinsic::lifetime_start ||
               c->getParent() == &f.getEntryBlock()))
            continue;
          Type *ty = nullptr;
          if (auto *l = dyn_cast<LoadInst>(u);
              l && l->getPointerOperand() == p && l->isSimple() && l->getFunction() == &f) {
            ty = l->getType();
            cell.loads.push_back(l);
          } else if (auto *s = dyn_cast<StoreInst>(u);
                     s && s->getPointerOperand() == p && s->isSimple() && s->getFunction() == &f) {
            ty = s->getValueOperand()->getType();
            cell.stores.push_back(s);
          }
          if (!ty || !ty->isIntegerTy() || (cell.type && cell.type != ty)) {
            valid = false;
            break;
          }
          cell.type = ty;
        }
      }
      if (!valid || cell.loads.empty())
        continue;
      if (!all_of(seen, [&](Value *p) {
            return all_of(p->users(), [&](User *u) {
              auto *c = dyn_cast<CallBase>(u);
              return !c || !c->getCalledFunction() ||
                     c->getCalledFunction()->getIntrinsicID() != Intrinsic::lifetime_start ||
                     all_of(cell.stores, [&](StoreInst *s) { return dt.dominates(c, s); });
            });
          }))
        continue;
      auto bytes = dl.getTypeStoreSize(cell.type);
      if (auto *g = dyn_cast<GlobalVariable>(root)) {
        if (dl.getTypeAllocSize(g->getValueType()) != bytes || !g->hasInitializer() ||
            g->getInitializer()->getType() != cell.type)
          continue;
        cell.mask = possible(g->getInitializer());
      } else {
        auto *a = cast<AllocaInst>(root);
        if (a->getAllocationSize(dl) != std::optional<TypeSize>(bytes) ||
            !initialized(cell, &f.getEntryBlock(), li))
          continue;
      }
      for (LoadInst *l : cell.loads)
        loadCell[l] = cells.size();
      cells.push_back(std::move(cell));
    }
  }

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

  unsigned filtered(Value *v, ICmpInst *cmp, bool taken) const {
    unsigned mask = possible(v);
    if (!cmp || unaudited.contains(v))
      return mask;
    bool swapped = cmp->getOperand(1) == v;
    if (cmp->getOperand(swapped ? 1 : 0) != v)
      return mask;
    auto *c = dyn_cast<ConstantInt>(cmp->getOperand(swapped ? 0 : 1));
    if (!c)
      return mask;
    auto pred = swapped ? cmp->getSwappedPredicate() : cmp->getPredicate();
    return mask & classify(ConstantRange::makeExactICmpRegion(
        taken ? pred : CmpInst::getInversePredicate(pred), c->getValue()));
  }

  // A branch testing this very SSA value constrains it on its taken
  // edge and at uses dominated by that edge. The definition dominates
  // the test, so re-executing the definition en route to such a use
  // would require passing the test again. Guard facts alone never transfer to a reload.
  unsigned at(Value *v, BasicBlock *block, BasicBlock *to = nullptr) const {
    unsigned mask = possible(v);
    if (!isa<Instruction, Argument>(v) || unaudited.contains(v))
      return mask;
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
            mask &= filtered(v, cmp, edge == 0);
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
    if (auto *load = dyn_cast<LoadInst>(inst)) {
      auto it = loadCell.find(load);
      return it == loadCell.end() ? All : cells[it->second].mask;
    }
    if (auto *phi = dyn_cast<PHINode>(inst)) {
      for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
        result |= at(phi->getIncomingValue(i), phi->getIncomingBlock(i), phi->getParent());
      return result;
    }
    if (auto *s = dyn_cast<SelectInst>(inst)) {
      // Each operand is used only under its own condition. As with a
      // branch, filter only the tested SSA value, never a related reload.
      auto *cmp = dyn_cast<ICmpInst>(s->getCondition());
      return filtered(s->getTrueValue(), cmp, true) |
             filtered(s->getFalseValue(), cmp, false);
    }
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
  EntrySigns(DominatorTree &dt, LoopInfo &li, function_ref<bool(Instruction &)> total)
      : dt(dt) {
    discover(*dt.getRoot()->getParent(), li, total);
    // Preserve the guard audit through the full dependency graph, including
    // phi cycles. Simple loads remain audited roots; tracked cells additionally
    // require the whole-object audit above.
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
    // Memory and SSA form one finite monotone system. A changed store value
    // wakes every read of its cell, including reads preceding it in the CFG.
    // The dominance filters are fixed. Only the sign of the stored SSA
    // value can change, so evaluate each store once and on its value's updates.
    DenseMap<StoreInst *, Cell *> destinations;
    auto update = [&](StoreInst *s, Cell &cell) {
      Value *value = s->getValueOperand();
      unsigned mask = unaudited.contains(value) ? All : at(value, s->getParent());
      if (mask & ~cell.mask) {
        cell.mask |= mask;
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
      unsigned added = transfer(i) & ~signs.lookup(i);
      if (!added)
        continue;
      signs[i] |= added;
      for (User *u : i->users()) {
        if (auto *use = dyn_cast<Instruction>(u); use && use->getType()->isIntegerTy())
          work.push_back(use);
        if (auto *store = dyn_cast<StoreInst>(u))
          if (Cell *cell = destinations.lookup(store))
            update(store, *cell);
      }
    }
  }

  void constrain(Loop &loop, Transition &tr, encode::Encoder &enc,
                 memory::Memory &mem, bool prefix, function_ref<bool(Instruction &)> total) const {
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
    // The cell invariant holds at a header only after initialization. Locals
    // allocated or initialized inside the target are not pre-state facts.
    for (const Cell &cell : cells) {
      if (auto *a = dyn_cast<AllocaInst>(cell.root))
        if (!dt.dominates(a, header) || cell.unwrittenHeaders.contains(header))
          continue;
      auto p = isa<GlobalVariable>(cell.root) ? mem.globalIfAny(cast<GlobalVariable>(cell.root)) :
                                              enc.bound(cell.root);
      if (p) {
        auto state = tr.preMem;
        restrict(cell.mask, mem.load(state, p, cell.type));
      }
    }
    unsigned index = 0;
    for (PHINode &phi : header->phis())
      restrict(possible(&phi), tr.pre[index++]);
    // Only the scalar walk keeps outside inputs as stable fresh bindings.
    if (prefix)
      return;
    DenseSet<Value *> seen;
    SmallVector<Value *> inputs;
    for (BasicBlock *b : loop.blocks())
      for (Instruction &i : *b)
        for (Value *v : i.operands())
          if (v->getType()->isIntegerTy() && isa<Instruction, Argument>(v) &&
              loop.isLoopInvariant(v) && dt.dominates(v, header->getTerminator()) &&
              seen.insert(v).second) {
            restrict(at(v, header), enc.bound(v));
            inputs.push_back(v);
          }
    entryRanges(loop, tr, enc, inputs, total);
  }
};

namespace {
static bool sameObject(ICmpInst *cmp) {
  // Do not let an order chosen for laying out unrelated allocations
  // become an invariant of the program. Require one fixed object for
  // both operands, following all arms of recurrent pointers.
  SmallVector<Value *> work{cmp->getOperand(0), cmp->getOperand(1)};
  SmallPtrSet<Value *, 8> seen;
  Value *base = nullptr;
  while (!work.empty()) {
    Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    if (v->getType()->getPointerAddressSpace())
      return false;
    if (auto *g = dyn_cast<GEPOperator>(v))
      work.push_back(g->getPointerOperand());
    else if (auto *phi = dyn_cast<PHINode>(v))
      for (Value *x : phi->incoming_values())
        work.push_back(x);
    else if (auto *sel = dyn_cast<SelectInst>(v)) {
      work.push_back(sel->getTrueValue());
      work.push_back(sel->getFalseValue());
    } else if (isa<GlobalVariable, AllocaInst>(v) && (!base || base == v))
      base = v;
    else
      return false;
  }
  return base != nullptr;
}

// An instruction in unreachable IR can have a cyclic pointer definition.
static Value *addressBase(Value *v) {
  SmallPtrSet<Value *, 8> seen;
  while (auto *g = dyn_cast<GEPOperator>(v)) {
    if (!seen.insert(v).second)
      return nullptr;
    v = g->getPointerOperand();
  }
  return v;
}

// External abort and libc assertion failures end a path. A definition
// must return through the ordinary call machinery.
static bool finiteExit(Instruction *i) {
  auto *c = dyn_cast_or_null<CallInst>(i);
  Function *f = c ? c->getCalledFunction() : nullptr;
  return f && f->isDeclaration() &&
         ((f->getName() == "abort" && c->arg_empty()) || isAssertFail(f->getName(), c->arg_size())) &&
         c->getType()->isVoidTy() && !f->isVarArg() &&
         !c->hasOperandBundles() && c->getCallingConv() == CallingConv::C &&
         f->getCallingConv() == CallingConv::C;
}

static bool supportedBody(Loop &loop, Function &entry, const Value *byteBase,
                          function_ref<bool(Instruction &)> total,
                          SmallVectorImpl<Function *> *prefixHelpers = nullptr) {
  // Additional state is read through the ordinary byte memory, including
  // writes through different aliases and calls. Only admit fixed object
  // roots, scalar accesses and fully inspected, nonrecursive callees.
  SmallVector<Function *> helpers;
  SmallPtrSet<Function *, 8> visited;
  auto supported = [&](Instruction &i) {
    if (total(i))
      return true;
    if (isa<UnreachableInst>(i))
      return finiteExit(i.getPrevNode());
    if (finiteExit(&i))
      return true;
    // The entry walk starts with fresh memory. Only admit integer helpers.
    if (prefixHelpers) {
      auto *call = dyn_cast<CallInst>(&i);
      if (!call || !call->getCalledFunction() ||
          any_of(call->args(), [](Value *v) { return !v->getType()->isIntegerTy(); }))
        return false;
    }
    // A pointer argument cannot alias a fresh alloca in this activation.
    // For any other opaque base require a single address space. Decline
    // comparisons or calls that could observe the identity of the root.
    if (byteBase) {
      if (!isa<GetElementPtrInst, LoadInst, StoreInst>(i))
        return false;
      for (Value *v : i.operands()) {
        if (!v->getType()->isPointerTy())
          continue;
        v = addressBase(v);
        if (!v || (v != byteBase && !(isa<Argument>(byteBase) && isa<AllocaInst>(v))))
          return false;
      }
    }
    // Reject undefined operands, pointer casts and other constant
    // expressions outside this audit. GEP constant expressions carry
    // only a global and integer indices.
    for (Value *v : i.operands()) {
      if (isa<Instruction, Argument, ConstantInt, GlobalVariable, Function, BasicBlock>(v))
        continue;
      auto *g = dyn_cast<GEPOperator>(v);
      if (!g || !isa<GlobalVariable>(g->getPointerOperand()) || !g->hasAllConstantIndices())
        return false;
    }
    if (auto *c = dyn_cast<CallInst>(&i)) {
      auto *f = c->getCalledFunction();
      if (!f || f == &entry || f->isDeclaration() || f->isVarArg() || c->hasOperandBundles() ||
          c->getCallingConv() != CallingConv::C || f->getCallingConv() != CallingConv::C ||
          (!c->getType()->isIntegerTy() && !c->getType()->isVoidTy()))
        return false;
      for (auto [index, arg] : enumerate(f->args()))
        if ((!arg.getType()->isIntegerTy() && !arg.getType()->isPointerTy()) ||
            arg.hasPassPointeeByValueCopyAttr() || c->paramHasAttr(index, Attribute::ByVal))
          return false;
      if (visited.insert(f).second)
        helpers.push_back(f);
      return true;
    }
    if (auto *cmp = dyn_cast<ICmpInst>(&i);
        cmp && cmp->getOperand(0)->getType()->isPointerTy()) {
      return sameObject(cmp);
    }
    if (auto *l = dyn_cast<LoadInst>(&i))
      return l->isSimple() && l->getType()->isIntegerTy() && !l->getPointerAddressSpace();
    if (auto *w = dyn_cast<StoreInst>(&i))
      return w->isSimple() && w->getValueOperand()->getType()->isIntegerTy() &&
             !w->getPointerAddressSpace();
    return isa<PHINode, SelectInst, GetElementPtrInst>(i) && i.getType()->isPointerTy() &&
           !i.getType()->getPointerAddressSpace();
  };
  if (prefixHelpers ? !all_of(instructions(entry), supported)
                    : !all_of(loop.blocks(), [&](BasicBlock *b) { return all_of(*b, supported); }))
    return false;
  // Prover audits all reachable calls for recursion. Also require the
  // local call graph to be acyclic for standalone ranking clients.
  DenseMap<Function *, unsigned> degree;
  for (size_t i = 0; i < helpers.size(); ++i) {
    Function *f = helpers[i];
    LoopInfo loops{DominatorTree(*f)};
    ReversePostOrderTraversal<Function *> order(f);
    if (!loops.empty() || containsIrreducibleCFG<BasicBlock *>(order, loops) ||
        !all_of(instructions(f), supported))
      return false;
    for (Instruction &inst : instructions(f))
      if (auto *call = dyn_cast<CallInst>(&inst); call && visited.contains(call->getCalledFunction()))
        ++degree[call->getCalledFunction()];
  }
  SmallVector<Function *> ready;
  for (Function *f : helpers)
    if (!degree.lookup(f))
      ready.push_back(f);
  SmallVector<Function *> order;
  while (!ready.empty()) {
    Function *f = ready.pop_back_val();
    if (prefixHelpers)
      order.push_back(f);
    visited.erase(f);
    for (Instruction &inst : instructions(f))
      if (auto *call = dyn_cast<CallInst>(&inst); call && visited.contains(call->getCalledFunction()))
        if (!--degree[call->getCalledFunction()])
          ready.push_back(call->getCalledFunction());
  }
  if (!prefixHelpers || !visited.empty())
    return visited.empty();
  // The prefix audit excludes memory and undefined inputs. In reverse
  // call order mark straight-line computations whose callees are also
  // deterministic. A nondet, assumption or abort excludes every caller.
  SmallPtrSet<Function *, 8> pure;
  for (Function *f : reverse(order)) {
    if (f->size() != 1 || !f->getReturnType()->isIntegerTy() ||
        !isa<ReturnInst>(f->front().getTerminator()))
      continue;
    if (all_of(f->front(), [&](Instruction &i) {
          auto *c = dyn_cast<CallInst>(&i);
          return !c || pure.contains(c->getCalledFunction());
        })) {
      pure.insert(f);
      prefixHelpers->push_back(f);
    }
  }
  return true;
}

// A changing step can first drive the counter the wrong way. Try a
// phase ending when the step is positive and has room to grow for as
// long as the counter can keep falling. For example, if x' = x - d and
// d' = d + 1 then x + 2*d cannot increase once d >= 2. Widen only the
// certificate. All updates in tr still have their machine widths.
static bool changingStepRank(Loop &loop, const Transition &tr, encode::Terms &t,
                             RankQuery query) {
  using encode::Term;
  SmallVector<PHINode *> phis;
  for (auto &phi : loop.getHeader()->phis())
    phis.push_back(&phi);
  auto *entry = loop.getLoopPreheader();
  std::vector<APInt> unused;
  for (unsigned i = 0; i < tr.pre.size(); ++i) {
    Term x = tr.pre[i], y = tr.post[i], lhs, step;
    if (!x.isBV() || x.width() < 4 || x == y)
      continue;
    bool add = t.isAdd(y, lhs, step);
    if (!add && !t.isSub(y, lhs, step))
      continue;
    if (add && step == x)
      std::swap(lhs, step);
    if (lhs != x || step == x)
      continue;
    // Follow a rotation of step variables, e.g. a' = b + 1, b' = a + 1.
    // These matches propose candidates only. Check the whole relation.
    SmallVector<unsigned, 4> steps;
    Term d = step;
    bool reverse = false;
    while (steps.size() < 8) {
      auto pos = llvm::find(tr.pre, d);
      if (pos == tr.pre.end())
        break;
      unsigned j = pos - tr.pre.begin();
      Term a, b;
      if (!t.isAdd(tr.post[j], a, b))
        break;
      if (t.constant(a))
        std::swap(a, b);
      auto *c = t.constant(b);
      if (!c || c->isZero())
        break;
      reverse = c->isNegative();
      steps.push_back(j);
      d = a;
      if (d == step)
        break;
    }
    if (steps.empty() || d != step)
      continue;
    auto orient = [&](Term v) { return reverse ? t.bvnot(v) : v; };
    if (add != reverse) {
      x = t.bvnot(x);
      y = t.bvnot(y);
    }
    unsigned w = x.width();
    APInt initial(w, 2);
    if (steps.size() > 1) {
      // For coupled steps we need the second phase on every entry.
      if (!entry || !all_of(steps, [&](unsigned j) {
            if (j >= phis.size() || !phis[j]->getType()->isIntegerTy(w))
              return false;
            auto *v = dyn_cast<ConstantInt>(phis[j]->getIncomingValueForBlock(entry));
            if (!v)
              return false;
            APInt start = reverse ? ~v->getValue() : v->getValue();
            if (start.slt(2))
              return false;
            initial = APIntOps::smax(initial, start);
            return true;
          }))
        continue;
    }
    // x is at most signed_max, so every initial step in [2, initial]
    // satisfies this envelope for any x. Two extra bits cover x + 2*d.
    Term cap = t.bv(APInt::getSignedMaxValue(w).sext(w + 2) + initial.sext(w + 2) * 2);
    Term two = t.bv(2, w);
    auto phase = [&](Term counter, ArrayRef<Term> state) {
      Term ok = t.boolean(true);
      for (unsigned j : steps) {
        Term delta = orient(state[j]);
        Term wide = t.sext(delta, 2);
        Term sum = t.add(t.sext(counter, 2), t.add(wide, wide));
        ok = t.land(ok, t.land(t.sle(two, delta), t.sle(sum, cap)));
      }
      return ok;
    };
    Term before = phase(x, tr.pre), after = phase(y, tr.post);
    Term progress = t.land(after, t.slt(y, x));
    if (steps.size() == 1) {
      // Before entering the closed phase, decrease the unsigned modular
      // distance to two. This permits a wrap but never a complete cycle.
      Term left = t.sub(two, orient(step));
      Term right = t.sub(two, orient(tr.post[steps.front()]));
      progress = t.ite(before, progress, t.lor(after, t.ult(right, left)));
    } else {
      progress = t.lor(t.lnot(before), progress);
    }
    if (query(t.land(tr.next, t.lnot(progress)), {}, unused))
      return true;
  }
  return false;
}

// If post = pre + step and 2^k divides step, the counter retains its
// initial low k bits even across wrap or an update returned by a call.
// The unsigned modular distance to a stable limit is a finite rank if
// every continuing edge in this residue class strictly decreases it.
static bool strideRank(Loop &loop, PHINode &phi, encode::Term x, encode::Term y,
                       encode::Term next, encode::Encoder &enc, RankQuery query) {
  auto &t = enc.terms();
  if (!x.isBV() || x.width() <= 1)
    return false;
  auto *preheader = loop.getLoopPreheader();
  if (!preheader)
    return false;
  auto *start = dyn_cast<ConstantInt>(phi.getIncomingValueForBlock(preheader));
  // An arbitrary update may still decrease the modular distance. Only
  // use the additional residue fact for a constant even increment.
  auto residue = t.boolean(true);
  encode::Term a, b;
  if (start && t.isAdd(y, a, b)) {
    if (b == x)
      std::swap(a, b);
    auto *step = a == x ? t.constant(b) : nullptr;
    if (step && !step->isZero() && !(*step)[0]) {
      unsigned low = step->countr_zero();
      residue = t.eq(t.extract(x, low - 1, 0), t.bv(start->getValue().trunc(low)));
    }
  }
  std::vector<APInt> unused;
  // A comparison with x + c suggests the target limit - c. Check descent
  // against the entire transition, regardless of where the test occurs.
  auto tryTargets = [&](Value *v, encode::Term offset) {
    for (User *u : v->users()) {
      auto *cmp = dyn_cast<ICmpInst>(u);
      if (!cmp || !cmp->isEquality() || !loop.contains(cmp))
        continue;
      Value *limit = cmp->getOperand(cmp->getOperand(0) == v ? 1 : 0);
      if (!loop.isLoopInvariant(limit))
        continue;
      auto bound = isa<ConstantInt>(limit) ? enc.value(limit) : enc.bound(limit);
      if (!bound)
        continue;
      bound = t.sub(bound, offset);
      auto decreases = t.ult(t.sub(bound, y), t.sub(bound, x));
      if (query(t.land(t.land(next, residue), t.lnot(decreases)), {}, unused))
        return true;
    }
    return false;
  };
  if (tryTargets(&phi, t.bv(0, x.width())))
    return true;
  for (User *u : phi.users())
    if (auto *op = dyn_cast<BinaryOperator>(u);
        op && op->getOpcode() == Instruction::Add && loop.contains(op))
      if (auto *c = dyn_cast<ConstantInt>(op->getOperand(1)))
        if (tryTargets(op, t.bv(c->getValue())))
          return true;
  return false;
}
} // namespace

// Short-circuit joins may have a syntactic path to the latch whose boolean
// PHI is false on exactly that path. Remove the access block and propagate
// possible boolean values through the remaining acyclic iteration. Unknown
// conditions allow both edges, including undef/poison: no correlation between
// their uses is assumed. Losing correlations only adds bypass paths.
static bool compulsoryAccess(Loop &loop, DominatorTree &dt, BasicBlock *access) {
  auto *header = loop.getHeader(), *latch = loop.getLoopLatch();
  if (dt.dominates(access, latch))
    return true;
  if (!loop.isInnermost())
    return false;
  DenseMap<BasicBlock *, unsigned> degree;
  SmallVector<BasicBlock *> ready;
  for (BasicBlock *b : loop.blocks())
    for (BasicBlock *next : successors(b))
      if (next != header && loop.contains(next))
        ++degree[next];
  for (BasicBlock *b : loop.blocks())
    if (!degree.lookup(b))
      ready.push_back(b);
  DenseSet<std::pair<BasicBlock *, BasicBlock *>> edges;
  DenseMap<Value *, unsigned> booleans;
  auto values = [&](Value *v) {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return c->isZero() ? 1u : 2u;
    auto it = booleans.find(v);
    return it == booleans.end() ? 3u : it->second;
  };
  unsigned processed = 0;
  while (!ready.empty()) {
    BasicBlock *b = ready.pop_back_val();
    ++processed;
    bool reachable = b == header;
    for (BasicBlock *pred : predecessors(b))
      if (b != header && edges.contains({pred, b}))
        reachable = true;
    reachable &= b != access;
    for (PHINode &phi : b->phis()) {
      if (!phi.getType()->isIntegerTy(1) || b == header)
        continue;
      unsigned possible = 0;
      for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i)
        if (edges.contains({phi.getIncomingBlock(i), b}))
          possible |= values(phi.getIncomingValue(i));
      booleans[&phi] = possible;
    }
    auto *branch = b->getTerminator();
    auto *conditional = dyn_cast<CondBrInst>(branch);
    if (!conditional && !isa<UncondBrInst>(branch))
      return false;
    unsigned possible = conditional ? values(conditional->getCondition()) : 3;
    for (unsigned i = 0; i < branch->getNumSuccessors(); ++i) {
      BasicBlock *next = branch->getSuccessor(i);
      if (reachable && (!conditional || (possible & (i ? 1u : 2u))))
        edges.insert({b, next});
      if (next != header && loop.contains(next) && !--degree[next])
        ready.push_back(next);
    }
  }
  return processed == loop.getNumBlocks() && !edges.contains({latch, header});
}

// Structural orbit certificate under termination's in-bounds-access premise.
// Require a header pointer PHI with one latch, whose incoming value is exactly
// gep i8 PHI, constK, with nonzero stride d at the pointer/index width. Resets,
// select/PHI latch values and conditional steps fail that gate. Follow constant
// byte GEPs from the PHI and require simple byte loads/stores on every backedge
// covering a consecutive window of g = gcd(d, 2^w) offsets.
// On an infinite run the same object's offsets are o0 + n*d modulo 2^w.
// They visit every value in their residue class modulo g. Translating by the
// window origin preserves this orbit; some iteration places the window start
// in [2^w-g, 2^w-1]. One required byte then has offset 2^w-1, outside even the
// largest representable object. Hence an infinite in-bounds run is impossible.
// No signed-overflow premise is used. Children/callees terminate separately.
// This returns only a structural result: no rank term or invariant is built
// or exported, in particular none incorrectly based on the PHI's own offset
// when the required access/window has a nonzero origin. No solver is involved.
static bool objectOffsetOrbit(Loop &loop, DominatorTree &dt) {
  auto *latch = loop.getLoopLatch();
  auto &dl = loop.getHeader()->getModule()->getDataLayout();
  unsigned width = dl.getPointerSizeInBits(0);
  if (!latch || dl.getIndexSizeInBits(0) != width)
    return false;
  DenseMap<BasicBlock *, bool> compulsory;
  for (PHINode &phi : loop.getHeader()->phis()) {
    if (!phi.getType()->isPointerTy() || phi.getType()->getPointerAddressSpace())
      continue;
    auto *next = dyn_cast_or_null<GetElementPtrInst>(phi.getIncomingValueForBlock(latch));
    if (!next || next->getPointerOperand() != &phi || next->getNumIndices() != 1 ||
        !next->getSourceElementType()->isIntegerTy(8))
      continue;
    auto *index = dyn_cast<ConstantInt>(next->getOperand(1));
    if (!index)
      continue;
    APInt stride = index->getValue().sextOrTrunc(width);
    if (stride.isZero())
      continue;
    unsigned lowBits = stride.countr_zero();
    // A block of compulsory accesses can cover the residues skipped by an
    // even stride. Follow only constant byte offsets from this header PHI.
    DenseSet<APInt> accesses;
    SmallVector<std::pair<Value *, APInt>, 8> pending{{&phi, APInt(width, 0)}};
    SmallPtrSet<Value *, 16> seen;
    while (!pending.empty()) {
      auto [pointer, delta] = pending.pop_back_val();
      if (!seen.insert(pointer).second)
        continue;
      for (User *user : pointer->users()) {
        auto *inst = dyn_cast<Instruction>(user);
        if (!inst || !loop.contains(inst))
          continue;
        bool byteAccess = false;
        if (auto *load = dyn_cast<LoadInst>(inst))
          byteAccess = load->isSimple() && load->getPointerOperand() == pointer &&
                       load->getType()->isIntegerTy(8);
        if (auto *store = dyn_cast<StoreInst>(inst))
          byteAccess = store->isSimple() && store->getPointerOperand() == pointer &&
                       store->getValueOperand()->getType()->isIntegerTy(8);
        if (byteAccess) {
          BasicBlock *block = inst->getParent();
          auto [it, inserted] = compulsory.try_emplace(block, false);
          if (inserted)
            it->second = compulsoryAccess(loop, dt, block);
          if (it->second)
            accesses.insert(delta);
        }
        auto *gep = dyn_cast<GetElementPtrInst>(inst);
        if (!gep || gep->getPointerOperand() != pointer || gep->getNumIndices() != 1 ||
            !gep->getSourceElementType()->isIntegerTy(8))
          continue;
        if (auto *k = dyn_cast<ConstantInt>(gep->getOperand(1)))
          pending.emplace_back(gep, delta + k->getValue().sextOrTrunc(width));
      }
    }
    uint64_t block = APInt::getOneBitSet(width, lowBits).getLimitedValue();
    if (block > accesses.size())
      continue;
    bool covered = false;
    for (const APInt &origin : accesses) {
      covered = true;
      for (uint64_t i = 0; i < block; ++i)
        if (!accesses.contains(origin + APInt(width, i))) {
          covered = false;
          break;
        }
      if (covered)
        break;
    }
    if (!covered)
      continue;
    return true;
  }
  return false;
}

// A comparison in the update may choose which coordinate to advance.
// Match the header terms, so branches, selects and fixed cells use the
// same projections. Two changing coordinates suggest extrema. A changing
// coordinate compared to a fixed value suggests distance to that value.
// Only the subsequent check on the complete transition establishes progress.
static void addComparisonRanks(Loop &loop, encode::Encoder &enc, SmallVectorImpl<encode::Term> &pre,
                               SmallVectorImpl<encode::Term> &post) {
  using encode::Term;
  if (pre.empty())
    return;
  auto &t = enc.terms();
  // A term absent from pre could also be a fresh input at every visit.
  // Only reuse a nonconstant pivot bound to a loop-invariant SSA value.
  DenseSet<const void *> invariant;
  for (BasicBlock *bb : loop.blocks())
    for (Instruction &inst : *bb) {
      auto *cmp = dyn_cast<ICmpInst>(&inst);
      if (!cmp || cmp->isEquality())
        continue;
      for (Value *v : cmp->operands()) {
        if (!v->getType()->isIntegerTy() || isa<Constant>(v) || !loop.isLoopInvariant(v))
          continue;
        if (Term bound = enc.bound(v))
          invariant.insert(bound.id());
      }
    }
  DenseMap<const void *, unsigned> index;
  for (unsigned i = 0; i < pre.size(); ++i)
    index.try_emplace(pre[i].id(), i);
  struct Pair {
    unsigned i, j;
    bool sign;
  };
  struct Pivot {
    unsigned i;
    Term limit;
    bool sign;
  };
  SmallVector<Pivot> pivots;
  SmallVector<Pair> pairs;
  DenseSet<std::pair<unsigned, unsigned>> seen[2];
  DenseSet<std::pair<unsigned, const void *>> targets[2];
  t.comparisons(post, [&](Term x, Term y, bool sign) {
    auto a = index.find(x.id()), b = index.find(y.id());
    if (a == b)
      return;
    if (a == index.end() || b == index.end()) {
      unsigned i = a == index.end() ? b->second : a->second;
      Term limit = a == index.end() ? x : y;
      if ((t.constant(limit) || invariant.contains(limit.id())) &&
          targets[sign].insert({i, limit.id()}).second)
        pivots.push_back({i, limit, sign});
      return;
    }
    auto [i, j] = std::minmax(a->second, b->second);
    if (seen[sign].insert({i, j}).second)
      pairs.push_back({i, j, sign});
  });
  // A coordinate can move towards a fixed pivot from either side.
  // Its absolute distance fits in an unsigned word even for ordered
  // signed endpoints at opposite extremes. Recompute it after the
  // actual update, including any wrap, and let synthesis check progress.
  for (auto [i, limit, sign] : pivots) {
    auto distance = [&](Term x) {
      Term less = sign ? t.slt(x, limit) : t.ult(x, limit);
      return t.ite(less, t.sub(limit, x), t.sub(x, limit));
    };
    pre.push_back(distance(pre[i]));
    post.push_back(distance(post[i]));
  }
  for (auto [i, j, sign] : pairs) {
    auto append = [&](SmallVectorImpl<Term> &state) {
      Term a = state[i], b = state[j];
      Term less = sign ? t.slt(a, b) : t.ult(a, b);
      state.push_back(t.ite(less, a, b));
      state.push_back(t.ite(less, b, a));
    };
    append(pre);
    append(post);
  }
}

bool rankAddressOrder(Loop &loop, Value *pointer, SmallVectorImpl<Instruction *> &order,
                      function_ref<bool(Value *)> input) {
  SmallVector<std::pair<Value *, bool>, 8> work{{pointer, false}};
  SmallPtrSet<Value *, 8> seen;
  while (!work.empty()) {
    auto [v, ready] = work.pop_back_val();
    if (ready) {
      order.push_back(cast<Instruction>(v));
      continue;
    }
    if (!seen.insert(v).second)
      continue;
    auto *i = dyn_cast<Instruction>(v);
    if (!i || !loop.contains(i) || isa<PHINode>(i)) {
      if (!input(v))
        return false;
      continue;
    }
    if (!isa<GetElementPtrInst, SExtInst, ZExtInst, TruncInst, BinaryOperator>(i))
      return false;
    work.emplace_back(i, true);
    for (Value *operand : i->operands())
      work.emplace_back(operand, false);
  }
  return true;
}

// A constant initial interval suggests two independent half-intervals.
// Only a bound preserved by every continuing edge is a header invariant.
// In particular, use the actual modular update to check for wraparound.
static void indexBounds(Loop &loop, PHINode &phi, unsigned i, Transition &tr,
                        encode::Terms &t, RankQuery query) {
  using encode::Term;
  if (!tr.pre[i].isBV())
    return;
  const APInt *lo = nullptr, *hi = nullptr;
  for (unsigned j = 0; j < phi.getNumIncomingValues(); ++j) {
    if (loop.contains(phi.getIncomingBlock(j)))
      continue;
    auto *c = dyn_cast<ConstantInt>(phi.getIncomingValue(j));
    if (!c)
      return;
    const APInt &v = c->getValue();
    if (!lo || v.slt(*lo))
      lo = &v;
    if (!hi || v.sgt(*hi))
      hi = &v;
  }
  if (!lo)
    return;
  std::vector<APInt> unused;
  for (bool lower : {true, false}) {
    auto inside = [&](Term x) { return lower ? t.sle(t.bv(*lo), x) : t.sle(x, t.bv(*hi)); };
    Term step = t.land(tr.next, inside(tr.pre[i]));
    if (query(t.land(step, t.lnot(inside(tr.post[i]))), {}, unused))
      tr.next = step;
  }
}

// Read a static object's integer cells through addresses computed solely
// from header coordinates. The same expression must be evaluated separately
// at the two ends. A stale pre-address is not an observation of the successor.
static void addIndexedCells(Loop &loop, Transition &tr, encode::Encoder &enc,
                            memory::Memory &mem, SmallVectorImpl<encode::Term> &pre,
                            SmallVectorImpl<encode::Term> &post, RankQuery query) {
  using encode::Term;
  auto &t = enc.terms();
  DenseMap<PHINode *, unsigned> coordinates;
  unsigned index = 0;
  for (PHINode &phi : loop.getHeader()->phis()) {
    if (phi.getType()->isIntegerTy())
      coordinates[&phi] = index;
    ++index;
  }
  if (coordinates.empty())
    return;
  SmallSetVector<PHINode *, 4> indices;
  DenseSet<std::pair<const void *, const void *>> observed;
  SaveAndRestore facts(enc.facts, encode::Encoder::Facts{});
  mem.setContext(t.boolean(true));
  auto observe = [&](LoadInst &load) {
    auto *pointer = dyn_cast<GetElementPtrInst>(load.getPointerOperand());
    if (!pointer || !load.getType()->isIntegerTy() || load.getType()->isIntegerTy(1))
      return;
    Value *root = addressBase(pointer);
    auto *a = dyn_cast_or_null<AllocaInst>(root);
    if (!a || !a->isStaticAlloca() || loop.contains(a) || !enc.bound(a))
      return;
    auto extent = a->getAllocationSize(mem.layout());
    uint64_t bytes = mem.layout().getTypeStoreSize(load.getType()).getFixedValue();
    if (!extent || extent->isScalable() || bytes > extent->getFixedValue())
      return;
    SmallVector<Instruction *> order;
    SmallVector<PHINode *> inputs;
    auto input = [&](Value *v) {
      if (v == root || isa<ConstantInt>(v))
        return true;
      auto *phi = dyn_cast<PHINode>(v);
      if (!phi || !coordinates.contains(phi))
        return false;
      inputs.push_back(phi);
      return true;
    };
    if (!rankAddressOrder(loop, pointer, order, input) || inputs.empty())
      return;
    auto mark = enc.markBindings();
    auto restore = scope_exit([&] { enc.restoreBindings(mark); });
    auto read = [&](ArrayRef<Term> values, memory::State &state) {
      for (auto *phi : inputs)
        enc.bind(phi, values[coordinates.lookup(phi)]);
      for (auto *i : order)
        enc.encode(*i);
      Term p = enc.value(pointer);
      // An exiting step can move the index one past the object. Totalize
      // the observation there without requiring any access in the program.
      Term off = mem.offset(p);
      Term valid = t.ule(off, t.bv(extent->getFixedValue() - bytes, off.width()));
      Term safe = mem.ptr(mem.object(p), t.ite(valid, off, t.bv(0, off.width())));
      Term value = mem.load(state, safe, load.getType());
      return t.ite(valid, value, t.bv(0, value.width()));
    };
    Term before = read(tr.pre, tr.preMem), after = read(tr.post, tr.postMem);
    if (before != after && observed.insert({before.id(), after.id()}).second) {
      indices.insert(inputs.begin(), inputs.end());
      pre.push_back(before);
      post.push_back(after);
    }
  };
  for (BasicBlock *bb : loop.blocks())
    for (Instruction &i : *bb)
      if (auto *l = dyn_cast<LoadInst>(&i))
        observe(*l);
  for (PHINode *phi : indices)
    indexBounds(loop, *phi, coordinates.lookup(phi), tr, t, query);
}

bool ranking(Loop &target, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             function_ref<bool(encode::Term, ArrayRef<encode::Term>, std::vector<APInt> &)>
                 unsatisfiable, RankingAnalysis *analysis) {
  Function &entry = *target.getHeader()->getParent();
  // This projection needs no caller memory or root-separation assumption.
  std::unique_ptr<DominatorTree> ownedDT;
  if (!analysis)
    ownedDT = std::make_unique<DominatorTree>(entry);
  if (analysis)
    analysis->objectOrbit = false;
  if (objectOffsetOrbit(target, analysis ? analysis->dt : *ownedDT)) {
    if (analysis)
      analysis->objectOrbit = true;
    return true;
  }
  // The entry walk assumes argc >= 1 with argv, but C permits zero.
  // If a pointer is unused, rank only from the scalar transition,
  // which leaves argc arbitrary.
  bool unusedPointer = false;
  Value *byteBase = nullptr;
  for (Argument &arg : entry.args()) {
    if (arg.getType()->isIntegerTy())
      continue;
    if (arg.getType()->isPointerTy() && arg.use_empty()) {
      unusedPointer = true;
      continue;
    }
    if (byteBase || entry.getName() == "main" || !arg.getType()->isPointerTy() ||
        arg.getType()->getPointerAddressSpace() || arg.hasPassPointeeByValueCopyAttr())
      return false;
    byteBase = &arg;
  }
  Loop *loop = &target;
  // Total integer SSA with nondet/assume calls, reading nothing else.
  auto total = [](Instruction &inst) {
    if (!ir::integerSSAOperands(inst))
      return false;
    if (auto *call = dyn_cast<CallBase>(&inst)) {
      Function *f = ir::calledFunction(*call);
      return f && ir::plainCDeclaration(*call, *f) &&
             ((call->getType()->isIntegerTy() && f->arg_empty() &&
               ir::nondetSignature(*call, *f)) ||
              (call->getFunctionType() == f->getFunctionType() &&
               ir::assumeSignature(*call, *f)));
    }
    // Poison flags are stripped here. Only signed division is supported.
    if (inst.getOpcode() == Instruction::SDiv)
      return ir::totalDivisor(inst);
    return isa<ICmpInst>(inst) || ir::totalIntegerOpcode(inst);
  };
  if (!byteBase) {
    // A root from a prior dynamic allocation or a call need not be
    // disjoint from anything. It can stand for the entire byte address
    // space only when all memory operands derive from that one root.
    for (BasicBlock *b : loop->blocks())
      for (Instruction &i : *b)
        for (Value *v : i.operands()) {
          if (!v->getType()->isPointerTy())
            continue;
          v = addressBase(v);
          if (!v)
            return false;
          auto *a = dyn_cast<AllocaInst>(v);
          if (!isa<CallInst>(v) && (!a || a->isStaticAlloca()))
            continue;
          if ((byteBase && v != byteBase) || v->getType()->getPointerAddressSpace() ||
              !loop->isLoopInvariant(v))
            return false;
          byteBase = v;
        }
  }
  // Standalone clients may omit a context. The termination prover supplies
  // its own analyses and retains the walk metadata across every loop.
  std::unique_ptr<LoopInfo> ownedLI;
  std::unique_ptr<TargetLibraryInfoImpl> ownedTLI;
  std::unique_ptr<analysis::Loops> ownedLoops;
  std::unique_ptr<RankingAnalysis> ownedAnalysis;
  if (!analysis) {
    ownedLI = std::make_unique<LoopInfo>(*ownedDT);
    ownedTLI = std::make_unique<TargetLibraryInfoImpl>(entry.getParent()->getTargetTriple());
    ownedLoops = std::make_unique<analysis::Loops>(
        entry, *ownedDT, *ownedLI, *ownedTLI, analysis::Counted{}, false);
    ownedAnalysis = std::make_unique<RankingAnalysis>(entry, *ownedDT, *ownedLI, *ownedLoops);
    analysis = ownedAnalysis.get();
  }
  auto &li = analysis->li;
  checks::Checks checks;
  Trace trace;
  std::vector<Transition> relations;
  Options opts = options;
  opts.property = Property::Termination;
  // Never discard a path on the strength of a failed memory check.
  opts.pointerCheck = false;
  opts.unwind = 1;
  opts.showIterations = false;
  opts.summarise = false;
  // With a single loop and audited integer calls, walk from arbitrary
  // arguments. The ordinary call and return guards keep only prefix paths
  // that reach the loop. The scalar fallback cannot import callee facts.
  if (!analysis->totalFunction)
    analysis->totalFunction = all_of(instructions(entry), total);
  bool totalFunction = *analysis->totalFunction;
  // Only the prefix audit walks the complete function. Byte roots and
  // loop-local support still depend on the target loop.
  auto supportedPrefix = [&] {
    if (!analysis->supportedPrefix)
      analysis->supportedPrefix = totalFunction ||
          supportedBody(target, entry, nullptr, total, &analysis->pureHelpers);
    return *analysis->supportedPrefix;
  };
  bool prefix = !unusedPointer && loop->isInnermost() && li.getTopLevelLoops().size() == 1 &&
                li.getTopLevelLoops().front()->getHeader() == loop->getHeader() && !byteBase &&
                supportedPrefix();
  if (!prefix && !supportedBody(target, entry, byteBase, total))
    return false;
  // scalarIteration imports only dominating edges outside every loop.
  // Such edges constrain inner re-entries too. Audit the whole function
  // before reusing their integer operands across helper calls.
  bool entryGuards = !prefix && !byteBase &&
                     supportedPrefix();
  if (Error e = prefix ? transitions(entry, *loop->getHeader(), opts, enc, mem, checks, trace,
                                    relations, analysis->transition.get(), analysis->pureHelpers)
                       : scalarLoopTransition(*loop->getHeader(), opts, enc, mem, checks, trace,
                                              relations, entryGuards, analysis->transition.get(),
                                              byteBase)) {
    consumeError(std::move(e));
    return false;
  }
  if (relations.size() != 1)
    return false;
  auto &tr = relations.front();
  if (!analysis->signs)
    analysis->signs = std::make_shared<EntrySigns>(analysis->dt, li, total);
  analysis->signs->constrain(target, tr, enc, mem, prefix, total);
  auto &t = enc.terms();
  SmallVector<encode::Term> pre, post;
  auto observe = [&](encode::Term x, encode::Term y) {
    if (x == y)
      return;
    if (x.isBool()) {
      x = t.ite(x, t.bv(1, 1), t.bv(0, 1));
      y = t.ite(y, t.bv(1, 1), t.bv(0, 1));
    }
    pre.push_back(x);
    post.push_back(y);
  };
  unsigned index = 0;
  for (PHINode &phi : loop->getHeader()->phis()) {
    auto x = tr.pre[index], y = tr.post[index];
    if (phi.getType()->isIntegerTy() && strideRank(*loop, phi, x, y, tr.next, enc, unsatisfiable))
      return true;
    if (phi.getType()->isPointerTy()) {
      auto distance = [&](encode::Term p) {
        return t.sub(t.zext(mem.size(mem.object(p)), 1), t.zext(mem.offset(p), 1));
      };
      // A static entry pointer is in its object. This fact survives
      // arbitrary enclosing iterations only if every backedge preserves
      // it. Check preservation, including the original modular GEP; do
      // not infer a valid address from the existence of a dereference.
      auto inside = [&](encode::Term p) {
        return t.ule(mem.offset(p), mem.size(mem.object(p)));
      };
      bool anchored = true;
      for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i) {
        if (loop->contains(phi.getIncomingBlock(i)))
          continue;
        auto *v = phi.getIncomingValue(i);
        if (!isa<AllocaInst, GlobalVariable>(v)) {
          anchored = false;
          break;
        }
      }
      if (anchored) {
        auto valid = t.land(tr.next, inside(x));
        std::vector<APInt> unused;
        if (unsatisfiable(t.land(valid, t.lnot(inside(y))), {}, unused))
          tr.next = valid;
      }
      observe(distance(x), distance(y));
    } else {
      observe(x, y);
    }
    ++index;
  }
  for (; index < tr.pre.size(); ++index)
    observe(tr.pre[index], tr.post[index]);
  // For a word x, (x & -x) - 1 increases with the number of trailing
  // zeros, reaching the unsigned maximum at zero. Even multiplication
  // can make progress by this order while wrapping in the ordinary one.
  // The arithmetic only suggests a candidate. Check every continuing
  // transition, including all aliases and paths that skip a write.
  bool scales = any_of(loop->blocks(), [](BasicBlock *bb) {
    return any_of(*bb, [](Instruction &inst) {
      auto *op = dyn_cast<BinaryOperator>(&inst);
      if (!op)
        return false;
      if (op->getOpcode() == Instruction::Mul || op->getOpcode() == Instruction::Shl)
        return true;
      return op->getOpcode() == Instruction::Add &&
             (op->getOperand(0) == op->getOperand(1) ||
              (isa<LoadInst>(op->getOperand(0)) && isa<LoadInst>(op->getOperand(1))));
    });
  });
  if (scales) {
    auto rank = [&](encode::Term v) {
      auto low = t.bvand(v, t.sub(t.bv(0, v.width()), v));
      return t.sub(low, t.bv(1, v.width()));
    };
    std::vector<APInt> unused;
    for (unsigned i = 0; i < pre.size(); ++i)
      if (pre[i].isBV() && pre[i].width() > 1 &&
          unsatisfiable(t.land(tr.next, t.lnot(t.ult(rank(pre[i]), rank(post[i])))), {}, unused))
        return true;
  }
  if (changingStepRank(*loop, tr, t, unsatisfiable))
    return true;
  // A single alias can undo all memory progress. Check that obstruction
  // before synthesising over the independent symbolic indices.
  if (synthesise(t, tr.next, pre, post, unsatisfiable, byteBase != nullptr))
    return true;
  size_t initial = pre.size();
  if (!prefix && !byteBase)
    addIndexedCells(*loop, tr, enc, mem, pre, post, unsatisfiable);
  addComparisonRanks(*loop, enc, pre, post);
  return pre.size() != initial && synthesise(t, tr.next, pre, post, unsatisfiable, true);
}
} // namespace vereda::walker
