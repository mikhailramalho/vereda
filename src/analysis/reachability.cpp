#include "analysis/reachability.h"
#include "analysis/numerical.h"
#include "analysis/writes.h"
#include "ir/address_integers.h"
#include "ir/callee.h"
#include "util/persistent_array.h"
#include <deque>
#include <functional>
#include <llvm/ADT/BitVector.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/PostDominators.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <map>
#include <optional>
#include <set>
#include <tuple>

using namespace llvm;

namespace vereda::analysis {

// A defined object's address is private to the memory model until exposed.
// Only direct, whole-object accesses are allowed, and no asm may name it.
// Exclude model state, whose implicit uses need not be LLVM operands.
static bool privateScalar(const GlobalVariable &g) {
  if (!g.hasDefinitiveInitializer() || g.getAddressSpace() || g.isThreadLocal() ||
      g.getName().starts_with("__vereda_") || !g.getValueType()->isIntegerTy() ||
      g.getValueType()->getIntegerBitWidth() % 8)
    return false;
  return all_of(g.users(), [&](const User *user) {
    if (auto *store = dyn_cast<StoreInst>(user))
      // A summarized model can also update its own globals directly.
      return store->isSimple() && store->getPointerOperand() == &g &&
             store->getValueOperand()->getType() == g.getValueType() &&
             !store->getFunction()->getMetadata("vereda.linked.model");
    auto *read = dyn_cast<LoadInst>(user);
    return read && read->isSimple() && read->getType() == g.getValueType();
  });
}

// Only skip the conversion dispatch for a terminated literal and matching
// promoted arguments. Other formats, including %n, need the ordinary walk.
static bool simpleLiteral(CallBase &call, Function &f, Value *literal) {
  unsigned arg = f.arg_size();
  StringRef bytes;
  if (!literal || !getConstantStringInfo(literal, bytes, false) || !bytes.contains('\0'))
    return false;
  StringRef fmt = bytes.take_front(bytes.find('\0'));
  while (fmt.contains('%')) {
    fmt = fmt.drop_front(fmt.find('%') + 1);
    if (fmt.empty())
      return false;
    char conv = fmt.front();
    fmt = fmt.drop_front();
    if (conv == '%')
      continue;
    if (arg == call.arg_size())
      return false;
    Type *type = call.getArgOperand(arg++)->getType();
    if (conv == 's' ? !type->isPointerTy()
                    : !StringRef("cdiouxX").contains(conv) || !type->isIntegerTy(32))
      return false;
  }
  return true;
}

// Read an exact initializer field. In particular, never fold padding or
// partly undefined bytes to a convenient tag or pointer.
static Constant *field(GlobalVariable &global, uint64_t offset, Type *type) {
  const DataLayout &dl = global.getDataLayout();
  Constant *value = global.getInitializer();
  while (value && value->getType() != type) {
    Type *t = value->getType();
    if (auto *s = dyn_cast<StructType>(t)) {
      const StructLayout *layout = dl.getStructLayout(s);
      if (offset >= layout->getSizeInBytes())
        return nullptr;
      unsigned i = layout->getElementContainingOffset(offset);
      offset -= layout->getElementOffset(i);
      value = value->getAggregateElement(i);
    } else if (auto *a = dyn_cast<ArrayType>(t)) {
      uint64_t bytes = dl.getTypeAllocSize(a->getElementType());
      if (!bytes || offset / bytes >= a->getNumElements())
        return nullptr;
      value = value->getAggregateElement(unsigned(offset / bytes));
      offset %= bytes;
    } else
      return nullptr;
  }
  return offset ? nullptr : value;
}

// Accept constant GEPs and full-width pointer arithmetic. Keep the base
// explicit so that a guard on another row cannot justify this load.
static Value *address(Value *v, uint64_t &offset, const DataLayout &dl) {
  int64_t n;
  Value *base = GetPointerBaseWithConstantOffset(v, n, dl);
  offset = n;
  auto *cast = dyn_cast<Operator>(base);
  if (!cast || cast->getOpcode() != Instruction::IntToPtr || n)
    return base;
  auto *add = dyn_cast<Operator>(cast->getOperand(0));
  if (!add || add->getOpcode() != Instruction::Add ||
      !add->getType()->isIntegerTy(dl.getPointerSizeInBits()))
    return base;
  Value *ptr = ir::addressOperand(add->getOperand(0));
  auto *delta = dyn_cast<ConstantInt>(add->getOperand(1));
  if (!ptr || !delta)
    return base;
  offset = delta->getZExtValue();
  return ptr;
}

// Retention in llvm.compiler.used alone does not expose a pointer.
static bool unusedConstant(User *user) {
  SmallVector<User *> pending{user};
  SmallPtrSet<User *, 8> seen;
  while (!pending.empty()) {
    User *u = pending.pop_back_val();
    if (!seen.insert(u).second)
      continue;
    if (auto *g = dyn_cast<GlobalVariable>(u)) {
      if (g->getName() == "llvm.compiler.used" && g->use_empty())
        continue;
      if (!g->hasInitializer() || g->isExternallyInitialized() || !g->isConstant())
        return false;
    } else if (!isa<ConstantAggregate>(u))
      return false;
    pending.append(u->user_begin(), u->user_end());
  }
  return true;
}

// Audit the complete address-use graph. The table can be referenced by
// a single initializer slot in a descriptor. Audit that descriptor too,
// allowing disjoint updates but no other reader of the table pointer.
static bool privateTable(GlobalVariable &table, PHINode &row, LoadInst *seed,
                         GlobalVariable *descriptor, uint64_t slot) {
  const DataLayout &dl = table.getDataLayout();
  SmallVector<Value *> pending{&table};
  SmallPtrSet<Value *, 16> seen;
  if (descriptor)
    pending.push_back(descriptor);
  auto disjoint = [&](uint64_t off, Type *type) {
    TypeSize bytes = dl.getTypeStoreSize(type);
    uint64_t size = dl.getTypeAllocSize(descriptor->getValueType());
    return !bytes.isScalable() && off <= size && bytes <= size - off &&
           (off >= slot + dl.getPointerSize() || off + bytes <= slot);
  };
  while (!pending.empty()) {
    Value *v = pending.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    for (Use &use : v->uses()) {
      User *u = use.getUser();
      if (u == &row || u == seed) {
        pending.push_back(u);
        continue;
      }
      if (auto *load = dyn_cast<LoadInst>(u)) {
        if (!load->isSimple())
          return false;
        if (descriptor) {
          uint64_t off;
          Value *base = address(v, off, dl);
          if (base != &row && base != &table &&
              (base != descriptor || !disjoint(off, load->getType())))
            return false;
        }
        continue;
      }
      if (auto *store = dyn_cast<StoreInst>(u)) {
        uint64_t off;
        if (!descriptor || use.getOperandNo() != 1 || !store->isSimple() ||
            address(v, off, dl) != descriptor ||
            !disjoint(off, store->getValueOperand()->getType()))
          return false;
        continue;
      }
      if (auto *call = dyn_cast<CallInst>(u)) {
        Function *f = call->getCalledFunction();
        if (!f || f->isDeclaration() || f->getMetadata("vereda.linked.model") ||
            !call->isArgOperand(&use) || call->getArgOperandNo(&use) >= f->arg_size() ||
            !f->getArg(call->getArgOperandNo(&use))->use_empty())
          return false;
        continue;
      }
      if (descriptor && v == &table && table.hasOneUse()) {
        while (isa<ConstantAggregate>(u) && u->hasOneUse())
          u = *u->user_begin();
        if (u == descriptor)
          continue;
        return false;
      }
      if (isa<ConstantAggregate>(u) && unusedConstant(u))
        continue;
      auto *op = dyn_cast<Operator>(u);
      if (!op || use.getOperandNo() ||
          !(isa<GEPOperator>(op) || ir::addressOperand(op) ||
            op->getOpcode() == Instruction::IntToPtr ||
            (op->getOpcode() == Instruction::Add && isa<ConstantInt>(op->getOperand(1)))))
        return false;
      pending.push_back(u);
    }
  }
  return true;
}

// Enumerate a constant-stride pointer recurrence up to a proven exit.
// A dominating edge can rule out the call, the backedge, or both. Without
// a proven stop the next load could be beyond the initializer.
static bool tableFormat(CallBase &call, Function &f, LoadInst &format) {
  const DataLayout &dl = call.getDataLayout();
  if (!format.isSimple() || format.getPointerAddressSpace() || !format.getType()->isPointerTy() ||
      dl.getPointerSizeInBits() > 64)
    return false;
  uint64_t offset;
  auto *row = dyn_cast<PHINode>(address(format.getPointerOperand(), offset, dl));
  if (!row || row->getNumIncomingValues() != 2 || !row->getType()->isPointerTy() ||
      row->getType()->getPointerAddressSpace())
    return false;
  DominatorTree dt(*call.getFunction());
  LoopInfo loops(dt);
  Loop *loop = loops.getLoopFor(row->getParent());
  if (!loop || loop->getHeader() != row->getParent() || !loop->getLoopLatch() ||
      !loop->getLoopPredecessor() || !loop->contains(call.getParent()))
    return false;
  BasicBlock *latch = loop->getLoopLatch();
  uint64_t stride;
  Value *next = row->getIncomingValueForBlock(latch);
  if (!isa<GEPOperator>(next) || address(next, stride, dl) != row || !stride || offset >= stride)
    return false;
  Value *first = row->getIncomingValueForBlock(loop->getLoopPredecessor());
  auto *seed = dyn_cast<LoadInst>(first);
  GlobalVariable *descriptor = nullptr;
  uint64_t slot = 0;
  auto valid = [](GlobalVariable *g) {
    return g && g->hasInitializer() && !g->isExternallyInitialized() && !g->isThreadLocal() &&
           !g->getAddressSpace() && !g->getName().starts_with("__vereda_");
  };
  if (seed) {
    descriptor = dyn_cast<GlobalVariable>(address(seed->getPointerOperand(), slot, dl));
    if (!valid(descriptor) || !seed->isSimple() || seed->getPointerAddressSpace())
      return false;
    first = field(*descriptor, slot, seed->getType());
  }
  auto *table = dyn_cast_or_null<GlobalVariable>(first);
  if (!valid(table) || table == descriptor || !privateTable(*table, *row, seed, descriptor, slot))
    return false;
  uint64_t size = dl.getTypeAllocSize(table->getValueType());
  for (uint64_t pos = 0; stride <= size - pos; pos += stride) {
    bool skip = false, stop = false;
    for (auto *block : loop->blocks()) {
      auto *br = dyn_cast<CondBrInst>(block->getTerminator());
      auto *cmp = br ? dyn_cast<ICmpInst>(br->getCondition()) : nullptr;
      if (!cmp)
        continue;
      auto *tag = dyn_cast<LoadInst>(cmp->getOperand(0));
      auto *rhs = dyn_cast<ConstantInt>(cmp->getOperand(1));
      uint64_t at;
      if (!tag || !tag->isSimple() || tag->getPointerAddressSpace() || !rhs ||
          rhs->getBitWidth() % 8 || address(tag->getPointerOperand(), at, dl) != row ||
          at >= stride)
        continue;
      auto *lhs = dyn_cast_or_null<ConstantInt>(field(*table, pos + at, tag->getType()));
      if (!lhs)
        continue;
      bool taken = ICmpInst::compare(lhs->getValue(), rhs->getValue(), cmp->getPredicate());
      BasicBlockEdge excluded(block, br->getSuccessor(taken ? 1 : 0));
      skip |= dt.dominates(excluded, call.getParent());
      stop |= dt.dominates(excluded, latch);
    }
    if (!skip && !simpleLiteral(call, f, field(*table, pos + offset, format.getType())))
      return false;
    if (stop)
      return true;
  }
  return false;
}

static bool simpleFormat(CallBase &call, Function &f) {
  if (!f.isVarArg() || !f.arg_size() || call.arg_size() < f.arg_size())
    return false;
  Value *format = call.getArgOperand(f.arg_size() - 1);
  if (auto *load = dyn_cast<LoadInst>(format))
    return tableFormat(call, f, *load);
  return simpleLiteral(call, f, format);
}

namespace {

// Forward ranges of every private scalar and register at each program point.
// Calls join their inputs at the callee's entry. After a call, a scalar the
// callee may write has its joined value at the callee's returns; any other
// keeps the value it had before the call.
//
// A join loses which value of a lock goes with which value of a flag. When the
// first walk reaches an error call, a later one keeps the states apart by the
// value of one scalar that guards it. Only the constants the program gives that
// scalar or compares it with count, so a point has at most one state for each,
// and one for the rest.
class Scan {
public:
  Scan(Function &entry, bool pragmaBounds, std::vector<const Instruction *> &unknownTargets)
      : entry(entry), pragmaBounds(pragmaBounds), unknownTargets(unknownTargets) {}

