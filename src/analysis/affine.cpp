#include "analysis/affine.h"
#include "analysis/call_slice.h"
#include "analysis/integer_rows.h"
#include "analysis/writes.h"
#include "ir/callee.h"
#include <algorithm>
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/bit.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/DepthFirstIterator.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <map>
#include <optional>
#include <set>
#include <tuple>

using namespace llvm;
namespace vereda::analysis {
namespace {
// Karr over unbounded integer lifts, separately for each LLVM width. Add,
// subtract, constant multiply and left shift commute with reduction modulo
// 2^w, so every concrete execution has a lifted execution in this hull. Branch
// guards are ignored; unsupported results get independent integer directions.
// Integer annihilators of the lifted hull therefore hold modulo 2^w too.
// This can miss congruences, but never treats the residue ring as a field.
// Exact arithmetic below represents rational row spaces by primitive integer
// rows. Division normalizes a row; it is never division in the residue ring.
using namespace integer_rows;

using Row = std::vector<APInt>;
Row zero(unsigned n) { return Row(n, APInt(2, 0)); }
// Store only nonzero coefficients, ordered by increasing column.
using SparseRow = SmallVector<std::pair<unsigned, APInt>, 4>;
auto column(auto &r, unsigned j) {
  return llvm::lower_bound(r, j, [](const auto &entry, unsigned col) { return entry.first < col; });
}
const APInt &rowValue(const SparseRow &r, unsigned j) {
  static const APInt zero(2, 0);
  auto it = column(r, j);
  return it == r.end() || it->first != j ? zero : it->second;
}
APInt evaluate(const SparseRow &expression, const SparseRow &r) {
  APInt value(2, 0);
  for (const auto &[j, coefficient] : expression)
    if (const APInt &entry = rowValue(r, j); !entry.isZero())
      value = sum(value, product(coefficient, entry));
  return value;
}
void setRowValue(SparseRow &r, unsigned j, APInt value) {
  auto it = column(r, j);
  if (it == r.end() || it->first != j) {
    if (!value.isZero())
      r.insert(it, {j, std::move(value)});
  } else if (value.isZero())
    r.erase(it);
  else
    it->second = std::move(value);
}
// Merge sorted expression columns without allocating absent coordinates.
// Unlike a basis row, the result must retain its exact scale.
SparseRow combine(const SparseRow &a, const SparseRow &b, bool subtract) {
  SparseRow result;
  auto it = a.begin();
  for (const auto &[j, term] : b) {
    while (it != a.end() && it->first < j)
      result.push_back(*it++);
    APInt value = subtract ? negative(term) : term;
    if (it != a.end() && it->first == j)
      value = sum(it++->second, value);
    if (!value.isZero())
      result.emplace_back(j, std::move(value));
  }
  result.append(it, a.end());
  return result;
}
void normalize(SparseRow &r) {
  primitive(llvm::map_range(r, [](auto &entry) -> APInt & { return entry.second; }));
}
unsigned pivot(const SparseRow &r) { return r.front().first; }
void eliminate(SparseRow &a, const SparseRow &b, unsigned p) {
  const APInt &k = rowValue(a, p);
  if (k.isZero())
    return;
  const APInt &scale = b.front().second;
  SparseRow result;
  auto i = a.begin();
  for (const auto &[j, value] : b) {
    while (i != a.end() && i->first < j) {
      result.emplace_back(i->first, scale.isOne() ? i->second : product(i->second, scale));
      ++i;
    }
    APInt v = negative(product(value, k));
    if (i != a.end() && i->first == j) {
      v = sum(scale.isOne() ? i->second : product(i->second, scale), v);
      ++i;
    }
    if (!v.isZero())
      result.emplace_back(j, std::move(v));
  }
  for (; i != a.end(); ++i)
    result.emplace_back(i->first, scale.isOne() ? i->second : product(i->second, scale));
  normalize(result);
  a = std::move(result);
}
// Homogeneous span: points have last coordinate one, directions zero.
// Empty is bottom. Join is the exact rational affine hull, with no widening.
struct Space {
  std::vector<SparseRow> rows;
  bool reduced = true;
  void reduce() {
    if (reduced)
      return;
    auto generators = std::move(rows);
    rows.clear();
    reduced = true;
    for (auto &r : generators)
      insert(std::move(r));
  }
  bool insert(Row r) {
    SparseRow sparse;
    for (unsigned j = 0; j < r.size(); ++j)
      if (!r[j].isZero())
        sparse.emplace_back(j, std::move(r[j]));
    return insert(std::move(sparse));
  }
  bool insert(SparseRow r) {
    for (const SparseRow &b : rows)
      eliminate(r, b, pivot(b));
    if (r.empty())
      return false;
    unsigned p = pivot(r);
    normalize(r);
    if (r.begin()->second.isNegative())
      for (auto &[j, value] : r)
        value = negative(value);
    for (SparseRow &b : rows)
      eliminate(b, r, p);
    auto pos = llvm::lower_bound(rows, p,
                                 [](const SparseRow &a, unsigned col) { return pivot(a) < col; });
    rows.insert(pos, std::move(r));
    return true;
  }
  bool join(const Space &other) {
    reduce();
    bool changed = false;
    for (const SparseRow &r : other.rows)
      changed |= insert(r);
    return changed;
  }
};
// Keep the descriptor separate from the load's SSA coordinate. A second
// load at the same byte offset may observe an intervening store.
using Address = std::pair<const Value *, int64_t>;
Address address(const Value *ptr, const DataLayout &dl, const CallBase *site = nullptr) {
  int64_t offset = 0;
  auto *base = GetPointerBaseWithConstantOffset(ptr, offset, dl);
  if (site)
    if (auto *arg = dyn_cast<Argument>(base))
      if (auto *actual = ir::calledArgument(*site, *arg)) {
        int64_t outer = 0;
        base = GetPointerBaseWithConstantOffset(actual, outer, dl);
        if (AddOverflow(offset, outer, offset))
          return {nullptr, 0};
      }
  return {base, offset};
}

using WriterOrder = SmallVector<const BasicBlock *>;
using Writers = MapVector<const CallBase *, WriterOrder>;

// Reverse postorder is topological unless an edge goes back to a visited
// block. Keep the ordinary unknown-write transfer for cyclic helpers.
WriterOrder writerOrder(const CallBase &call) {
  auto *f = ir::calledFunction(call);
  if (!f || f == call.getFunction() || f->isDeclaration())
    return {};
  WriterOrder order;
  DenseSet<const BasicBlock *> seen;
  for (auto *block : ReversePostOrderTraversal<const Function *>(f)) {
    seen.insert(block);
    if (succ_empty(block) && !isa<ReturnInst>(block->getTerminator()))
      return {};
    for (auto *dest : successors(block))
      if (seen.contains(dest))
        return {};
    order.push_back(block);
  }
  return order;
}

bool writesMemory(const Instruction &i) {
  if (!i.mayWriteToMemory())
    return false;
  auto *call = dyn_cast<CallBase>(&i);
  auto *f = call ? ir::calledFunction(*call) : nullptr;
  return !f || !f->isDeclaration() || !writesNothing(f->getName(), call->arg_size());
}

// Include exit loads so a helper that updates both fields needs no reads
// in the caller's loop. Only allocate columns for cells we can update.
MapVector<unsigned, SmallVector<const LoadInst *>>
loopCells(Loop &loop, const DenseSet<const Value *> *needed, Writers &writers) {
  const auto &dl = loop.getHeader()->getModule()->getDataLayout();
  std::set<Address> stored;
  auto collect = [&](const Instruction &i, const CallBase *site) {
    if (auto *store = dyn_cast<StoreInst>(&i); store && store->isSimple() &&
        store->getValueOperand()->getType()->isIntegerTy())
      stored.insert(address(store->getPointerOperand(), dl, site));
  };
  for (auto *block : loop.blocks())
    for (auto &i : *block) {
      collect(i, nullptr);
      if (auto *call = dyn_cast<CallBase>(&i); call && writesMemory(i))
        if (auto order = writerOrder(*call); !order.empty()) {
          for (auto *b : order)
            for (auto &inst : *b)
              collect(inst, call);
          writers.try_emplace(call, std::move(order));
        }
    }
  MapVector<unsigned, SmallVector<const LoadInst *>> descriptors;
  if (stored.empty())
    return descriptors;
  SmallVector<BasicBlock *> blocks;
  loop.getExitBlocks(blocks);
  llvm::append_range(blocks, loop.blocks());
  for (auto *block : blocks)
    for (auto &i : *block)
      if (auto *load = candidateCell(&i); load && (!needed || needed->contains(load)) &&
          stored.contains(address(load->getPointerOperand(), dl)))
        descriptors[load->getType()->getIntegerBitWidth()].push_back(load);
  return descriptors;
}

// A separate speculative transfer uses values from indexed writes in
// earlier loops. These are hints only. Bounds, coverage, aliasing, later
// writes and narrow counter wrap are all checked on the original transition.
struct RegionHints {
  DenseMap<const Value *, ConstantInt *> constants;
  SmallVector<const PHINode *> counters;

