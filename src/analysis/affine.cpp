#include "analysis/affine.h"
#include "analysis/integer_rows.h"
#include "analysis/writes.h"
#include "ir/callee.h"
#include <algorithm>
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <map>
#include <optional>
#include <set>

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
using SparseRow = std::map<unsigned, APInt>;
const APInt &rowValue(const SparseRow &r, unsigned j) {
  static const APInt zero(2, 0);
  auto it = r.find(j);
  return it == r.end() ? zero : it->second;
}
void setRowValue(SparseRow &r, unsigned j, APInt value) {
  if (value.isZero())
    r.erase(j);
  else
    r.insert_or_assign(j, std::move(value));
}
void normalize(SparseRow &r) {
  Row coefficients;
  coefficients.reserve(r.size());
  for (const auto &[j, value] : r)
    coefficients.push_back(value);
  primitive(coefficients);
  auto it = r.begin();
  for (auto &value : coefficients)
    (it++)->second = std::move(value);
}
unsigned pivot(const SparseRow &r) { return r.begin()->first; }
void eliminate(SparseRow &a, const SparseRow &b, unsigned p) {
  auto found = a.find(p);
  if (found == a.end())
    return;
  APInt k = found->second;
  const APInt &scale = b.at(p);
  if (!scale.isOne())
    for (auto &[j, value] : a)
      value = product(value, scale);
  for (const auto &[j, value] : b)
    setRowValue(a, j, sum(rowValue(a, j), negative(product(value, k))));
  normalize(a);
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
        sparse.emplace(j, std::move(r[j]));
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
    rows.push_back(std::move(r));
    llvm::sort(rows,
               [](const SparseRow &a, const SparseRow &b) { return pivot(a) < pivot(b); });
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

struct Hull {
  const RegionHints *region;
  DenseSet<const PHINode *> widened;
  Loop &loop;
  unsigned width;
  DenseSet<const Value *> needed;
  mutable DenseMap<const Value *, std::optional<Row>> expressions;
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
             // An unmodeled constant makes the old transfer opaque. Keep
             // its result coordinate so repeated uses still share it.
             return operand->getType()->isIntegerTy(width) &&
                    (isa<ConstantInt>(operand) ||
                     (!isa<Constant>(operand) && needed.contains(operand)));
           });
  }
  void add(const Value *v) {
    if (!v->getType()->isIntegerTy(width) || isa<Constant>(v) ||
        !needed.contains(v) || inlineArithmetic(v) || index.count(v))
      return;
    index[v] = values.size();
    values.push_back(v);
  }
  Hull(Loop &l, unsigned w, const DenseSet<const Value *> *selection,
       ArrayRef<const LoadInst *> descriptors, const Writers &writers,
       bool entry, const RegionHints *region = nullptr)
      : region(region), loop(l), width(w), dl(l.getHeader()->getModule()->getDataLayout()),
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
          (selection && !selection->contains(v)) || !needed.insert(v).second)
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
        for (auto &v : i.operands())
          if (auto *inst = dyn_cast<Instruction>(v); !inst || !l.contains(inst))
            add(v);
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
  std::optional<Row> expression(const Value *v) const {
    Row r = zero(values.size() + 1);
    if (auto *c = dyn_cast<ConstantInt>(v)) {
      if (c->getBitWidth() != width)
        return std::nullopt;
      r.back() = compact(c->getValue().sext(width + 1));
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
      r[it->second] = APInt(2, 1);
    }
    return r;
  }
  // Apply simultaneous assignments. An absent expression is a fresh free
  // direction, preserving all relations among the other coordinates.
  void assign(Space &s,
              const std::vector<std::pair<unsigned, std::optional<Row>>>
                  &updates) const {
    if (updates.empty() || s.rows.empty())
      return;
    // Evaluate sparse right sides against the old row before writing any
    // coordinate. In particular, edge phis are simultaneous assignments.
    std::vector<std::vector<std::pair<unsigned, APInt>>> expressions;
    for (const auto &[i, e] : updates) {
      auto &terms = expressions.emplace_back();
      if (e)
        for (unsigned j = 0; j < e->size(); ++j)
          if (!(*e)[j].isZero())
            terms.emplace_back(j, (*e)[j]);
    }
    for (SparseRow &r : s.rows) {
      Row results = zero(updates.size());
      for (unsigned u = 0; u < updates.size(); ++u)
        for (const auto &[j, coefficient] : expressions[u])
          if (const APInt &value = rowValue(r, j); !value.isZero())
            results[u] = sum(results[u], product(coefficient, value));
      for (unsigned u = 0; u < updates.size(); ++u)
        setRowValue(r, updates[u].first, std::move(results[u]));
    }
    for (const auto &[i, e] : updates)
      if (!e) {
        SparseRow direction{{i, APInt(2, 1)}};
        s.rows.push_back(std::move(direction));
      }
    // Linear images preserve spans, but may change pivots or collapse rows.
    // Keep the generators through transfers; reduce only at a CFG join.
    s.reduced = false;
  }

  void selectImages(Space &s, unsigned coordinate, std::optional<Row> a,
                    const std::optional<Row> &b) const {
    if (!a || !b) {
      assign(s, {{coordinate, std::nullopt}});
      return;
    }
    // The two images change only this coordinate. If they differ anywhere
    // on the source span, their difference supplies a free direction in it;
    // otherwise the images coincide. This is the exact join, without a
    // matrix copy and elimination for each select.
    std::vector<std::pair<unsigned, APInt>> difference;
    for (unsigned j = 0; j < a->size(); ++j) {
      APInt d = sum((*a)[j], negative((*b)[j]));
      if (!d.isZero())
        difference.emplace_back(j, std::move(d));
    }
    for (const SparseRow &r : s.rows) {
      APInt value(2, 0);
      for (const auto &[j, coefficient] : difference)
        if (const APInt &entry = rowValue(r, j); !entry.isZero())
          value = sum(value, product(coefficient, entry));
      if (!value.isZero()) {
        assign(s, {{coordinate, std::nullopt}});
        return;
      }
    }
    assign(s, {{coordinate, std::move(a)}});
  }

  std::optional<Row> arithmetic(const Instruction &i) const {
    auto *b = dyn_cast<BinaryOperator>(&i);
    if (!b || !affineOperation(*b))
      return std::nullopt; // casts (including extensions) are forgotten
    auto a = expression(b->getOperand(0)), c = expression(b->getOperand(1));
    if (!a || !c)
      return std::nullopt;
    switch (b->getOpcode()) {
    case Instruction::Add:
    case Instruction::Sub:
      for (unsigned j = 0; j < a->size(); ++j)
        (*a)[j] =
            sum((*a)[j], b->getOpcode() == Instruction::Sub ? negative((*c)[j])
                                                            : (*c)[j]);
      return a;
    case Instruction::Mul: {
      auto *k = dyn_cast<ConstantInt>(b->getOperand(1));
      if (!k) {
        k = dyn_cast<ConstantInt>(b->getOperand(0));
        std::swap(a, c);
      }
      if (!k)
        return std::nullopt;
      for (auto &x : *a)
        x = product(x, compact(k->getValue().sext(width + 1)));
      return a;
    }
    case Instruction::Shl: {
      auto *k = dyn_cast<ConstantInt>(b->getOperand(1));
      if (!k || k->getValue().uge(width))
        return std::nullopt;
      APInt factor(width + 2, 1);
      factor <<= k->getZExtValue();
      for (auto &x : *a)
        x = product(x, factor);
      return a;
    }
    default:
      return std::nullopt; // right shifts are not affine maps
    }
  }
  // A precise, full-width store replaces the coordinate. Partial and
  // unplaced writes forget every potentially overlapping coordinate.
  void write(Space &state, const Instruction &i, const CallBase *site) const {
    auto *store = dyn_cast<StoreInst>(&i);
    Address dest = store ? address(store->getPointerOperand(), dl, site) : Address{};
    Type *ty = store ? store->getValueOperand()->getType() : nullptr;
    uint64_t bytes = ty && !dl.getTypeStoreSize(ty).isScalable()
                         ? dl.getTypeStoreSize(ty).getFixedValue() : UINT64_MAX;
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
        assign(state, {{j, expression(store->getValueOperand())}});
      else
        assign(state, {{j, std::nullopt}});
    }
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
        Row r = zero(values.size() + 1);
        r[cell->second] = APInt(2, 1);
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
    for (auto [cell, j] : cells) {
      std::optional<Row> init;
      if (auto *global = dyn_cast<GlobalVariable>(cell.first);
          global && pred->isEntryBlock() && entryFunction) {
        auto *constant = ConstantFoldLoadFromConst(
            const_cast<Constant *>(global->getInitializer()), values[j]->getType(),
            APInt(dl.getIndexSizeInBits(0), cell.second), dl);
        if (constant)
          init = expression(constant);
      }
      assign(state, {{j, std::move(init)}});
    }
    for (auto &i : *pred)
      if (writesMemory(i))
        write(state, i, nullptr);
  }

  std::optional<Row> incoming(const PHINode &p, const BasicBlock *pred) const {
    auto *v = p.getIncomingValueForBlock(pred);
    if (!widened.contains(&p))
      return expression(v);
    Row r = zero(values.size() + 1);
    if (auto *c = dyn_cast<ConstantInt>(v))
      r.back() = compact(c->getValue().zext(width + 1));
    else if (auto *add = dyn_cast<BinaryOperator>(v);
             add && add->getOpcode() == Instruction::Add && add->getOperand(0) == &p &&
             isa<ConstantInt>(add->getOperand(1))) {
      r[index.lookup(&p)] = APInt(2, 1);
      r.back() = compact(cast<ConstantInt>(add->getOperand(1))->getValue().sext(width + 1));
    } else
      return std::nullopt;
    return r;
  }

  void phis(Space &s, const BasicBlock *dest, const BasicBlock *pred) const {
    std::vector<std::pair<unsigned, std::optional<Row>>> updates;
    for (auto &p : dest->phis())
      if (auto it = index.find(&p); it != index.end())
        updates.push_back({it->second, incoming(p, pred)});
    assign(s, updates);
  }
  void projectHeader(Space &s) const {
    for (SparseRow &r : s.rows) {
      auto it = r.lower_bound(externalEnd);
      while (it != r.end() && it->first < values.size())
        it = r.erase(it);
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
    for (const Row &e : kernel(matrix, externalEnd + 1)) {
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
      Hull hull(*loop, w, needed, descriptors[w], writers, entry);
      if (stats) {
        ++stats->hulls;
        stats->coordinates += hull.values.size();
      }
      auto cs = hull.run();
      if (!region.constants.empty()) {
        Hull specialized(*loop, w, needed, descriptors[w], writers, entry, &region);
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
  SmallVector<const Function *> work{&entry}, seen;
  while (!work.empty()) {
    auto *f = work.pop_back_val();
    if (f->isDeclaration() || llvm::is_contained(seen, f))
      continue;
    seen.push_back(f);
    for (auto &b : *f)
      for (auto &i : b)
        if (auto *call = dyn_cast<CallBase>(&i))
          if (auto *callee = ir::calledFunction(*call))
            work.push_back(callee);
  }
  DenseSet<const Value *> needed;
  const DenseSet<const Value *> *selection = nullptr;
  if (calls.unreachCall) {
    DenseMap<const Function *, SmallVector<const CallBase *>> sites;
    SmallVector<const Function *> targets;
    for (auto *f : seen)
      for (auto &b : *f)
        for (auto &i : b)
          if (auto *call = dyn_cast<CallBase>(&i))
            if (auto *callee = ir::calledFunction(*call)) {
              sites[callee].push_back(call);
              if (callee->getName() == "reach_error")
                targets.push_back(f);
            }
    DenseSet<const Function *> relevant;
    while (!targets.empty()) {
      auto *f = targets.pop_back_val();
      if (relevant.insert(f).second)
        for (auto *site : sites[f])
          targets.push_back(site->getFunction());
    }
    // Match the octagon call relevance: private callee loops enter through
    // actual data dependencies. Seed control predicates in property-reaching
    // functions and writes that can communicate with a later property check.
    // Keeping every such predicate/write is conservative; no path is pruned.
    SmallVector<const Value *> todo;
    if (!relevant.empty()) {
      selection = &needed;
      for (auto *f : seen)
        for (auto &b : *f)
          for (auto &i : b)
            if ((relevant.contains(f) &&
                 isa<CondBrInst, SwitchInst, IndirectBrInst>(i)) ||
                isa<StoreInst>(i))
              for (auto &v : i.operands())
                todo.push_back(v);
    }
    while (!todo.empty()) {
      auto *v = todo.pop_back_val();
      if (!needed.insert(v).second)
        continue;
      if (auto *arg = dyn_cast<Argument>(v)) {
        for (auto *site : sites[arg->getParent()])
          if (auto *actual = ir::calledArgument(*site, *arg))
            todo.push_back(actual);
      } else if (auto *call = dyn_cast<CallBase>(v)) {
        if (auto *callee = ir::calledFunction(*call))
          for (auto &b : *callee)
            if (auto *ret = dyn_cast<ReturnInst>(b.getTerminator());
                ret && ret->getReturnValue())
              todo.push_back(ret->getReturnValue());
      } else if (auto *i = dyn_cast<Instruction>(v)) {
        for (auto &operand : i->operands())
          todo.push_back(operand);
      }
    }
  }
  for (auto *f : seen)
    analyze(*const_cast<Function *>(f), f == &entry, out, selection, stats);
  return out;
}
} // namespace vereda::analysis