  Exclusion run() {
    collect();
    top =
        Ranges::build(scalars.size(), [&](unsigned i) { return full(scalars[i]->getValueType()); });
    if (!walk({}) && (reached.empty() || !splitWalks()))
      return Exclusion::None;
    return cut ? Exclusion::Invariant : Exclusion::NoTarget;
  }

  // A back edge or another caller can take a constant away. Export only the
  // final input at the header, of the scalars that decided a branch.
  void exportFacts(std::vector<ScalarFact> &facts) {
    DenseMap<const Instruction *, SmallVector<const Point *, 2>> at;
    for (const Point &point : inputs.list)
      at[point.next].push_back(&point);
    for (Function &f : *entry.getParent()) {
      if (f.isDeclaration() || !at.contains(&f.getEntryBlock().front()))
        continue;
      DominatorTree dt(f);
      LoopInfo loops(dt);
      for (Loop *loop : loops.getLoopsInPreorder())
        if (auto input = at.find(&loop->getHeader()->front()); input != at.end())
          for (GlobalVariable *g : deciding) {
            auto it = index.find(g);
            ConstantRange value = it == index.end()
                                      ? valueOf(g->getInitializer())
                                      : ConstantRange::getEmpty(width(g->getValueType()));
            if (it != index.end())
              for (const Point *point : input->second)
                value = value.unionWith(point->state.scalars.get(it->second));
            if (const APInt *known = value.getSingleElement())
              facts.push_back({loop->getHeader(), g, ConstantInt::get(entry.getContext(), *known)});
          }
    }
  }

private:
  using Ranges = util::PersistentArray<ConstantRange>;
  // The registers are those of the function in hand that a later block or a
  // return from a call may read, each with its latest value.
  struct State {
    Ranges scalars, registers;
  };
  // The states that share a value of the scalar in hand (0: none of its
  // constants) are one point; so are a function's calls that agree on it.
  struct Context;
  struct Point {
    Context *context;
    Instruction *next;
    State state;
    unsigned sequence = 0;
  };
  struct Return {
    Ranges scalars;
    ConstantRange value;
  };
  struct Context {
    Function *function = nullptr;
    std::map<unsigned, Return> returns;
    SmallSetVector<Point *, 4> continuations;
  };
  struct Points {
    DenseMap<std::tuple<Context *, Instruction *, unsigned>, Point *> index;
    std::deque<Point> list;
  };
  // What a register is worth here: its value, or for a pointer whether it is
  // not null.
  static bool tracked(const Type *type) {
    return type->isIntegerTy() || (type->isPointerTy() && !type->getPointerAddressSpace());
  }
  static unsigned width(const Type *type) {
    return type->isIntegerTy() ? type->getIntegerBitWidth() : 1;
  }
  static ConstantRange full(const Type *type) { return ConstantRange::getFull(width(type)); }
  static ConstantRange valueOf(const Value *v) {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return ConstantRange(c->getValue());
    if (isa<ConstantPointerNull>(v))
      return numerical::zeroRange(1);
    if (auto *g = dyn_cast<GlobalObject>(v); g && !g->hasExternalWeakLinkage())
      return ConstantRange(APInt(1, 1));
    return full(v->getType());
  }