  RegionHints(Loop &loop, LoopInfo &li, DominatorTree &dt) {
    const auto &dl = loop.getHeader()->getDataLayout();
    SmallVector<Instruction *> work;
    for (auto *block : loop.blocks())
      for (auto &inst : *block) {
        auto *load = dyn_cast<LoadInst>(&inst);
        if (!load || !load->isSimple() || !load->getType()->isIntegerTy())
          continue;
        auto *ptr = dyn_cast<GetElementPtrInst>(load->getPointerOperand());
        if (!ptr || ptr->getNumIndices() != 1)
          continue;
        auto *base = ptr->getPointerOperand();
        if (!isa<AllocaInst, GlobalVariable>(base))
          continue;
        Value *index = ptr->getOperand(1);
        if (isa<SExtInst, ZExtInst>(index))
          index = cast<Instruction>(index)->getOperand(0);
        auto *phi = dyn_cast<PHINode>(index);
        if (!phi || phi->getParent() != loop.getHeader())
          continue;
        ConstantInt *fill = nullptr;
        bool ambiguous = false;
        for (auto *user : base->users()) {
          auto *gep = dyn_cast<GetElementPtrInst>(user);
          if (!gep || gep->getFunction() != load->getFunction() ||
              gep->getSourceElementType() != ptr->getSourceElementType() ||
              gep->getNumIndices() != 1 || isa<Constant>(gep->getOperand(1)))
            continue;
          for (auto *access : gep->users()) {
            auto *store = dyn_cast<StoreInst>(access);
            if (!store || store->getValueOperand()->getType() != load->getType())
              continue;
            auto *writer = li.getLoopFor(store->getParent());
            if (!writer || writer == &loop ||
                !dt.dominates(writer->getHeader(), loop.getHeader()))
              continue;
            if (auto *c = dyn_cast<ConstantInt>(store->getValueOperand())) {
              if (fill && c != fill)
                ambiguous = true;
              fill = c;
            }
          }
        }
        if (fill && !ambiguous) {
          constants[load] = fill;
          work.push_back(load);
          if (!llvm::is_contained(counters, phi))
            counters.push_back(phi);
        }
      }
    while (!work.empty())
      for (auto *user : work.pop_back_val()->users()) {
        auto *i = dyn_cast<Instruction>(user);
        if (!i || !loop.contains(i) || constants.contains(i) ||
            !i->getType()->isIntegerTy() || !isa<BinaryOperator, ICmpInst, CastInst>(i))
          continue;
        SmallVector<Constant *> ops;
        for (Value *v : i->operands()) {
          auto *c = dyn_cast<ConstantInt>(v);
          if (!c)
            c = constants.lookup(v);
          if (!c)
            break;
          ops.push_back(c);
        }
        if (ops.size() == i->getNumOperands())
          if (auto *c = dyn_cast_or_null<ConstantInt>(ConstantFoldInstOperands(i, ops, dl))) {
            constants[i] = c;
            work.push_back(i);
          }
      }
  }
};

// The domain gives a value it does not model a coordinate of its own. Two
// computations of one pure expression have to share it: x += c * d; y += c * d
// keeps x - y. Map each to the dominating one over the same operands, which
// still holds the value there, as in common subexpression elimination.
using Leaders = DenseMap<const Value *, const Value *>;
const Value *leader(const Leaders &leaders, const Value *v) {
  auto it = leaders.find(v);
  return it == leaders.end() ? v : it->second;
}
Leaders sharedExpressions(const DominatorTree &dt) {
  using Key = std::tuple<unsigned, unsigned, Type *, SmallVector<const Value *, 3>>;
  std::map<Key, SmallVector<const Instruction *, 1>> computed;
  Leaders leaders;
  for (auto *node : depth_first(dt.getRootNode()))
    for (auto &i : *node->getBlock()) {
      if (!isa<BinaryOperator, CastInst, CmpInst, SelectInst>(i))
        continue;
      SmallVector<const Value *, 3> operands;
      for (const Value *v : i.operands())
        operands.push_back(leader(leaders, v));
      if (i.isCommutative())
        llvm::sort(operands);
      auto *cmp = dyn_cast<CmpInst>(&i);
      auto &earlier = computed[{i.getOpcode(), cmp ? cmp->getPredicate() : 0,
                                i.getType(), std::move(operands)}];
      auto same = llvm::find_if(earlier, [&](auto *e) { return dt.dominates(e, &i); });
      if (same != earlier.end())
        leaders[&i] = *same;
      else
        earlier.push_back(&i);
    }
  return leaders;
}

struct Hull {
  const Leaders &leaders;
  const RegionHints *region;
  DenseSet<const PHINode *> widened;
  Loop &loop;
  unsigned width;
  DenseSet<const Value *> needed;
  mutable DenseMap<const Value *, std::optional<SparseRow>> expressions;
  std::vector<const Value *> values;
  DenseMap<const Value *, unsigned> index;
  const DataLayout &dl;
  std::map<Address, unsigned> cells;
  Writers writers;
  bool entryFunction;
  unsigned phiEnd = 0;
  unsigned headerSize = 0;
  unsigned externalEnd = 0;
  bool affineOperation(const BinaryOperator &b) const {
    switch (b.getOpcode()) {
    case Instruction::Add:
    case Instruction::Sub:
      return true;
    case Instruction::Mul:
      return isa<ConstantInt>(b.getOperand(0)) ||
             isa<ConstantInt>(b.getOperand(1));
    case Instruction::Shl:
      if (auto *k = dyn_cast<ConstantInt>(b.getOperand(1)))
        return k->getValue().ult(width);
      return false;
    default:
      return false;
    }
  }
  bool inlineArithmetic(const Value *v) const {
    auto *b = dyn_cast<BinaryOperator>(v);
    return b && loop.contains(b) && affineOperation(*b) &&
           llvm::all_of(b->operands(), [&](const Value *operand) {
             operand = leader(leaders, operand);
             // An unmodeled constant makes the old transfer opaque. Keep
             // its result coordinate so repeated uses still share it.
             return operand->getType()->isIntegerTy(width) &&
                    (isa<ConstantInt>(operand) ||
                     (!isa<Constant>(operand) && needed.contains(operand)));
           });
  }
  void add(const Value *v) {
    v = leader(leaders, v);
    if (!v->getType()->isIntegerTy(width) || isa<Constant>(v) ||
        !needed.contains(v) || inlineArithmetic(v) || index.count(v))
      return;
    index[v] = values.size();
    values.push_back(v);
  }
  Hull(Loop &l, unsigned w, const DenseSet<const Value *> *selection,
       ArrayRef<const LoadInst *> descriptors, const Writers &writers,
       bool entry, const Leaders &leaders, const RegionHints *region = nullptr)
      : leaders(leaders), region(region), loop(l), width(w), dl(l.getHeader()->getModule()->getDataLayout()),
        writers(writers), entryFunction(entry) {
    // Only coordinates read by a retained transfer can affect the header
    // projection. Unsupported instructions introduce independent directions;
    // their operands do not participate in that transfer. In particular, do
    // not retain an entire nonlinear circuit behind each forgotten result.
    // Guards are ignored by this domain, including a select's condition.
    SmallVector<const Value *> todo;
    for (auto &p : l.getHeader()->phis())
      if (!selection || selection->contains(&p))
        todo.push_back(&p);
    Writers helpers = writers;
    auto follow = [&](const CallBase &call) {
      auto order = writerOrder(call);
      if (!order.empty()) {
        helpers.try_emplace(&call, std::move(order));
        for (auto &arg : call.args())
          todo.push_back(arg);
      }
    };
    if (!descriptors.empty()) {
      for (auto *load : descriptors)
        cells.try_emplace(address(load->getPointerOperand(), dl), ~0u);
      for (auto *block : l.blocks())
        for (auto &i : *block) {
          if (auto *store = dyn_cast<StoreInst>(&i); store &&
              cells.contains(address(store->getPointerOperand(), dl)))
            todo.push_back(store->getValueOperand());
          if (auto *call = dyn_cast<CallBase>(&i))
            follow(*call);
        }
    }
    while (!todo.empty()) {
      const Value *v = todo.pop_back_val();
      if (!v->getType()->isIntegerTy(w) || isa<Constant>(v) ||
          (selection && !selection->contains(v)))
        continue;
      v = leader(leaders, v);
      if (!needed.insert(v).second)
        continue;
      auto *i = dyn_cast<Instruction>(v);
      if (!i || !l.contains(i))
        continue; // immutable parameters are independent coordinates
      if (auto *p = dyn_cast<PHINode>(i)) {
        for (const Value *incoming : p->incoming_values())
          todo.push_back(incoming);
      } else if (auto *call = dyn_cast<CallBase>(i)) {
        follow(*call);
      } else if (auto *s = dyn_cast<SelectInst>(i)) {
        todo.push_back(s->getTrueValue());
        todo.push_back(s->getFalseValue());
      } else if (auto *b = dyn_cast<BinaryOperator>(i)) {
        if (affineOperation(*b))
          for (const Value *operand : b->operands())
            todo.push_back(operand);
      }
    }
    for (auto &p : l.getHeader()->phis())
      add(&p);
    if (region)
      for (auto *p : region->counters)
        if (p->getType()->getIntegerBitWidth() < width && !p->getType()->isIntegerTy(1)) {
          widened.insert(p);
          index[p] = values.size();
          values.push_back(p);
        }
    phiEnd = values.size();
    for (auto *load : descriptors) {
      auto &j = cells.at(address(load->getPointerOperand(), dl));
      if (j == ~0u) {
        j = values.size();
        values.push_back(load);
      }
    }
    headerSize = values.size();
    // Values defined outside this loop are immutable parameters, independent
    // unless literally identical. No assumption about their ranges is needed.
    for (auto *b : l.blocks())
      for (auto &i : *b)
        for (const Value *v : i.operands()) {
          v = leader(leaders, v);
          if (auto *inst = dyn_cast<Instruction>(v); !inst || !l.contains(inst))
            add(v);
        }
    externalEnd = values.size();
    for (auto *b : l.blocks())
      for (auto &i : *b)
        add(&i);
    // A callee reuses the same temporary coordinates on
    // each call. Bind its formals before evaluating the instructions.
    this->writers = std::move(helpers);
    for (const auto &[call, order] : this->writers) {
      auto *f = order.front()->getParent();
      for (auto &arg : f->args()) {
        needed.insert(&arg);
        add(&arg);
      }
      for (auto *block : order)
        for (auto &i : *block) {
          needed.insert(&i);
          add(&i);
        }
    }
  }
  std::optional<SparseRow> expression(const Value *v) const {
    v = leader(leaders, v);
    SparseRow r;
    if (auto *c = dyn_cast<ConstantInt>(v)) {
      if (c->getBitWidth() != width)
        return std::nullopt;
      setRowValue(r, values.size(), compact(c->getValue().sext(width + 1)));
    } else {
      auto it = index.find(v);
      if (it == index.end()) {
        // Pure affine SSA expressions can be substituted at their uses.
        // Stop at phis, selects and opaque results: these are the mutable
        // coordinates, and phi edges still evaluate simultaneous updates.
        if (needed.contains(v) && inlineArithmetic(v)) {
          if (auto found = expressions.find(v); found != expressions.end())
            return found->second;
          auto expression = arithmetic(*cast<Instruction>(v));
          expressions.try_emplace(v, expression);
          return expression;
        }
        return std::nullopt;
      }
      r.emplace_back(it->second, APInt(2, 1));
    }
    return r;
  }
  // Apply simultaneous assignments. An absent expression is a fresh free
  // direction, preserving all relations among the other coordinates.
  using Update = std::pair<unsigned, std::optional<SparseRow>>;
  void assign(Space &s, ArrayRef<Update> updates) const {
    if (updates.empty() || s.rows.empty())
      return;
    // Linear images preserve spans but can change pivots. Reduce at a
    // CFG join. A single defined assignment needs no parallel temporaries.
    s.reduced = false;
    if (updates.size() == 1 && updates.front().second) {
      const auto &[i, rhs] = updates.front();
      for (SparseRow &r : s.rows)
        setRowValue(r, i, evaluate(*rhs, r));
      return;
    }
    // A clobber may forget every cell. Project the affected columns in
    // one sparse pass instead of evaluating a dense vector of zeros per row.
    SmallDenseSet<unsigned, 8> forgotten;
    SmallVector<const Update *, 4> assignments;
    for (const auto &update : updates)
      if (update.second)
        assignments.push_back(&update);
      else
        forgotten.insert(update.first);
    SmallVector<APInt, 4> results;
    for (SparseRow &r : s.rows) {
      // Read the old row before changing any coordinates (parallel phis).
      results.clear();
      for (auto *update : assignments)
        results.push_back(evaluate(*update->second, r));
      if (!forgotten.empty())
        llvm::erase_if(r, [&](const auto &entry) { return forgotten.contains(entry.first); });
      for (unsigned i = 0; i < assignments.size(); ++i)
        setRowValue(r, assignments[i]->first, std::move(results[i]));
    }
    // Only forgetting columns adds new directions. Before adding them,
    // discard generators erased by projection and keep one representative
    // of each remaining one-column direction. Their scale is immaterial.
    if (!forgotten.empty()) {
      SmallDenseSet<unsigned, 8> units;
      llvm::erase_if(s.rows, [&](const SparseRow &r) {
        return r.empty() || (r.size() == 1 && !units.insert(pivot(r)).second);
      });
      for (const auto &[i, e] : updates)
        if (!e)
          s.rows.push_back({{i, APInt(2, 1)}});
    }
  }

