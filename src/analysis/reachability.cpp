#include "analysis/reachability.h"
#include "analysis/numerical.h"
#include "analysis/writes.h"
#include "ir/callee.h"
#include "util/persistent_array.h"
#include <functional>
#include <llvm/ADT/BitVector.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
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
  auto *ptr = dyn_cast<Operator>(add->getOperand(0));
  auto *delta = dyn_cast<ConstantInt>(add->getOperand(1));
  if (!ptr || ptr->getOpcode() != Instruction::PtrToInt || !delta)
    return base;
  offset = delta->getZExtValue();
  return ptr->getOperand(0);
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
          !(isa<GEPOperator>(op) || op->getOpcode() == Instruction::PtrToInt ||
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

// Forward ranges of every private scalar at each program point, and of each
// register over all its evaluations. Calls join their inputs at the callee's
// entry. After a call, a scalar the callee may write has its joined value at
// the callee's returns; any other keeps the value it had before the call.
class Scan {
public:
  Scan(Function &entry, bool pragmaBounds, std::vector<const Instruction *> &unknownTargets)
      : entry(entry), pragmaBounds(pragmaBounds), unknownTargets(unknownTargets) {}

  Exclusion run() {
    collect();
    for (Argument &arg : entry.args()) // the caller's, whatever main's own calls pass
      if (arg.getType()->isIntegerTy())
        record(&arg, full(arg.getType()));
    top = State::build(scalars.size(), [&](unsigned i) { return full(scalars[i]->getValueType()); });
    State first = State::build(scalars.size(), [&](unsigned i) {
      return valueOf(scalars[i]->getInitializer());
    });
    enter(&entry.getEntryBlock().front(), first);
    // The queue only follows the direct uses of a register. A visit can read
    // more, such as the operands of a comparison made in an earlier block, so
    // it does not decide when the proof is done. The values are final once a
    // visit of every reached point changes none of them.
    do {
      while (!pending.empty()) {
        Instruction *point = std::get<2>(*pending.begin());
        pending.erase(pending.begin());
        if (!visit(*point))
          return Exclusion::None;
      }
      grew = false;
      SmallVector<Instruction *> reached(make_first_range(inputs));
      for (Instruction *point : reached)
        if (!visit(*point))
          return Exclusion::None;
    } while (grew);
    return cut ? Exclusion::Invariant : Exclusion::NoTarget;
  }

  // A back edge or another caller can take a constant away. Export only the
  // final input at the header, of the scalars that decided a branch.
  void exportFacts(std::vector<ScalarFact> &facts) {
    for (Function &f : *entry.getParent()) {
      if (f.isDeclaration() || !inputs.contains(&f.getEntryBlock().front()))
        continue;
      DominatorTree dt(f);
      LoopInfo loops(dt);
      for (Loop *loop : loops.getLoopsInPreorder())
        if (auto input = inputs.find(&loop->getHeader()->front()); input != inputs.end())
          for (GlobalVariable *g : deciding) {
            auto it = index.find(g);
            ConstantRange value =
                it == index.end() ? valueOf(g->getInitializer()) : input->second.state.get(it->second);
            if (const APInt *known = value.getSingleElement())
              facts.push_back({loop->getHeader(), g, ConstantInt::get(entry.getContext(), *known)});
          }
    }
  }

private:
  using State = util::PersistentArray<ConstantRange>;
  State top; // All scalars unknown, shared by projected callee inputs.
  struct Input {
    State state;
    unsigned joins = 0, sequence = 0;
  };
  // Growing joins kept exact before a range goes to its extrema, and then to
  // every value. Either bound ends every chain of joins.
  static constexpr unsigned ExactJoins = 8, WideJoins = 16;

  static ConstantRange full(const Type *type) {
    return ConstantRange::getFull(type->getIntegerBitWidth());
  }
  static ConstantRange valueOf(const Value *v) {
    auto *c = dyn_cast<ConstantInt>(v);
    return c ? ConstantRange(c->getValue()) : full(v->getType());
  }

  static bool join(ConstantRange &old, const ConstantRange &now, unsigned joins) {
    if (old.contains(now))
      return false;
    old = joins < ExactJoins  ? numerical::joinRange(old, now)
          : joins < WideJoins ? numerical::widenUnsignedExtrema(old, now)
                              : ConstantRange::getFull(old.getBitWidth());
    return true;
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

  void enqueue(Instruction *point) {
    pending.insert({order.lookup(point->getParent()), inputs.find(point)->second.sequence, point});
  }

  void enter(Instruction *point, const State &state) {
    bool fresh = !inputs.contains(point), changed = merge(inputs, point, state);
    if (fresh) {
      inputs.find(point)->second.sequence = sequence++;
      points[point->getParent()].push_back(point);
    }
    if (changed)
      enqueue(point);
  }

  // Joins value into the register v; its users then need another look.
  void record(Value *v, const ConstantRange &value) {
    auto [it, fresh] = registers.try_emplace(v, std::pair(value, 0u));
    if (!fresh && !join(it->second.first, value, it->second.second++))
      return;
    grew = true;
    for (Use &use : v->uses()) {
      auto *user = dyn_cast<Instruction>(use.getUser());
      if (!user)
        continue;
      auto *phi = dyn_cast<PHINode>(user);
      for (Instruction *point : points.lookup(phi ? phi->getIncomingBlock(use) : user->getParent()))
        enqueue(point);
    }
  }

  // The value in this visit when it has been computed here, else over all. A
  // definition dominates its uses, so it has been visited before them.
  ConstantRange get(Value *v) {
    if (auto it = local.find(v); it != local.end())
      return it->second;
    if (!isa<Instruction, Argument>(v))
      return valueOf(v);
    if (auto it = registers.find(v); it != registers.end())
      return it->second.first;
    return full(v->getType());
  }

  void set(Instruction &i, const ConstantRange &value) {
    local.insert_or_assign(&i, value);
    record(&i, value);
  }

  // Narrows the state by v being nonzero, or zero; false: it cannot be.
  bool assume(Value *v, bool nonzero, State &state) {
    if (isa<ZExtInst, SExtInst>(v))
      return assume(cast<CastInst>(v)->getOperand(0), nonzero, state);
    auto narrow = [&](Value *operand, const ConstantRange &now) {
      if (auto it = current.find(operand); it != current.end())
        for (unsigned n : it->second)
          state.set(n, state.get(n).intersectWith(now));
    };
    ConstantRange zero = numerical::zeroRange(v->getType()->getIntegerBitWidth());
    auto self =
        numerical::refineICmp(nonzero ? ICmpInst::ICMP_NE : ICmpInst::ICMP_EQ, get(v), zero);
    if (!self.feasible)
      return false;
    narrow(v, self.lhs);
    auto *cmp = dyn_cast<ICmpInst>(v);
    if (!cmp || !cmp->getOperand(0)->getType()->isIntegerTy())
      return true;
    auto refined = numerical::refineICmp(nonzero ? cmp->getPredicate() : cmp->getInversePredicate(),
                                         get(cmp->getOperand(0)), get(cmp->getOperand(1)));
    narrow(cmp->getOperand(0), refined.lhs);
    narrow(cmp->getOperand(1), refined.rhs);
    return refined.feasible;
  }

  void leave(BasicBlock *from, BasicBlock *to, const State &state) {
    // Read every incoming value before writing any phi of the block.
    SmallVector<std::pair<PHINode *, ConstantRange>, 4> phis;
    for (PHINode &phi : to->phis())
      if (phi.getType()->isIntegerTy())
        phis.push_back({&phi, get(phi.getIncomingValueForBlock(from))});
    for (auto &[phi, value] : phis)
      record(phi, value);
    enter(&to->front(), state);
  }

  // Take the selected scalars from source and keep the rest from base.
  // Share the larger side, including the entire state for empty/full masks.
  static State overlay(const State &base, const State &source, const BitVector &mask) {
    if (base.same(source))
      return base;
    if (mask.count() <= mask.size() / 2) {
      State out = base;
      for (unsigned n : mask.set_bits())
        out.set(n, source.get(n));
      return out;
    }
    State out = source;
    for (int n = mask.find_first_unset(); n >= 0; n = mask.find_next_unset(n))
      out.set(n, base.get(n));
    return out;
  }

  void resume(Function &callee, Instruction *next) {
    auto it = returns.find(&callee);
    if (it == returns.end())
      return;
    auto *call = cast<CallBase>(next->getPrevNode());
    if (call->getType()->isIntegerTy()) {
      auto value = results.find(&callee);
      record(call, value != results.end() && callee.getReturnType() == call->getType()
                       ? value->second.first
                       : full(call->getType()));
    }
    enter(next, overlay(before.find(next)->second.state, it->second.state, writes[&callee]));
  }

  // Joins state into the facts kept for key; whether that changed them.
  template <typename Key>
  bool merge(DenseMap<Key *, Input> &facts, Key *key, const State &state) {
    auto [it, changed] = facts.try_emplace(key);
    Input &input = it->second;
    if (changed)
      input.state = state;
    else {
      // Shared subtrees cannot grow. Every changed leaf still sees the
      // same widening count, advanced once for the entire state.
      input.state = State::combine(input.state, state, [&](unsigned, ConstantRange old,
                                                           const ConstantRange &now) {
        changed |= join(old, now, input.joins);
        return old;
      });
      input.joins += changed;
    }
    grew |= changed;
    return changed;
  }

  void leave(ReturnInst &inst, const State &state) {
    Function &f = *inst.getFunction();
    bool changed = merge(returns, &f, state);
    if (Value *v = inst.getReturnValue(); v && v->getType()->isIntegerTy()) {
      auto [it, fresh] = results.try_emplace(&f, std::pair(get(v), 0u));
      changed |= fresh || join(it->second.first, get(v), it->second.second++);
    }
    grew |= changed;
    if (changed)
      for (Instruction *next : continuations[&f])
        resume(f, next);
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
           !name.starts_with("register_printf_") &&
           !name.contains("setjmp") && !name.contains("longjmp") &&
           !is_contained<StringRef>({"signal", "thrd_create", "sigaction", "sigset", "bsd_signal",
                                     "fork", "vfork", "clone", "makecontext", "swapcontext",
                                     "setcontext"},
                                    name) &&
           none_of(call.args(), [](const Use &arg) {
             return arg->getType()->isPointerTy() && isa<Function>(getUnderlyingObject(arg));
           });
  }

  // Follows the straight line from point to the end of its block, or to a
  // call with a body. False: an effect the analysis does not know, or an
  // error call.
  bool visit(Instruction &point) {
    BasicBlock *block = point.getParent();
    State state = inputs.find(&point)->second.state;
    local.clear();
    current.clear();
    if (pragmaBounds)
      if (auto *id = block->getTerminator()->getMetadata(LLVMContext::MD_loop))
        if (findOptionMDForLoopID(id, "llvm.loop.unroll.count"))
          return false;
    for (Instruction &i : make_range(point.getIterator(), block->end())) {
      if (auto *store = dyn_cast<StoreInst>(&i)) {
        if (auto it = index.find(dyn_cast<GlobalVariable>(store->getPointerOperand()));
            it != index.end()) {
          for (auto &held : current)
            erase(held.second, it->second);
          state.set(it->second, get(store->getValueOperand()));
          current[store->getValueOperand()].push_back(it->second);
        }
        continue;
      }
      if (auto *call = dyn_cast<CallBase>(&i)) {
        if (call->getType()->isIntegerTy())
          local.insert_or_assign(call, full(call->getType()));
        if (!isa<CallInst>(call) || call->hasOperandBundles())
          return false;
        if (call->isInlineAsm()) {
          if (!ir::asmMemory(*call) || call->getMetadata("vereda.asm.undeclared.write"))
            return false;
          set(*call);
          continue;
        }
        Function *f = ir::calledFunction(*call);
        if (!f)
          return false;
        StringRef name = ir::libraryName(*f);
        if (name == "reach_error" || name == "__vereda_error_label" || name == "pthread_create")
          return false;
        if (f->isDeclaration()) {
          if (name.starts_with("__vereda_unknown_target")) {
            if (warned.insert(call).second)
              unknownTargets.push_back(call);
          } else if (!opaque(*call, *f, name))
            return false;
          if (is_contained<StringRef>({"abort", "exit", "_Exit"}, name))
            return true;
          if (name == "__VERIFIER_assume" && call->arg_size() == 1 &&
              call->getArgOperand(0)->getType()->isIntegerTy() &&
              !assume(call->getArgOperand(0), true, state))
            return true;
          set(*call);
          continue;
        }
        if (f->getMetadata("vereda.closed.formatter") && simpleFormat(*call, *f)) {
          set(*call);
          continue;
        }
        for (Argument &formal : f->args())
          if (formal.getType()->isIntegerTy()) {
            Value *actual = ir::calledArgument(*call, formal);
            record(&formal, actual ? get(actual) : full(formal.getType()));
          }
        Instruction *next = call->getNextNode();
        continuations[f].insert(next);
        merge(before, next, state);
        // A scalar the callee never touches bypasses it, and need not make
        // it run again.
        enter(&f->getEntryBlock().front(), overlay(top, state, uses[f]));
        resume(*f, next);
        // The walker can bypass a linked library body, whose effects on the
        // scalars are none.
        if (f->getMetadata("vereda.linked.model") || name.starts_with("__vereda_")) {
          set(*call);
          enter(next, state);
        }
        return true;
      }
      if (auto *branch = dyn_cast<CondBrInst>(&i)) {
        for (unsigned n : {0u, 1u}) {
          State arm = state;
          if (assume(branch->getCondition(), !n, arm))
            leave(block, branch->getSuccessor(n), arm);
          else
            decided(*branch->getCondition());
        }
        return true;
      }
      if (auto *sw = dyn_cast<SwitchInst>(&i)) {
        ConstantRange value = get(sw->getCondition());
        bool rest = true;
        for (auto &arm : sw->cases()) {
          if (!value.contains(arm.getCaseValue()->getValue())) {
            decided(*sw->getCondition());
            continue;
          }
          rest &= !value.isSingleElement();
          leave(block, arm.getCaseSuccessor(), state);
        }
        if (rest)
          leave(block, sw->getDefaultDest(), state);
        return true;
      }
      if (auto *end = dyn_cast<ReturnInst>(&i)) {
        leave(*end, state);
        return true;
      }
      if (i.isTerminator()) {
        for (BasicBlock *to : successors(block))
          leave(block, to, state);
        return true;
      }
      if (i.getType()->isIntegerTy() && !isa<PHINode>(i))
        set(i, evaluate(i, state));
    }
    return true;
  }

  void set(CallBase &call) {
    if (call.getType()->isIntegerTy())
      set(call, full(call.getType()));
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
    if (auto *load = dyn_cast<LoadInst>(&i)) {
      auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
      if (fixed.contains(g))
        return valueOf(g->getInitializer());
      auto it = index.find(g);
      if (it == index.end())
        return full(i.getType());
      current[&i].push_back(it->second);
      return state.get(it->second);
    }
    if (auto *op = dyn_cast<BinaryOperator>(&i))
      return numerical::evalBinary(op->getOpcode(), get(op->getOperand(0)), get(op->getOperand(1)));
    if (auto *cast = dyn_cast<CastInst>(&i); cast && cast->getSrcTy()->isIntegerTy())
      return numerical::evalCast(cast->getOpcode(), get(cast->getOperand(0)),
                                 i.getType()->getIntegerBitWidth());
    if (auto *cmp = dyn_cast<ICmpInst>(&i); cmp && cmp->getOperand(0)->getType()->isIntegerTy())
      return numerical::evalICmp(cmp->getPredicate(), get(cmp->getOperand(0)),
                                 get(cmp->getOperand(1)));
    if (auto *select = dyn_cast<SelectInst>(&i))
      return numerical::evalSelect(get(select->getCondition()), get(select->getTrueValue()),
                                   get(select->getFalseValue()));
    return full(i.getType());
  }

  Function &entry;
  bool pragmaBounds;
  std::vector<const Instruction *> &unknownTargets;
  std::vector<GlobalVariable *> scalars;
  DenseMap<const GlobalVariable *, unsigned> index;
  SmallPtrSet<const GlobalVariable *, 16> fixed; // never written
  DenseMap<const Function *, BitVector> writes, uses;
  DenseMap<Instruction *, Input> inputs, before;
  DenseMap<BasicBlock *, SmallVector<Instruction *, 2>> points;
  DenseMap<Function *, Input> returns;
  DenseMap<Function *, SmallSetVector<Instruction *, 4>> continuations;
  unsigned sequence = 0;
  DenseMap<Value *, std::pair<ConstantRange, unsigned>> registers;
  DenseMap<Function *, std::pair<ConstantRange, unsigned>> results;
  // Callers first, and in each function predecessors first, so that most
  // joins are complete before the point is visited.
  DenseMap<const BasicBlock *, unsigned> order;
  std::set<std::tuple<unsigned, unsigned, Instruction *>> pending;
  SmallPtrSet<const Instruction *, 4> warned;
  bool grew = false; // some value did since the last visit of all points
  bool cut = false;                             // some branch lost a successor
  SmallSetVector<GlobalVariable *, 4> deciding; // the scalars compared there
  // Of the visit in hand: the registers it computed, and which of them hold
  // the present value of a scalar.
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