  // Joins now into old, what of is worth, whose ends then stop only at the
  // constants it may meet; whether that changed it.
  bool join(ConstantRange &old, const ConstantRange &now, const Value &of) {
    if (old.contains(now))
      return false;
    old = numerical::widenToThresholds(old, now, thresholds(of, old.getBitWidth()));
    return true;
  }

  // The constants that a register, a scalar or the result of a function may be
  // given, and those that comparisons and switches of the function in hand test
  // it against, also through arithmetic. With each go its neighbours, where a
  // strict comparison ends, and with all the least and the largest number,
  // signed and unsigned.
  ArrayRef<APInt> thresholds(const Value &of, unsigned width) {
    auto [it, fresh] = thresholdsOf.try_emplace(&of);
    auto &out = it->second;
    if (!fresh)
      return out;
    auto add = [&](const APInt &c) {
      if (c.getActiveBits() <= width || c.getSignificantBits() <= width) {
        APInt v = c.sextOrTrunc(width);
        out.append({v - 1, v, v + 1});
      }
    };
    add(APInt(width, 0));
    add(APInt::getSignedMinValue(width));
    auto constant = [&](const Value *v) {
      if (auto *c = dyn_cast_or_null<ConstantInt>(v))
        add(c->getValue());
    };
    if (auto *g = dyn_cast<GlobalVariable>(&of)) {
      constant(g->getInitializer());
      for (const User *user : g->users())
        if (auto *store = dyn_cast<StoreInst>(user))
          constant(store->getValueOperand());
    } else if (auto *f = dyn_cast<Function>(&of)) {
      for (const BasicBlock &block : *f)
        if (auto *end = dyn_cast<ReturnInst>(block.getTerminator()))
          constant(end->getReturnValue());
    } else if (auto *arg = dyn_cast<Argument>(&of)) {
      for (const User *user : arg->getParent()->users())
        if (auto *call = dyn_cast<CallBase>(user); call && call->getCalledOperand() == arg->getParent())
          constant(ir::calledArgument(*call, *arg));
    }
    SmallVector<const Value *> work{&of};
    SmallPtrSet<const Value *, 16> seen;
    while (!work.empty()) {
      const Value *v = work.pop_back_val();
      if (isa<PHINode, SelectInst>(v))
        for (const Value *operand : cast<User>(v)->operands())
          constant(operand);
      for (const User *user : v->users())
        if (isa<ICmpInst, SwitchInst>(user)) {
          for (const Value *operand : user->operands())
            constant(operand);
        } else if ((isa<PHINode, SelectInst, BinaryOperator, CastInst, FreezeInst>(user) ||
                    (isa<GlobalVariable>(of) && isa<LoadInst>(user)) ||
                    (isa<Function>(of) && isa<CallBase>(user))) &&
                   seen.insert(user).second)
          work.push_back(user);
    }
    llvm::sort(out, [](const APInt &a, const APInt &b) { return a.ult(b); });
    out.erase(llvm::unique(out), out.end());
    return out;
  }