  void selectImages(Space &s, unsigned coordinate, std::optional<SparseRow> a,
                    const std::optional<SparseRow> &b) const {
    if (!a || !b) {
      assign(s, {{coordinate, std::nullopt}});
      return;
    }
    // The two images change only this coordinate. If they differ anywhere
    // on the source span, their difference supplies a free direction in it;
    // otherwise the images coincide. This is the exact join, without a
    // matrix copy and elimination for each select.
    SparseRow difference = combine(*a, *b, true);
    for (const SparseRow &r : s.rows) {
      if (!evaluate(difference, r).isZero()) {
        assign(s, {{coordinate, std::nullopt}});
        return;
      }
    }
    assign(s, {{coordinate, std::move(a)}});
  }

  std::optional<SparseRow> arithmetic(const Instruction &i) const {
    auto *b = dyn_cast<BinaryOperator>(&i);
    if (!b || !affineOperation(*b))
      return std::nullopt; // casts (including extensions) are forgotten
    auto a = expression(b->getOperand(0)), c = expression(b->getOperand(1));
    if (!a || !c)
      return std::nullopt;
    auto op = b->getOpcode();
    if (op == Instruction::Add || op == Instruction::Sub)
      return combine(*a, *c, op == Instruction::Sub);
    // affineOperation leaves a product or a shift by a constant.
    auto *k = dyn_cast<ConstantInt>(b->getOperand(1));
    APInt factor(width + 2, 1);
    if (op == Instruction::Shl)
      factor <<= k->getZExtValue();
    else {
      if (!k) {
        k = cast<ConstantInt>(b->getOperand(0));
        std::swap(a, c);
      }
      if (k->isZero())
        return SparseRow{};
      factor = compact(k->getValue().sext(width + 1));
    }
    for (auto &term : *a)
      term.second = product(term.second, factor);
    return a;
  }
  // A precise, full-width store replaces the coordinate. Partial and
  // unplaced writes forget every potentially overlapping coordinate.
  void write(Space &state, const Instruction &i, const CallBase *site) const {
    auto *store = dyn_cast<StoreInst>(&i);
    Address dest = store ? address(store->getPointerOperand(), dl, site) : Address{};
    Type *ty = store ? store->getValueOperand()->getType() : nullptr;
    uint64_t bytes = ty && !dl.getTypeStoreSize(ty).isScalable()
                         ? dl.getTypeStoreSize(ty).getFixedValue() : UINT64_MAX;
    SmallVector<Update, 4> updates;
    for (auto [cell, j] : cells) {
      if (isa_and_nonnull<GlobalVariable, AllocaInst>(dest.first)) {
        if (cell.first != dest.first)
          continue;
        if (dest.second <= cell.second
                ? uint64_t(cell.second) - uint64_t(dest.second) >= bytes
                : uint64_t(dest.second - cell.second) >= (width + 7) / 8)
          continue;
      }
      if (store && dest == cell && store->isSimple() && ty->isIntegerTy(width))
        updates.emplace_back(j, expression(store->getValueOperand()));
      else
        updates.emplace_back(j, std::nullopt);
    }
    assign(state, updates);
  }