  void collect() {
    Module &m = *entry.getParent();
    SmallPtrSet<const GlobalVariable *, 8> named;
    DenseMap<Function *, SmallPtrSet<Function *, 8>> callers;
    DenseMap<Function *, SmallSetVector<Function *, 8>> callees;
    for (Function &f : m)
      for (Instruction &i : instructions(f))
        if (auto *call = dyn_cast<CallBase>(&i)) {
          if (call->isInlineAsm())
            named.insert_range(ir::asmMutableGlobals(*call));
          else if (Function *callee = ir::calledFunction(*call)) {
            callers[callee].insert(&f);
            callees[&f].insert(callee);
          }
        }
    SmallVector<Function *> calls; // callees before callers
    SmallPtrSet<Function *, 32> seen;
    std::function<void(Function &)> walk = [&](Function &f) {
      if (f.isDeclaration() || !seen.insert(&f).second)
        return;
      // A lookup that added an entry would move the sets being read above.
      if (auto it = callees.find(&f); it != callees.end())
        for (Function *callee : it->second)
          walk(*callee);
      calls.push_back(&f);
    };
    walk(entry);
    for (Function *f : reverse(calls))
      for (BasicBlock *block : ReversePostOrderTraversal<Function *>(f))
        order[block] = order.size();
    for (const auto &fragment : m.getModuleInlineAsm()) {
      SmallVector<StringRef, 8> names;
      ir::asmNames(fragment.Asm, names);
      for (StringRef name : names)
        if (auto *g = dyn_cast_or_null<GlobalVariable>(ir::asmSymbol(m, name)))
          named.insert(g);
    }
    for (GlobalVariable &g : m.globals())
      if (!named.contains(&g) && privateScalar(g)) {
        // Only a scalar that changes needs a value at each point.
        if (any_of(g.users(), IsaPred<StoreInst>)) {
          index[&g] = scalars.size();
          scalars.push_back(&g);
        } else
          fixed.insert(&g);
      }
    for (Function &f : m)
      writes[&f].resize(scalars.size()), uses[&f].resize(scalars.size());
    for (unsigned n = 0; n < scalars.size(); ++n)
      for (User *user : scalars[n]->users()) {
        Function *f = cast<Instruction>(user)->getFunction();
        uses[f].set(n);
        if (isa<StoreInst>(user))
          writes[f].set(n);
      }
    // What a function touches includes what its callees do.
    for (auto *touched : {&writes, &uses}) {
      SmallVector<Function *> changed;
      for (Function &f : m)
        changed.push_back(&f);
      while (!changed.empty()) {
        Function *f = changed.pop_back_val();
        for (Function *caller : callers[f])
          if ((*touched)[f].test((*touched)[caller])) { // f touches one its caller does not
            (*touched)[caller] |= (*touched)[f];
            changed.push_back(caller);
          }
      }
    }
  }

  // The registers of f a state holds, all unknown. An operand of a comparison
  // held is held too, for the branch that tests it later. The slots follow the
  // dominator tree: where paths meet, only a register from a block above still
  // has uses, so all below the immediate dominator are one range to forget.
  const Ranges &registers(Function &f) {
    if (!key)
      return none;
    auto [it, fresh] = frames.try_emplace(&f);
    if (!fresh)
      return it->second;
    SmallVector<unsigned> widths;
    auto hold = [&](Value &v) {
      slots[&v] = widths.size();
      held[&f].push_back(&v);
      widths.push_back(width(v.getType()));
    };
    for (Argument &arg : f.args())
      if (tracked(arg.getType()))
        hold(arg);
    DominatorTree tree(f);
    DenseMap<const DomTreeNode *, unsigned> own; // the end of a block's own slots
    SmallVector<std::pair<DomTreeNode *, bool>> work{{tree.getRootNode(), false}};
    while (!work.empty()) {
      auto [node, done] = work.pop_back_val();
      if (done) {
        for (DomTreeNode *below : *node)
          stale[below->getBlock()] = {own[node], unsigned(widths.size())};
        continue;
      }
      BasicBlock &block = *node->getBlock();
      bool calls = any_of(block, [](Instruction &i) {
        auto *call = dyn_cast<CallBase>(&i);
        Function *callee = call && !call->isInlineAsm() ? ir::calledFunction(*call) : nullptr;
        return callee && !callee->isDeclaration();
      });
      for (Instruction &i : reverse(block))
        if (tracked(i.getType()) && (isa<PHINode>(i) || any_of(i.users(), [&](User *user) {
                                       return calls || isa<PHINode>(user) ||
                                              cast<Instruction>(user)->getParent() != &block ||
                                              (isa<ICmpInst, ZExtInst, SExtInst>(user) &&
                                               slots.contains(user));
                                     })))
          hold(i);
      own[node] = widths.size();
      work.push_back({node, true});
      for (DomTreeNode *below : *node)
        work.push_back({below, false});
    }
    return it->second = Ranges::build(
               widths.size(), [&](unsigned i) { return ConstantRange::getFull(widths[i]); });
  }

  // Which constant of the scalar in hand the state holds, counted from 1.
  unsigned part(const Ranges &state) const {
    const APInt *value = key ? state.get(*key).getSingleElement() : nullptr;
    auto it = value ? find(constants, *value) : constants.end();
    return it == constants.end() ? 0 : it - constants.begin() + 1;
  }

  // Walks from the entry with the states kept apart by the scalar. False: an
  // effect the analysis does not know, or the walk can no longer succeed.
  bool walk(std::optional<unsigned> scalar) {
    key = scalar;
    constants.clear();
    if (key) {
      auto add = [&](Value *v) {
        if (auto *c = dyn_cast<ConstantInt>(v); c && !is_contained(constants, c->getValue()))
          constants.push_back(c->getValue());
      };
      GlobalVariable *g = scalars[*key];
      add(g->getInitializer());
      for (User *user : g->users())
        if (auto *store = dyn_cast<StoreInst>(user))
          add(store->getValueOperand());
        else
          for (User *test : user->users())
            if (isa<ICmpInst, SwitchInst>(test))
              for (Value *operand : test->operands())
                add(operand);
    }
    contexts.clear();
    inputs = Points();
    before = Points();
    pending.clear();
    reached.clear();
    Ranges first = Ranges::build(scalars.size(),
                                 [&](unsigned i) { return valueOf(scalars[i]->getInitializer()); });
    // The arguments are the caller's, whatever main's own calls pass.
    Context &context = contexts[{&entry, part(first)}];
    context.function = &entry;
    State start{first, registers(entry)};
    for (Argument &arg : entry.args())
      if (tracked(arg.getType()))
        put(arg, full(arg.getType()), start);
    enter(context, &entry.getEntryBlock().front(), start);
    // The values are final once a visit of every reached point changes none.
    do {
      while (!pending.empty()) {
        Point *point = std::get<2>(*pending.begin());
        pending.erase(pending.begin());
        if (!visit(*point))
          return false;
      }
      grew = false;
      for (unsigned n = 0, size = inputs.list.size(); n < size; ++n)
        if (!visit(inputs.list[n]))
          return false;
    } while (grew);
    return true;
  }

  // Settles every goal, with one scalar at a time. An execution that calls
  // reach_error meets some goal first. No walk stops before that goal, so one
  // that never reaches it excludes the execution.
  bool splitWalks() {
    for (Function &f : *entry.getParent())
      for (Instruction &i : instructions(f))
        if (errorCall(i))
          goals.insert(cast<CallBase>(&i));
    for (unsigned n = 0; n < goals.size(); ++n) {
      CallBase *goal = goals[n];
      // A call that nothing in its function decides is up to the callers.
      if (guardScalars(*goal, guards[goal]))
        continue;
      for (Function &f : *entry.getParent())
        for (Instruction &i : instructions(f))
          if (auto *call = dyn_cast<CallBase>(&i);
              call && !call->isInlineAsm() && ir::calledFunction(*call) == goal->getFunction())
            goals.insert(call);
    }
    open = goals;
    tried.resize(scalars.size());
    for (CallBase *goal : goals)
      for (unsigned n : guards[goal]) {
        if (!open.contains(goal))
          break;
        if (tried.test(n))
          continue;
        tried.set(n);
        wanted.clear();
        for (CallBase *other : open)
          if (guards[other].contains(n))
            wanted.insert(other);
        if (walk(n)) {
          deciding.insert(scalars[n]);
          open.remove_if([&](CallBase *other) { return !reached.contains(other); });
        } else if (!wanted.empty())
          return false;
      }
    return open.empty();
  }

  // Whether to give up the walk: it, or all of them, can no longer succeed.
  bool reach(CallBase *goal) {
    reached.insert(goal);
    if (!key || !open.contains(goal))
      return !key;
    if (all_of(guards[goal], [&](unsigned n) { return tried.test(n); }))
      return true;
    wanted.remove(goal);
    return wanted.empty();
  }

  // The branches that decide whether a block runs, once its function does.
  const SmallVector<BasicBlock *, 2> &deciders(BasicBlock &block) {
    Function &f = *block.getParent();
    if (decidersOf.try_emplace(&f.getEntryBlock()).second) {
      PostDominatorTree tree(f);
      for (BasicBlock &from : f) {
        auto *own = tree.getNode(&from);
        if (!own || succ_size(&from) < 2)
          continue;
        for (BasicBlock *to : successors(&from))
          for (auto *node = tree.getNode(to); node && node != own->getIDom() && node->getBlock();
               node = node->getIDom())
            decidersOf[node->getBlock()].push_back(&from);
      }
    }
    return decidersOf[&block];
  }

  // The scalars read by the nearest conditions that decide whether the call
  // runs, looking through arguments, results and the branches that choose a
  // phi's value. False: nothing in its function decides it.
  bool guardScalars(CallBase &goal, SmallSetVector<unsigned, 4> &out) {
    SmallPtrSet<BasicBlock *, 16> blocks;
    SmallPtrSet<Value *, 32> seen;
    SmallVector<Value *> work;
    auto condition = [&](BasicBlock *block) {
      Instruction *end = block->getTerminator();
      if (isa<CondBrInst, SwitchInst>(end))
        work.push_back(end->getOperand(0));
    };
    SmallVector<BasicBlock *> near{goal.getParent()};
    if (deciders(*near.front()).empty())
      return false;
    while (out.empty() && !near.empty()) {
      SmallVector<BasicBlock *> next;
      for (BasicBlock *block : near)
        for (BasicBlock *from : deciders(*block))
          if (blocks.insert(from).second) {
            condition(from);
            next.push_back(from);
          }
      near = std::move(next);
      while (!work.empty()) {
        Value *v = work.pop_back_val();
        if (!v || !seen.insert(v).second)
          continue;
        if (auto *load = dyn_cast<LoadInst>(v)) {
          auto it = index.find(dyn_cast<GlobalVariable>(load->getPointerOperand()));
          if (it != index.end())
            out.insert(it->second);
        } else if (auto *arg = dyn_cast<Argument>(v)) {
          for (User *user : arg->getParent()->users())
            if (auto *call = dyn_cast<CallBase>(user);
                call && call->getCalledOperand() == arg->getParent())
              work.push_back(ir::calledArgument(*call, *arg));
        } else if (auto *call = dyn_cast<CallBase>(v)) {
          if (Function *f = call->isInlineAsm() ? nullptr : ir::calledFunction(*call))
            for (BasicBlock &block : *f)
              if (auto *end = dyn_cast<ReturnInst>(block.getTerminator()))
                work.push_back(end->getReturnValue());
        } else if (auto *i = dyn_cast<Instruction>(v)) {
          work.append(i->value_op_begin(), i->value_op_end());
          if (auto *phi = dyn_cast<PHINode>(i))
            for (BasicBlock *from : phi->blocks()) {
              condition(from);
              for (BasicBlock *before : deciders(*from))
                condition(before);
            }
        }
      }
    }
    return true;
  }

  static bool errorCall(const Instruction &i) {
    auto *call = dyn_cast<CallBase>(&i);
    const Function *f = call && !call->isInlineAsm() ? ir::calledFunction(*call) : nullptr;
    return f &&
           is_contained<StringRef>({"reach_error", "__vereda_error_label"}, ir::libraryName(*f));
  }

  // Joins the state into the one kept for its part; whether that changed it.
  std::pair<Point *, bool> merge(Points &points, Context &context, Instruction *next,
                                 const State &state) {
    auto [it, changed] = points.index.try_emplace({&context, next, part(state.scalars)});
    if (changed) {
      points.list.push_back({&context, next, state, unsigned(points.list.size())});
      it->second = &points.list.back();
    } else {
      Point &point = *it->second;
      changed |= merge<GlobalVariable>(point.state.scalars, state.scalars, scalars);
      changed |= merge<Value>(point.state.registers, state.registers, held[context.function]);
    }
    grew |= changed;
    return {it->second, changed};
  }