  void transfer(Space &state, const Instruction &i, const CallBase *site = nullptr) const {
    auto it = index.find(&i);
    bool writes = !cells.empty() && writesMemory(i);
    if (auto *call = dyn_cast<CallBase>(&i); call && !site &&
        (writes || it != index.end())) {
      auto writer = writers.find(call);
      if (writer != writers.end()) {
        const auto &order = writer->second;
        for (auto &arg : order.front()->getParent()->args())
          if (auto formal = index.find(&arg); formal != index.end()) {
            auto *actual = ir::calledArgument(*call, arg);
            assign(state, {{formal->second, actual ? expression(actual) : std::nullopt}});
          }
        replay(state, *call, order);
        return;
      }
    }
    if (writes)
      write(state, i, site);
    if (it == index.end())
      return;
    unsigned j = it->second;
    if (region)
      if (auto *c = region->constants.lookup(&i)) {
        assign(state, {{j, expression(c)}});
        return;
      }
    if (auto *load = dyn_cast<LoadInst>(&i); load && load->isSimple()) {
      auto cell = cells.find(address(load->getPointerOperand(), dl, site));
      if (cell != cells.end()) {
        SparseRow r;
        r.emplace_back(cell->second, APInt(2, 1));
        assign(state, {{j, std::move(r)}});
        return;
      }
    }
    if (auto *select = dyn_cast<SelectInst>(&i))
      selectImages(state, j, expression(select->getTrueValue()),
                   expression(select->getFalseValue()));
    else
      assign(state, {{j, arithmetic(i)}});
  }