  // Shared subtrees cannot grow.
  template <class T> bool merge(Ranges &old, const Ranges &now, ArrayRef<T *> of) {
    bool changed = false;
    old = Ranges::combine(old, now, [&](unsigned i, ConstantRange a, const ConstantRange &b) {
      changed |= join(a, b, *of[i]);
      return a;
    });
    return changed;
  }

  void enter(Context &context, Instruction *next, const State &state) {
    unsigned known = inputs.list.size();
    auto [point, changed] = merge(inputs, context, next, state);
    if (changed)
      enqueue(*point);
    if (!key && inputs.list.size() > known)
      points[next->getParent()].push_back(point);
  }

  void enqueue(Point &point) {
    pending.insert({order.lookup(point.next->getParent()), point.sequence, &point});
  }

  ConstantRange get(Value *v, const State &state) {
    if (auto it = local.find(v); it != local.end())
      return it->second;
    if (!key) {
      auto it = everywhere.find(v);
      return it == everywhere.end() ? valueOf(v) : it->second;
    }
    if (auto it = slots.find(v); it != slots.end())
      return state.registers.get(it->second);
    return valueOf(v);
  }

  // The first walk joins a register over all its visits: cheap, and enough for
  // most programs. Its users then need another look. A later walk keeps it in
  // the state.
  void put(Value &v, const ConstantRange &value, State &state) {
    if (!key) {
      auto [it, fresh] = everywhere.try_emplace(&v, value);
      if (!fresh && !join(it->second, value, v))
        return;
      grew = true;
      for (Use &use : v.uses())
        if (auto *user = dyn_cast<Instruction>(use.getUser())) {
          auto *phi = dyn_cast<PHINode>(user);
          for (Point *point : points.lookup(phi ? phi->getIncomingBlock(use) : user->getParent()))
            enqueue(*point);
        }
    } else if (auto it = slots.find(&v); it != slots.end())
      state.registers.set(it->second, value);
  }

  void set(Value &v, const ConstantRange &value, State &state) {
    local.insert_or_assign(&v, value);
    put(v, value, state);
  }

  // The operand is in this range: so are its register and the scalars that
  // hold its value.
  void narrow(Value *operand, const ConstantRange &now, State &state) {
    if (auto it = current.find(operand); it != current.end())
      for (unsigned n : it->second)
        state.scalars.set(n, state.scalars.get(n).intersectWith(now));
    if (auto it = slots.find(operand); key && it != slots.end())
      state.registers.set(it->second, state.registers.get(it->second).intersectWith(now));
  }

  // Narrows the state by v being nonzero, or zero; false: it cannot be. A
  // definition dominates its uses, so the operands of a comparison made in an
  // earlier block still have the values it compared.
  bool assume(Value *v, bool nonzero, State &state) {
    if (isa<ZExtInst, SExtInst>(v))
      return assume(cast<CastInst>(v)->getOperand(0), nonzero, state);
    auto self = numerical::refineICmp(nonzero ? ICmpInst::ICMP_NE : ICmpInst::ICMP_EQ,
                                      get(v, state), numerical::zeroRange(width(v->getType())));
    if (!self.feasible)
      return false;
    narrow(v, self.lhs, state);
    auto *cmp = dyn_cast<ICmpInst>(v);
    if (!cmp || !comparable(*cmp))
      return true;
    auto refined =
        numerical::refineICmp(nonzero ? cmp->getPredicate() : cmp->getInversePredicate(),
                              get(cmp->getOperand(0), state), get(cmp->getOperand(1), state));
    narrow(cmp->getOperand(0), refined.lhs, state);
    narrow(cmp->getOperand(1), refined.rhs, state);
    return refined.feasible;
  }

  // Of a pointer only a test against null says something.
  static bool comparable(const ICmpInst &cmp) {
    return cmp.getOperand(0)->getType()->isIntegerTy() ||
           (cmp.isEquality() && tracked(cmp.getOperand(0)->getType()) &&
            isa<ConstantPointerNull>(cmp.getOperand(1)));
  }

  void leave(Context &context, BasicBlock *from, BasicBlock *to, State state) {
    // Read every incoming value before writing any phi of the block.
    SmallVector<std::pair<PHINode *, ConstantRange>, 4> phis;
    for (PHINode &phi : to->phis())
      if (tracked(phi.getType()))
        phis.push_back({&phi, get(phi.getIncomingValueForBlock(from), state)});
    if (key) {
      auto [first, last] = stale.lookup(to);
      state.registers =
          Ranges::splice(state.registers, frames.find(to->getParent())->second, first, last);
    }
    for (auto &[phi, value] : phis)
      put(*phi, value, state);
    if (key && to->getSinglePredecessor()) // nothing to join: go on in this visit
      ahead.push_back({&to->front(), std::move(state)});
    else
      enter(context, &to->front(), state);
  }

  // Take the selected scalars from source and keep the rest from base.
  // Share the larger side, including the entire state for empty/full masks.
  static Ranges overlay(const Ranges &base, const Ranges &source, const BitVector &mask) {
    if (base.same(source))
      return base;
    if (mask.count() <= mask.size() / 2) {
      Ranges out = base;
      for (unsigned n : mask.set_bits())
        out.set(n, source.get(n));
      return out;
    }
    Ranges out = source;
    for (int n = mask.find_first_unset(); n >= 0; n = mask.find_next_unset(n))
      out.set(n, base.get(n));
    return out;
  }

  void resume(const Context &callee, Point &point) {
    auto *call = cast<CallBase>(point.next->getPrevNode());
    for (auto &[part, end] : callee.returns) {
      State state = point.state;
      state.scalars = overlay(state.scalars, end.scalars, writes[callee.function]);
      if (tracked(call->getType()))
        put(*call,
            callee.function->getReturnType() == call->getType() ? end.value : full(call->getType()),
            state);
      enter(*point.context, point.next, state);
    }
  }

  void leave(Context &context, ReturnInst &inst, const State &state) {
    Value *v = inst.getReturnValue();
    ConstantRange value = v && tracked(v->getType()) ? get(v, state) : ConstantRange::getFull(1);
    auto [it, changed] =
        context.returns.try_emplace(part(state.scalars), Return{state.scalars, value});
    if (!changed) {
      Return &end = it->second;
      changed |= merge<GlobalVariable>(end.scalars, state.scalars, scalars);
      changed |= join(end.value, value, *context.function);
    }
    grew |= changed;
    if (changed)
      for (unsigned n = 0; n < context.continuations.size(); ++n)
        resume(context, *context.continuations[n]);
  }