  // Every predecessor contributes before its successor runs. Apply phis
  // on each incoming edge and join the effects of all normal returns.
  void replay(Space &state, const CallBase &call, const WriterOrder &order) const {
    DenseMap<const BasicBlock *, Space> incoming;
    incoming[order.front()] = std::move(state);
    state = {};
    for (auto *block : order) {
      Space out = std::move(incoming[block]);
      for (auto &inst : *block)
        if (!isa<PHINode>(inst))
          transfer(out, inst, &call);
      if (auto *ret = dyn_cast<ReturnInst>(block->getTerminator())) {
        // Bind the result before joining: it belongs to this return's state.
        if (auto result = index.find(&call); result != index.end()) {
          auto *value = ret->getReturnValue();
          assign(out, {{result->second,
                        value && value->getType() == call.getType()
                            ? expression(value) : std::nullopt}});
        }
        state.join(out);
      }
      for (auto *dest : successors(block)) {
        Space edge = out;
        phis(edge, dest, block);
        incoming[dest].join(edge);
      }
    }
  }

  // Only the entry function starts from the module initializers. On
  // other edges begin with independent cells and replay predecessor
  // stores. The walker still checks entry and every backedge.
  void initialize(Space &state, BasicBlock *pred) const {
    if (cells.empty())
      return;
    SmallVector<Update, 4> updates;
    for (auto [cell, j] : cells) {
      std::optional<SparseRow> init;
      if (auto *global = dyn_cast<GlobalVariable>(cell.first);
          global && pred->isEntryBlock() && entryFunction) {
        auto *constant = ConstantFoldLoadFromConst(
            const_cast<Constant *>(global->getInitializer()), values[j]->getType(),
            APInt(dl.getIndexSizeInBits(0), cell.second), dl);
        if (constant)
          init = expression(constant);
      }
      updates.emplace_back(j, std::move(init));
    }
    assign(state, updates);
    for (auto &i : *pred)
      if (writesMemory(i))
        write(state, i, nullptr);
  }

  std::optional<SparseRow> incoming(const PHINode &p, const BasicBlock *pred) const {
    auto *v = p.getIncomingValueForBlock(pred);
    if (!widened.contains(&p))
      return expression(v);
    SparseRow r;
    if (auto *c = dyn_cast<ConstantInt>(v))
      setRowValue(r, values.size(), compact(c->getValue().zext(width + 1)));
    else if (auto *add = dyn_cast<BinaryOperator>(v);
             add && add->getOpcode() == Instruction::Add && add->getOperand(0) == &p &&
             isa<ConstantInt>(add->getOperand(1))) {
      r.emplace_back(index.lookup(&p), APInt(2, 1));
      setRowValue(r, values.size(), compact(cast<ConstantInt>(add->getOperand(1))->getValue().sext(width + 1)));
    } else
      return std::nullopt;
    return r;
  }

  void phis(Space &s, const BasicBlock *dest, const BasicBlock *pred) const {
    SmallVector<Update, 4> updates;
    for (auto &p : dest->phis())
      if (auto it = index.find(&p); it != index.end())
        updates.push_back({it->second, incoming(p, pred)});
    assign(s, updates);
  }
  void projectHeader(Space &s) const {
    for (SparseRow &r : s.rows) {
      auto first = column(r, externalEnd), end = column(r, values.size());
      // SmallVector erases by moving the tail. APInt forbids self-move.
      if (first != end)
        r.erase(first, end);
    }
    s.reduced = false;
  }