  // Whether a call to a body the program lacks leaves every private scalar
  // alone and only returns. As the walker has it, such a call may write what
  // its arguments reach and the globals the program only declares. No private
  // scalar is either. An unmodelled conversion writes its buffer and the
  // objects its arguments name. Refuse what may run code of the program.
  static bool opaque(const CallBase &call, const Function &f, StringRef name) {
    if (writesNothing(name, call.arg_size()) || name == "__vereda_format_unsupported" ||
        isa<MemIntrinsic, LifetimeIntrinsic>(call))
      return true;
    if (f.isIntrinsic()) // a trap ends the path; following it adds targets
      return f.getIntrinsicID() == Intrinsic::trap || call.onlyReadsMemory() ||
             is_contained(
                 {Intrinsic::vastart, Intrinsic::vacopy, Intrinsic::vaend, Intrinsic::prefetch},
                 f.getIntrinsicID());
    return !name.starts_with("__vereda_") && !name.starts_with("pthread_") &&
           !name.starts_with("register_printf_") && !name.contains("setjmp") &&
           !name.contains("longjmp") &&
           !is_contained<StringRef>({"signal", "thrd_create", "sigaction", "sigset", "bsd_signal",
                                     "fork", "vfork", "clone", "makecontext", "swapcontext",
                                     "setcontext"},
                                    name) &&
           none_of(call.args(), [](const Use &arg) {
             return arg->getType()->isPointerTy() && isa<Function>(getUnderlyingObject(arg));
           });
  }

  // Follows every path from point up to a block where paths meet, a goal or a
  // call with a body. False: an effect the analysis does not know, or the walk
  // can no longer succeed.
  bool visit(Point &point) {
    ahead.clear();
    ahead.push_back({point.next, point.state});
    while (!ahead.empty()) {
      auto [next, state] = ahead.pop_back_val();
      if (!follow(*point.context, next, state))
        return false;
    }
    return true;
  }

  // The same, to the end of the block.
  bool follow(Context &context, Instruction *start, State &state) {
    BasicBlock *block = start->getParent();
    local.clear();
    current.clear();
    if (pragmaBounds)
      if (auto *id = block->getTerminator()->getMetadata(LLVMContext::MD_loop))
        if (findOptionMDForLoopID(id, "llvm.loop.unroll.count"))
          return false;
    for (Instruction &i : make_range(start->getIterator(), block->end())) {
      if (auto *store = dyn_cast<StoreInst>(&i)) {
        if (auto it = index.find(dyn_cast<GlobalVariable>(store->getPointerOperand()));
            it != index.end()) {
          for (auto &held : current)
            erase(held.second, it->second);
          state.scalars.set(it->second, get(store->getValueOperand(), state));
          current[store->getValueOperand()].push_back(it->second);
        }
        continue;
      }
      if (auto *call = dyn_cast<CallBase>(&i)) {
        auto unknown = [&] {
          if (tracked(call->getType()))
            set(*call, full(call->getType()), state);
        };
        if (!isa<CallInst>(call) || call->hasOperandBundles())
          return false;
        if (call->isInlineAsm()) {
          if (!ir::asmMemory(*call) || call->getMetadata("vereda.asm.undeclared.write"))
            return false;
          unknown();
          continue;
        }
        Function *f = ir::calledFunction(*call);
        if (!f)
          return false;
        StringRef name = ir::libraryName(*f);
        if (name == "pthread_create")
          return false;
        if (errorCall(i) || goals.contains(call))
          return !reach(call);
        if (f->isDeclaration()) {
          if (name.starts_with("__vereda_unknown_target")) {
            if (warned.insert(call).second)
              unknownTargets.push_back(call);
          } else if (!opaque(*call, *f, name))
            return false;
          if (ir::endsProcess(name))
            return true;
          if (name == "__VERIFIER_assume" && call->arg_size() == 1 &&
              call->getArgOperand(0)->getType()->isIntegerTy() &&
              !assume(call->getArgOperand(0), true, state))
            return true;
          unknown();
          continue;
        }
        if (f->getMetadata("vereda.closed.formatter") && simpleFormat(*call, *f)) {
          unknown();
          continue;
        }
        State inside{overlay(top, state.scalars, uses[f]), registers(*f)};
        for (Argument &formal : f->args())
          if (tracked(formal.getType())) {
            Value *actual = ir::calledArgument(*call, formal);
            put(formal,
                actual && actual->getType() == formal.getType() ? get(actual, state)
                                                                : full(formal.getType()),
                inside);
          }
        Context &callee = contexts[{f, part(inside.scalars)}];
        callee.function = f;
        Instruction *next = call->getNextNode();
        Point *after = merge(before, context, next, state).first;
        callee.continuations.insert(after);
        // A scalar the callee never touches bypasses it, and need not make
        // it run again.
        enter(callee, &f->getEntryBlock().front(), inside);
        resume(callee, *after);
        // The walker can bypass a linked library body, whose effects on the
        // scalars are none.
        if (f->getMetadata("vereda.linked.model") || name.starts_with("__vereda_")) {
          unknown();
          enter(context, next, state);
        }
        return true;
      }
      if (auto *branch = dyn_cast<CondBrInst>(&i)) {
        for (unsigned n : {0u, 1u}) {
          State arm = state;
          if (assume(branch->getCondition(), !n, arm))
            leave(context, block, branch->getSuccessor(n), arm);
          else
            decided(*branch->getCondition());
        }
        return true;
      }
      if (auto *sw = dyn_cast<SwitchInst>(&i)) {
        ConstantRange value = get(sw->getCondition(), state);
        bool rest = true;
        for (auto &arm : sw->cases()) {
          if (!value.contains(arm.getCaseValue()->getValue())) {
            decided(*sw->getCondition());
            continue;
          }
          rest &= !value.isSingleElement();
          State taken = state;
          narrow(sw->getCondition(), ConstantRange(arm.getCaseValue()->getValue()), taken);
          leave(context, block, arm.getCaseSuccessor(), taken);
        }
        if (rest)
          leave(context, block, sw->getDefaultDest(), state);
        return true;
      }
      if (auto *end = dyn_cast<ReturnInst>(&i)) {
        leave(context, *end, state);
        return true;
      }
      if (i.isTerminator()) {
        for (BasicBlock *to : successors(block))
          leave(context, block, to, state);
        return true;
      }
      if (tracked(i.getType()) && !isa<PHINode>(i))
        set(i, evaluate(i, state), state);
    }
    return true;
  }