  std::vector<Candidate> run() const {
    BasicBlock *header = loop.getHeader();
    DenseMap<BasicBlock *, Space> states;
    Space initial;
    Row anchor = zero(values.size() + 1);
    anchor.back() = APInt(2, 1);
    initial.insert(anchor);
    for (unsigned j = headerSize; j < externalEnd; ++j) {
      Row free = zero(values.size() + 1);
      free[j] = APInt(2, 1);
      initial.insert(std::move(free));
    }
    for (auto *pred : predecessors(header))
      if (!loop.contains(pred)) {
        Space edge = initial;
        initialize(edge, pred);
        phis(edge, header, pred);
        states[header].join(edge);
      }
    // Header states have zero body coordinates. Full rank in the remaining
    // coordinates makes the header annihilator empty, and subsequent joins
    // cannot recover an equality. There is no need to stabilize body states.
    auto fullHeader = [&] {
      return states[header].rows.size() == externalEnd + 1;
    };
    if (fullHeader())
      return {};
    std::deque<BasicBlock *> work{header};
    // All merges are joins, so each strict change increases the dimension.
    // In particular header projection has at most phis+cells+parameters+1 rows.
    while (!work.empty()) {
      auto *block = work.front();
      work.pop_front();
      Space state = states[block];
      for (auto &i : *block)
        if (!isa<PHINode>(i))
          transfer(state, i);
      for (auto *dest : successors(block))
        if (loop.contains(dest)) {
          if (region)
            if (auto *br = dyn_cast<CondBrInst>(block->getTerminator()))
              if (auto *c = region->constants.lookup(br->getCondition()))
                if (br->getSuccessor(c->isZero()) != dest)
                  continue;
          Space edge = state;
          phis(edge, dest, block);
          if (dest == header)
            projectHeader(edge);
          bool changed = states[dest].join(edge);
          if (dest == header && fullHeader())
            return {};
          if (changed && !llvm::is_contained(work, dest))
            work.push_back(dest);
        }
    }
    // Project away all body SSA values before extracting the annihilator.
    std::vector<Row> matrix;
    for (const SparseRow &r : states[header].rows) {
      Row projected = zero(externalEnd + 1);
      for (const auto &[j, value] : r)
        if (j < externalEnd)
          projected[j] = value;
        else if (j == values.size())
          projected.back() = value;
      matrix.push_back(std::move(projected));
    }
    std::vector<Candidate> out;
    // Solve for the values the loop changes. Parameters and the constant are
    // independent of each other, so no relation is over them alone. Cancelling
    // the constant instead ties x + 1, x + 2, ... by growing multiples.
    for (const Row &e : kernel(matrix, externalEnd + 1, headerSize)) {
      Candidate c{header, {}, {}};
      bool hasState = false;
      for (unsigned j = 0; j < externalEnd; ++j) {
        APInt coefficient = e[j].sextOrTrunc(width);
        if (coefficient.isZero())
          continue;
        c.zeroExtendTerms |= !values[j]->getType()->isIntegerTy(width);
        hasState |= j < headerSize;
        if (j >= phiEnd && j < headerSize)
          c.memoryTerms.push_back(values[j]);
        c.terms.push_back({values[j], coefficient});
      }
      if (!hasState)
        continue;
      c.allowed.push_back(ConstantRange(negative(e.back()).sextOrTrunc(width)));
      out.push_back(std::move(c));
    }
    return out;
  }
};
void analyze(Function &f, bool entry, std::vector<Candidate> &out,
             const DenseSet<const Value *> *needed, AffineStats *stats) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  if (li.empty())
    return;
  Leaders leaders = sharedExpressions(dt);
  for (Loop *loop : li.getLoopsInPreorder()) {
    std::vector<unsigned> widths;
    for (auto &p : loop->getHeader()->phis())
      if (p.getType()->isIntegerTy() && (!needed || needed->contains(&p)) &&
          !llvm::is_contained(widths, p.getType()->getIntegerBitWidth()))
        widths.push_back(p.getType()->getIntegerBitWidth());
    Writers writers;
    auto descriptors = loopCells(*loop, needed, writers);
    for (auto &[w, loads] : descriptors)
      if (!llvm::is_contained(widths, w))
        widths.push_back(w);
    RegionHints region(*loop, li, dt);
    for (unsigned w : widths) {
      Hull hull(*loop, w, needed, descriptors[w], writers, entry, leaders);
      if (stats) {
        ++stats->hulls;
        stats->coordinates += hull.values.size();
      }
      auto cs = hull.run();
      if (!region.constants.empty()) {
        Hull specialized(*loop, w, needed, descriptors[w], writers, entry, leaders, &region);
        if (stats) {
          ++stats->hulls;
          stats->coordinates += specialized.values.size();
        }
        for (auto &c : specialized.run())
          if (!llvm::is_contained(cs, c))
            cs.push_back(std::move(c));
      }
      out.insert(out.end(), std::make_move_iterator(cs.begin()),
                 std::make_move_iterator(cs.end()));
    }
  }
}
} // namespace
std::vector<Candidate> sampledAffineCandidates(
    const BasicBlock &header, const CandidateValues &entry, ArrayRef<CandidateValues> failures,
    function_ref<bool(ArrayRef<Candidate>, CandidateValues &)> successor) {
  // Lift every observed bit pattern unsigned. Allow enough bits for a
  // sum of up to two terms per coordinate, so a count of flags cannot wrap to one.
  unsigned width = 1;
  SmallVector<const Value *> coordinates;
  for (const auto &phi : header.phis())
    if (phi.getType()->isIntegerTy() && entry.contains(&phi) &&
        llvm::all_of(failures, [&](const auto &f) { return f.contains(&phi); })) {
      coordinates.push_back(&phi);
      width = std::max(width, phi.getType()->getIntegerBitWidth());
    }
  if (coordinates.size() < 2 || failures.empty())
    return {};
  width += llvm::bit_width(2 * coordinates.size() - 1);
  // Prefer a width expressible by a C invariant witness.
  if (width <= 64)
    width = llvm::bit_ceil(std::max(8u, width));
  std::vector<Candidate> claims;
  for (auto *v : coordinates) {
    if (entry.at(v).getBitWidth() >= width)
      return {};
    Candidate c{&header, {{v, APInt(width, 1)}}, {ConstantRange(entry.at(v).zext(width))}};
    c.zeroExtendTerms = true;
    claims.push_back(std::move(c));
  }

  // Link equal changes by subtraction and opposite changes by addition.
  // With three registers changing together we need both x-y and y-z.
  // Each singleton becomes the next pivot, so n matching singletons
  // give n-1 independent rows. Consume composite rows only once. Each
  // coordinate then occurs at most twice across the whole family, and
  // every successful round still removes at least one row.
  auto excludes = [&](const CandidateValues &f) {
    return llvm::any_of(claims, [&](const Candidate &c) { return refutedByValues(c, f); });
  };
  while (llvm::any_of(failures, excludes)) {
    CandidateValues next;
    if (!successor(claims, next))
      return claims;
    bool grew = false;
    DenseMap<APInt, size_t> pending;
    std::vector<Candidate> kept;
    for (auto [i, c] : llvm::enumerate(claims)) {
      APInt delta = -c.allowed.front().getLower();
      for (const auto &[v, a] : c.terms) {
        auto it = next.find(v);
        if (it == next.end() || it->second.getBitWidth() >= width)
          return {};
        delta += a * it->second.zext(width);
      }
      if (delta.isZero()) {
        kept.push_back(std::move(c));
        continue;
      }
      auto opposite = pending.find(-delta);
      bool add = opposite != pending.end();
      auto match = add ? opposite : pending.find(delta);
      if (match == pending.end()) {
        pending.try_emplace(delta, i);
        continue;
      }
      grew = true;
      auto &other = claims[match->second];
      pending.erase(match);
      const auto &rhs = other.allowed.front().getLower();
      APInt constant = c.allowed.front().getLower() + (add ? rhs : -rhs);
      Candidate row{&header, {}, {ConstantRange(constant)}};
      row.zeroExtendTerms = true;
      if (c.terms.size() == 1) {
        pending.try_emplace(delta, i);
        row.terms = c.terms;
      } else {
        row.terms = std::move(c.terms);
      }
      for (const auto &[v, a] : other.terms)
        row.terms.emplace_back(v, add ? a : -a);
      kept.push_back(std::move(row));
    }
    // An independent change gives no evidence for a new relation.
    // Avoid enumerating the remaining dimensions one at a time.
    if (!grew)
      return {};
    claims = std::move(kept);
  }
  return {};
}

bool isDifference(const Candidate &c) {
  SmallVector<APInt, 2> scales;
  for (const auto &[v, k] : c.terms)
    if (auto *phi = dyn_cast_or_null<PHINode>(v); phi && phi->getParent() == c.header)
      scales.push_back(k);
  return c.memoryTerms.empty() && scales.size() == 2 &&
         (scales[0] + scales[1]).isZero() && (scales[0].isOne() || scales[1].isOne());
}

bool sameAffineEquality(const Candidate &a, const Candidate &b) {
  if (a.memoryTerms != b.memoryTerms || a.header != b.header ||
      a.allowed.size() != 1 || b.allowed.size() != 1 ||
      !a.allowed[0].isSingleElement() || !b.allowed[0].isSingleElement())
    return false;
  unsigned w = a.allowed[0].getBitWidth();
  if (b.allowed[0].getBitWidth() != w) return false;
  using Equation = std::pair<std::map<const Value *, APInt>, APInt>;
  auto normalize = [&](const Candidate &c) -> std::optional<Equation> {
    if (c.modulus || c.ifSignedLE || c.positiveProduct || c.prefixStore ||
        c.witness || c.pointer || c.terms.empty()) return std::nullopt;
    Equation eq{{}, c.allowed[0].getLower()};
    for (const auto &[v, k] : c.terms) {
      if (!v || !v->getType()->isIntegerTy(w) || k.getBitWidth() != w)
        return std::nullopt;
      if (auto *constant = dyn_cast<ConstantInt>(v))
        eq.second -= k * constant->getValue();
      else {
        auto [it, inserted] = eq.first.try_emplace(v, APInt(w, 0));
        it->second += k;
      }
    }
    std::erase_if(eq.first, [](const auto &term) { return term.second.isZero(); });
    return eq;
  };
  auto left = normalize(a), right = normalize(b);
  return left && right && *left == *right;
}
std::vector<Candidate> affineCandidates(const Function &entry,
                                         CandidateCallOptions calls, AffineStats *stats) {
  std::vector<Candidate> out;
  CallSlice slice;
  SmallVector<const Function *> work{&entry};
  SetVector<const Function *> seen;
  while (!work.empty()) {
    auto *f = work.pop_back_val();
    if (f->isDeclaration() || !seen.insert(f))
      continue;
    for (auto &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i))
        if (auto *callee = ir::calledFunction(*call)) {
          work.push_back(callee);
          if (calls.unreachCall) {
            slice.sites[callee].push_back(call);
            if (callee->getName() == "reach_error")
              slice.relevant.insert(f);
          }
        }
  }

  DenseSet<const Value *> needed;
  if (!slice.relevant.empty()) {
    slice.includeCallers();
    // Keep control predicates in property-reaching functions and all
    // writes that could communicate with a later property check.
    SmallVector<const Value *> todo;
    for (auto *f : seen)
      for (auto &i : instructions(f))
        if (isa<StoreInst>(i) || (slice.relevant.contains(f) &&
                                  isa<CondBrInst, SwitchInst, IndirectBrInst>(i)))
          append_range(todo, i.operands());
    while (!todo.empty()) {
      auto *v = todo.pop_back_val();
      if (!needed.insert(v).second)
        continue;
      if (isa<Argument, CallBase>(v))
        slice.addInputs(v, todo);
      else if (auto *i = dyn_cast<Instruction>(v))
        append_range(todo, i->operands());
    }
  }
  for (auto *f : seen)
    analyze(*const_cast<Function *>(f), f == &entry, out,
            slice.relevant.empty() ? nullptr : &needed, stats);
  return out;
}
} // namespace vereda::analysis