  // The scalars whose comparison decided a branch, for the witness.
  void decided(Value &condition) {
    cut = true;
    SmallVector<Value *, 4> work{&condition};
    while (!work.empty()) {
      Value *v = work.pop_back_val();
      if (auto *load = dyn_cast<LoadInst>(v)) {
        auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
        if (fixed.contains(g) || index.contains(g))
          deciding.insert(g);
      } else if (isa<CmpInst, CastInst>(v))
        work.append(cast<User>(v)->op_begin(), cast<User>(v)->op_end());
    }
  }

  ConstantRange evaluate(Instruction &i, const State &state) {
    auto operand = [&](unsigned n) { return get(i.getOperand(n), state); };
    if (auto *select = dyn_cast<SelectInst>(&i))
      return numerical::evalSelect(operand(0), operand(1), operand(2));
    if (isa<AllocaInst>(i) && tracked(i.getType()))
      return ConstantRange(APInt(1, 1));
    if (!i.getType()->isIntegerTy())
      return full(i.getType());
    if (auto *load = dyn_cast<LoadInst>(&i)) {
      auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
      if (fixed.contains(g))
        return valueOf(g->getInitializer());
      auto it = index.find(g);
      if (it == index.end())
        return full(i.getType());
      current[&i].push_back(it->second);
      return state.scalars.get(it->second);
    }
    if (auto *op = dyn_cast<BinaryOperator>(&i))
      return numerical::evalBinary(op->getOpcode(), operand(0), operand(1));
    if (auto *cast = dyn_cast<CastInst>(&i); cast && cast->getSrcTy()->isIntegerTy())
      return numerical::evalCast(cast->getOpcode(), operand(0), i.getType()->getIntegerBitWidth());
    if (auto *cmp = dyn_cast<ICmpInst>(&i); cmp && comparable(*cmp))
      return numerical::evalICmp(cmp->getPredicate(), operand(0), operand(1));
    return full(i.getType());
  }

  Function &entry;
  bool pragmaBounds;
  std::vector<const Instruction *> &unknownTargets;
  std::vector<GlobalVariable *> scalars;
  DenseMap<const GlobalVariable *, unsigned> index;
  SmallPtrSet<const GlobalVariable *, 16> fixed; // never written
  Ranges top; // all scalars unknown, shared by projected callee inputs
  DenseMap<const Function *, BitVector> writes, uses;
  DenseMap<const Value *, unsigned> slots; // of the registers a state holds
  DenseMap<Value *, ConstantRange> everywhere;
  DenseMap<const Value *, SmallVector<APInt, 0>> thresholdsOf;
  DenseMap<const Function *, SmallVector<Value *>> held; // by slot
  DenseMap<const Function *, Ranges> frames;
  const Ranges none;
  DenseMap<const BasicBlock *, std::pair<unsigned, unsigned>> stale; // slots to forget on entry
  DenseMap<const BasicBlock *, SmallVector<BasicBlock *, 2>> decidersOf;
  // Callers first, and in each function predecessors first, so that most
  // joins are complete before the point is visited.
  DenseMap<const BasicBlock *, unsigned> order;
  SmallPtrSet<const Instruction *, 4> warned;
  // The calls where a walk stops: every error call, and calls that lead to one.
  // Open: no walk has excluded it yet. Wanted: this walk may, by its guard.
  SmallSetVector<CallBase *, 4> goals, open, wanted, reached;
  DenseMap<CallBase *, SmallSetVector<unsigned, 4>> guards;
  BitVector tried;
  bool cut = false;                             // some branch lost a successor
  SmallSetVector<GlobalVariable *, 4> deciding; // the scalars compared there

  // Of the walk in hand.
  std::optional<unsigned> key; // the scalar that keeps states apart
  SmallVector<APInt, 4> constants;
  std::map<std::pair<Function *, unsigned>, Context> contexts;
  // Before: at the continuation of a call, without its effect.
  Points inputs, before;
  DenseMap<const BasicBlock *, SmallVector<Point *, 1>> points; // the first walk's
  std::set<std::tuple<unsigned, unsigned, Point *>> pending;
  bool grew = false; // some value did since the last visit of all points

  // Of the visit in hand: the blocks still to follow; and of the block in hand
  // the registers it computed, and which of them hold the present value of a
  // scalar.
  SmallVector<std::pair<Instruction *, State>> ahead;
  DenseMap<Value *, ConstantRange> local;
  DenseMap<Value *, SmallVector<unsigned, 1>> current;
};

} // namespace

Exclusion excludesErrorCalls(Function &entry, bool pragmaBounds,
                             std::vector<const Instruction *> &unknownTargets,
                             std::vector<ScalarFact> *facts) {
  unknownTargets.clear();
  Scan scan(entry, pragmaBounds, unknownTargets);
  auto result = scan.run();
  if (facts && result == Exclusion::Invariant)
    scan.exportFacts(*facts);
  return result;
}

// Whether f returns after a single path; adds the blocks met until then.
static bool onlyPath(const Function &f, DenseSet<const BasicBlock *> &blocks,
                     DenseMap<const Function *, bool> &done) {
  auto [it, fresh] = done.try_emplace(&f, false); // recursion need not return
  if (!fresh)
    return it->second;
  SmallPtrSet<const BasicBlock *, 8> seen;
  bool returns = false;
  for (const BasicBlock *block = &f.getEntryBlock(); block && seen.insert(block).second;
       block = block->getUniqueSuccessor()) {
    blocks.insert(block);
    for (const Instruction &i : *block) {
      auto *call = dyn_cast<CallBase>(&i);
      if (!call || ir::registerOnlyAsm(*call))
        continue;
      const Function *callee = ir::calledFunction(*call);
      if (!callee)
        return false;
      if (callee->isDeclaration() ? !callee->getName().starts_with("__VERIFIER_nondet_") &&
                                        !callee->hasFnAttribute(Attribute::WillReturn)
                                  : !onlyPath(*callee, blocks, done))
        return false;
    }
    returns = isa<ReturnInst>(block->getTerminator());
  }
  return done[&f] = returns;
}

DenseSet<const BasicBlock *> certainBlocks(const Function &entry) {
  DenseSet<const BasicBlock *> blocks;
  DenseMap<const Function *, bool> done;
  onlyPath(entry, blocks, done);
  return blocks;
}

} // namespace vereda::analysis
