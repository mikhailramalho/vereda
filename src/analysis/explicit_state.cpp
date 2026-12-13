// Stage analysis: exhaustive concrete reachability for finite-input reactive
// loops.
#include "analysis/explicit_state.h"
#include "ir/callee.h"
#include "ir/load.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <algorithm>
#include <compare>
#include <tuple>
#include <limits>
#include <map>
#include <set>
#include <vector>

using namespace llvm;
namespace vereda::analysis {
namespace {
struct NotConcrete {};
struct FailureBound { unsigned bound; };
// Class representatives travel with their SSA values, including through
// simultaneous phis and across later reads. A null value denotes an input class.
struct Letter {
  ConstantInt *value, *representative;
  Letter(ConstantInt *v = nullptr, ConstantInt *rep = nullptr)
      : value(v), representative(rep) {}
  auto operator<=>(const Letter &) const = default;
};
using Values = std::map<const Value *, Letter>;
struct Frame {
  Instruction *pc;
  Values registers;
  Values initialArgs, initialGlobals;
  const Frame *caller = nullptr;
  auto operator<=>(const Frame &) const = default;
};
using Configuration = std::pair<Frame, Values>;
struct Cycle {};
using State = std::vector<ConstantInt *>;
enum class End { Returned, Stopped, Header };
struct Result {
  End end;
  ConstantInt *value = nullptr;
};

// Members of an abstract class agree on every admitted comparison with a
// literal. They may flow through registers but cannot be stored to memory,
// used in arithmetic or included in a compact header snapshot.
class Search {
  Function &entry;
  BasicBlock *header;
  CallInst *input = nullptr;
  Values globals, prefix;
  std::vector<GlobalVariable *> objects;
  std::vector<PHINode *> phis;
  // With no distinguished header, explore continuations at block boundaries,
  // calls and reads. Keep all registers (a superset of the live ones).
  // Intern immutable caller chains. Equal caller pointers imply equal
  // return positions, registers and ancestry, even across separate visits.
  std::set<Frame> callers;
  Frame frame{};
  enum class Color { Pending, Active, Done };
  std::map<Configuration, Color> discovered;
  using Node = decltype(discovered)::iterator;
  std::vector<std::pair<Node, bool>> pending;
  bool termination = false;
  std::map<Type *, std::vector<Letter>> classes;

  // Completed successors are joins, not evidence of nontermination. A pending
  // sibling still needs visiting here before its new parent finishes.
  void schedule(Instruction *pc) {
    frame.pc = pc;
    auto node = discovered.try_emplace(Configuration{frame, globals},
                                       Color::Pending).first;
    if (termination && node->second == Color::Active)
      throw Cycle{};
    if (node->second == Color::Pending)
      pending.emplace_back(node, false);
  }

  std::vector<Letter> alphabet;
  Letter choice;
  std::optional<bool> signedOrder;
  bool relational;
  std::set<Function *> active;
  unsigned reads = 0;
  bool started = false;
  bool failureSearch;
  bool otherNonempty = false;
  unsigned depth = 0;
  State next;
  std::set<ConstantInt *> arithmeticDomain;
  bool scalarArithmetic = false;

  // Do not let a deterministic helper accumulate a global counter across
  // inputs. Admit local counters reset to literals on each entry, with a
  // constant step, and argument calculations for direct recursive calls.
  std::map<BinaryOperator *, bool> counters;
  bool counterStep(BinaryOperator &op) {
    auto [it, fresh] = counters.try_emplace(&op, false);
    if (!fresh)
      return it->second;
    auto *fn = op.getFunction();
    DominatorTree dt(*fn);
    LoopInfo info(dt);
    auto *loop = info.getLoopFor(op.getParent());
    if (!loop)
      return it->second = any_of(op.users(), [fn](User *user) {
        auto *call = dyn_cast<CallInst>(user);
        return call && ir::calledFunction(*call) == fn;
      });
    auto *phi = dyn_cast<PHINode>(op.getOperand(0));
    if (!phi || phi->getParent() != loop->getHeader() ||
        !isa<ConstantInt>(op.getOperand(1)))
      return false;
    for (unsigned n = 0; n < phi->getNumIncomingValues(); ++n)
      if (loop->contains(phi->getIncomingBlock(n)) ? phi->getIncomingValue(n) != &op
                                                  : !isa<ConstantInt>(phi->getIncomingValue(n)))
        return false;
    return it->second = none_of(loop->blocks(), [](BasicBlock *block) {
      return any_of(*block, [](Instruction &i) { return isa<CallBase>(i); });
    });
  }

  // Only a single literal-valued header phi may persist in this additional
  // arithmetic mode. Union every initial and next value, ignoring conditions:
  // phi/select nodes choose existing values rather than creating new ones.
  bool finiteArithmetic() {
    if (!objects.empty() || phis.size() != 1 ||
        !phis.front()->getType()->isIntegerTy())
      return false;
    Module &m = *entry.getParent();
    if (!m.getModuleInlineAsm().empty() || entry.hasPersonalityFn() ||
        any_of(m.global_values(), [](GlobalValue &g) { return ir::runsAtLoad(g); }))
      return false;
    // Do not extend arithmetic through helpers, callbacks or caller-defined
    // builtin bodies. Retain the old interpreter for all other programs.
    for (BasicBlock &block : entry)
      for (Instruction &inst : block)
        if (auto *call = dyn_cast<CallBase>(&inst)) {
          Function *f = ir::calledFunction(*call);
          if (!f || !f->isDeclaration() || !isa<CallInst>(call) || f->isVarArg() ||
              call->hasOperandBundles() || call->getFunctionType() != f->getFunctionType() ||
              call->getCallingConv() != CallingConv::C || f->getCallingConv() != CallingConv::C)
            return false;
          StringRef name = f->getName();
          bool nondet = name.starts_with("__VERIFIER_nondet_") && call->arg_empty() &&
                        call->getType()->isIntegerTy();
          bool condition = (name == "__VERIFIER_assert" || name == "__VERIFIER_assume") &&
                           call->getType()->isVoidTy() && call->arg_size() == 1 &&
                           call->getArgOperand(0)->getType()->isIntegerTy(32);
          if ((nondet || condition) && (call->doesNotReturn() || f->doesNotReturn()))
            return false;
          bool stop = call->getType()->isVoidTy() &&
              ((call->arg_empty() && (name == "abort" || name == "reach_error" ||
                                      name == "__VERIFIER_error")) ||
               (call->arg_size() == 1 && (name == "exit" || name == "_Exit") &&
                call->getArgOperand(0)->getType()->isIntegerTy(32)));
          if (!nondet && !condition && !stop)
            return false;
        }
    PHINode *state = phis.front();
    SmallVector<Value *, 16> work;
    for (Value *incoming : state->incoming_values())
      work.push_back(incoming);
    SmallPtrSet<Value *, 32> seen;
    while (!work.empty()) {
      Value *v = work.pop_back_val();
      if (v == state || !seen.insert(v).second)
        continue;
      if (v->getType() != state->getType())
        return false;
      if (auto *literal = dyn_cast<ConstantInt>(v)) {
        arithmeticDomain.insert(literal);
      } else if (auto *phi = dyn_cast<PHINode>(v)) {
        for (Value *incoming : phi->incoming_values())
          work.push_back(incoming);
      } else if (auto *select = dyn_cast<SelectInst>(v)) {
        work.push_back(select->getTrueValue());
        work.push_back(select->getFalseValue());
      } else {
        // Includes arithmetic state updates, inputs, undef and poison.
        return false;
      }
    }
    return !arithmeticDomain.empty();
  }

  Letter get(Value *v, const Values &values) {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return c;
    // A value computed before the loop is read from the stem's frame, which
    // no iteration copies; the loop cannot define it again.
    auto it = values.find(v);
    if (it == values.end() && (it = prefix.find(v)) == prefix.end())
      throw NotConcrete{};
    return it->second;
  }
  ConstantInt *concrete(Value *v, const Values &values) {
    auto *c = get(v, values).value;
    if (!c)
      throw NotConcrete{};
    return c;
  }
  bool truth(Value *v, const Values &values) {
    return !concrete(v, values)->isZero();
  }
  State snapshot(const Values &values) {
    State s;
    for (auto *g : objects)
      s.push_back(globals.at(g).value);
    for (auto *p : phis)
      s.push_back(concrete(p, values));
    if (scalarArithmetic && (s.size() != 1 || !arithmeticDomain.contains(s.front())))
      throw NotConcrete{};
    return s;
  }
  // Phi assignments are simultaneous, including mutually dependent phis.
  void enter(BasicBlock *bb, BasicBlock *from, Values &values) {
    Values incoming;
    for (auto &p : bb->phis())
      incoming[&p] = get(p.getIncomingValueForBlock(from), values);
    for (auto [p, v] : incoming)
      values[p] = v;
  }
  Result run(Function &fn, Values &values, BasicBlock *bb, BasicBlock *from,
             bool atHeader = false, Instruction *resume = nullptr) {
    if (!active.insert(&fn).second)
      throw NotConcrete{};
    struct Guard {
      std::set<Function *> &active;
      Function *fn;
      ~Guard() { active.erase(fn); }
    } guard{active, &fn};
    std::set<BasicBlock *> visited;
    while (true) {
      if (&fn == &entry && bb == header && !atHeader) {
        enter(bb, from, values);
        if (!started) {
          prefix = values;
          next = snapshot(values);
          return {End::Header};
        }
        if (reads != 1 || !choice.value)
          throw NotConcrete{};
        next = snapshot(values);
        return {End::Header};
      }
      if (!visited.insert(bb).second)
        throw NotConcrete{};
      if (!atHeader && from)
        enter(bb, from, values);
      atHeader = false;
      BasicBlock *dest = nullptr;
      for (auto &i : make_range(resume ? resume->getIterator() : bb->begin(), bb->end())) {
        if (isa<PHINode>(i))
          continue;
        if (auto *b = dyn_cast<UncondBrInst>(&i)) {
          dest = b->getSuccessor(0);
          break;
        }
        if (auto *b = dyn_cast<CondBrInst>(&i)) {
          dest = b->getSuccessor(truth(b->getCondition(), values) ? 0 : 1);
          break;
        }
        if (auto *s = dyn_cast<SwitchInst>(&i)) {
          auto *v = get(s->getCondition(), values).value;
          dest = s->getDefaultDest();
          for (auto c : s->cases())
            if (v && c.getCaseValue() == v)
              dest = c.getCaseSuccessor();
          break;
        }
        if (auto *r = dyn_cast<ReturnInst>(&i)) {
          auto *result = r->getReturnValue() ? concrete(r->getReturnValue(), values) : nullptr;
          if (!header && frame.caller) {
            frame = *frame.caller;
            auto *call = cast<CallInst>(frame.pc);
            if (result)
              frame.registers[call] = result;
            schedule(call->getNextNode());
          }
          return {End::Returned, result};
        }
        if (auto *l = dyn_cast<LoadInst>(&i)) {
          auto *g = dyn_cast<GlobalVariable>(l->getPointerOperand());
          if (!g || l->isVolatile() || l->isAtomic() ||
              l->getType() != g->getValueType() || !globals.count(g) ||
              l->getAlign() >
                  g->getAlign().value_or(
                      g->getParent()->getDataLayout().getABITypeAlign(
                          g->getValueType())))
            throw NotConcrete{};
          values[&i] = globals.at(g);
        } else if (auto *s = dyn_cast<StoreInst>(&i)) {
          auto *g = dyn_cast<GlobalVariable>(s->getPointerOperand());
          if (!g || g->isConstant() || s->isVolatile() || s->isAtomic() ||
              s->getValueOperand()->getType() != g->getValueType() ||
              !globals.count(g) ||
              s->getAlign() >
                  g->getAlign().value_or(
                      g->getParent()->getDataLayout().getABITypeAlign(
                          g->getValueType())))
            throw NotConcrete{};
          globals[g] = concrete(s->getValueOperand(), values);
        } else if (auto *cmp = dyn_cast<ICmpInst>(&i)) {
          if ((!header || signedOrder || failureSearch) && cmp->hasPoisonGeneratingFlags())
            throw NotConcrete{};
          auto [a, left] = get(cmp->getOperand(0), values);
          auto [b, right] = get(cmp->getOperand(1), values);
          bool answer;
          if (!a || !b) {
            // A computed concrete value need not be one of the literals
            // partitioning the input domain, so it cannot refine this class.
            Value *literal = cmp->getOperand(!a ? 1 : 0);
            auto *representative = a ? right : left;
            if ((!a && !b) || !isa<ConstantInt>(literal) ||
                (!representative && cmp->getPredicate() != ICmpInst::ICMP_EQ &&
                 cmp->getPredicate() != ICmpInst::ICMP_NE))
              throw NotConcrete{};
            if (representative) {
              if (literal->getType() != representative->getType())
                throw NotConcrete{};
              answer = ICmpInst::compare((a ? a : representative)->getValue(),
                                         (b ? b : representative)->getValue(),
                                         cmp->getPredicate());
            } else {
              answer = cmp->getPredicate() == ICmpInst::ICMP_NE;
            }
          } else {
            answer = ICmpInst::compare(a->getValue(), b->getValue(),
                                       cmp->getPredicate());
          }
          values[&i] =
              ConstantInt::get(Type::getInt1Ty(i.getContext()), answer);
        } else if (auto *b = dyn_cast<BinaryOperator>(&i)) {
          auto a = concrete(b->getOperand(0), values)->getValue();
          auto c = concrete(b->getOperand(1), values)->getValue();
          // The compact search needs its literal-state certificate. Full
          // configurations track even changing counters at their IR width.
          if (b->hasPoisonGeneratingFlags())
            throw NotConcrete{};
          switch (b->getOpcode()) {
          case Instruction::Add:
          case Instruction::Sub:
            if (!scalarArithmetic && (header || !counterStep(*b)))
              throw NotConcrete{};
            a = b->getOpcode() == Instruction::Add ? a + c : a - c;
            break;
          case Instruction::And:
            a &= c;
            break;
          case Instruction::Or:
            a |= c;
            break;
          case Instruction::Xor:
            a ^= c;
            break;
          default:
            throw NotConcrete{};
          }
          values[&i] = ConstantInt::get(i.getContext(), a);
        } else if (auto *s = dyn_cast<SelectInst>(&i)) {
          values[&i] =
              get(truth(s->getCondition(), values) ? s->getTrueValue()
                                                   : s->getFalseValue(),
                  values);
        } else if (auto *c = dyn_cast<CastInst>(&i)) {
          auto a = concrete(c->getOperand(0), values)->getValue();
          if (!c->getType()->isIntegerTy() || c->hasPoisonGeneratingFlags())
            throw NotConcrete{};
          unsigned w = c->getType()->getIntegerBitWidth();
          switch (c->getOpcode()) {
          case Instruction::ZExt:
            a = a.zext(w);
            break;
          case Instruction::SExt:
            a = a.sext(w);
            break;
          case Instruction::Trunc:
            a = a.trunc(w);
            break;
          default:
            throw NotConcrete{};
          }
          values[&i] = ConstantInt::get(i.getContext(), a);
        } else if (auto *call = dyn_cast<CallInst>(&i)) {
          Function *callee = ir::calledFunction(*call);
          if (!callee)
            throw NotConcrete{};
          auto name = callee->getName();
          if (!header && name.starts_with("__VERIFIER_nondet_")) {
            if (!provider(*call, *callee))
              throw NotConcrete{};
            for (auto letter : inputClasses(call->getType())) {
              values[call] = letter;
              schedule(call->getNextNode());
            }
            return {End::Stopped};
          }
          if ((!header && callee->isDeclaration()) || signedOrder || failureSearch) {
            bool nondet = call == input;
            bool unary = name == "__VERIFIER_assume" || name == "__VERIFIER_assert" ||
                         name == "exit" || name == "_Exit";
            bool zero = name == "reach_error" || name == "__VERIFIER_error" || name == "abort";
            if (call->hasOperandBundles() || (!nondet && !unary && !zero) ||
                !callee->isDeclaration() || call->getCalledFunction() != callee ||
                callee->isVarArg() || call->getCallingConv() != CallingConv::C ||
                callee->getCallingConv() != CallingConv::C ||
                call->getFunctionType() != callee->getFunctionType() ||
                call->arg_size() != (unary ? 1u : 0u) ||
                (!nondet && !call->getType()->isVoidTy()) ||
                (unary && !call->getArgOperand(0)->getType()->isIntegerTy(32)) ||
                ((nondet || name == "__VERIFIER_assume" || name == "__VERIFIER_assert") &&
                 call->doesNotReturn()))
              throw NotConcrete{};
            if (name == "exit" || name == "_Exit")
              concrete(call->getArgOperand(0), values);
          }
          if (call == input) {
            if (!started || ++reads != 1)
              throw NotConcrete{};
            values[&i] = choice;
          } else if (callee->isDeclaration() && name == "__VERIFIER_assume") {
            if (call->arg_size() != 1)
              throw NotConcrete{};
            if (!truth(call->getArgOperand(0), values))
              return {End::Stopped};
          } else if (callee->isDeclaration() && name == "__VERIFIER_assert") {
            if (call->arg_size() != 1 || !truth(call->getArgOperand(0), values))
              throw NotConcrete{};
          } else if (name == "reach_error" || name == "__VERIFIER_error" ||
                     name == "__assert_fail" || name.starts_with("__ubsan_")) {
            if (failureSearch && name == "reach_error" &&
                (!started || choice.value || otherNonempty) &&
                depth < std::numeric_limits<unsigned>::max())
              throw FailureBound{depth + 1};
            throw NotConcrete{};
          } else if (callee->isDeclaration() &&
                     (name == "exit" || name == "_Exit" || name == "abort")) {
            return {End::Stopped};
          } else {
            if (callee->isDeclaration() || callee->isVarArg() ||
                callee->arg_size() > call->arg_size() ||
                callee->getReturnType() != call->getType())
              throw NotConcrete{};
            Values args;
            for (auto &arg : callee->args()) {
              Value *actual = ir::calledArgument(*call, arg);
              if (!actual)
                throw NotConcrete{};
              args[&arg] = get(actual, values);
            }
            if (!header) {
              if (call->hasOperandBundles() || call->getCalledFunction() != callee ||
                  call->getFunctionType() != callee->getFunctionType() ||
                  call->getCallingConv() != callee->getCallingConv() || call->doesNotReturn())
                throw NotConcrete{};
              // The same invocation can repeat before returning. Its suffix
              // can grow the stack indefinitely. Never merge those stacks.
              for (const Frame *f = &frame; f; f = f->caller)
                if (f->pc->getFunction() == callee && f->initialArgs == args &&
                    f->initialGlobals == globals)
                  throw NotConcrete{};
              frame.pc = call;
              auto *start = &callee->getEntryBlock().front();
              frame = {start, args, args, globals, &*callers.insert(frame).first};
              schedule(start);
              return {End::Stopped};
            }
            auto r = run(*callee, args, &callee->getEntryBlock(), nullptr);
            if (r.end != End::Returned)
              return r;
            if (!call->getType()->isVoidTy()) {
              if (!r.value)
                throw NotConcrete{};
              values[&i] = r.value;
            }
          }
        } else {
          // Includes allocas, pointer arithmetic, undef/poison uses,
          // unhandled intrinsics and unreachable without a modeled stop.
          throw NotConcrete{};
        }
      }
      if (!dest)
        throw NotConcrete{};
      if (!header) {
        enter(dest, bb, values);
        schedule(&dest->front());
        return {End::Stopped};
      }
      from = bb;
      bb = dest;
    }
  }

  static bool provider(CallInst &c, Function &f) {
    return c.getType()->isIntegerTy() && c.arg_empty() && f.isDeclaration() &&
           c.getCalledFunction() == &f && f.arg_empty() &&
           c.getFunctionType() == f.getFunctionType() &&
           c.getCallingConv() == CallingConv::C && f.getCallingConv() == CallingConv::C &&
           !c.doesNotReturn() && !f.doesNotReturn() && !c.hasOperandBundles() &&
           f.getName() != "__VERIFIER_nondet_memory" &&
           !f.getName().starts_with("__VERIFIER_nondet_uninitialised");
  }

  bool partition(Type *type) {
    std::set<ConstantInt *> literals;
    for (auto &fn : *entry.getParent())
      for (auto &bb : fn)
        for (auto &i : bb) {
          if (auto *cmp = dyn_cast<ICmpInst>(&i))
            for (auto &op : cmp->operands())
              if (auto *c = dyn_cast<ConstantInt>(op);
                  c && c->getType() == type)
                literals.insert(c);
          if (auto *s = dyn_cast<SwitchInst>(&i))
            for (auto c : s->cases())
              if (c.getCaseValue()->getType() == type)
                literals.insert(c.getCaseValue());
        }
    if (relational)
      for (auto &fn : *entry.getParent())
        for (auto &bb : fn)
          for (auto &i : bb)
            if (auto *cmp = dyn_cast<ICmpInst>(&i);
                cmp && cmp->getOperand(0)->getType() == type &&
                !cmp->isEquality()) {
              bool sign = cmp->isSigned();
              if (signedOrder && *signedOrder != sign)
                return false;
              signedOrder = sign;
            }
    if (relational && !signedOrder)
      return false;
    if (!signedOrder) {
      unsigned width = type->getIntegerBitWidth();
      otherNonempty = width >= std::numeric_limits<size_t>::digits ||
                      literals.size() < (size_t(1) << width);
      for (auto *c : literals)
        alphabet.push_back({c, c});
      // The complement may be empty (e.g. a boolean input). Exploring it
      // anyway is conservative: inability to eliminate it only declines proof.
      if (header || otherNonempty)
        alphabet.push_back({nullptr, nullptr});
    } else {
      auto &m = *entry.getParent();
      if (!m.getModuleInlineAsm().empty() ||
          llvm::any_of(m.global_values(), ir::runsAtLoad))
        return false;
      std::vector<ConstantInt *> sorted(literals.begin(), literals.end());
      std::sort(sorted.begin(), sorted.end(), [&](ConstantInt *a, ConstantInt *b) {
        return *signedOrder ? a->getValue().slt(b->getValue())
                            : a->getValue().ult(b->getValue());
      });
      unsigned width = type->getIntegerBitWidth();
      APInt low = *signedOrder ? APInt::getSignedMinValue(width) : APInt::getMinValue(width);
      APInt high = *signedOrder ? APInt::getSignedMaxValue(width) : APInt::getMaxValue(width);
      auto less = [&](const APInt &a, const APInt &b) {
        return *signedOrder ? a.slt(b) : a.ult(b);
      };
      bool remaining = true;
      for (auto *c : sorted) {
        if (less(low, c->getValue()))
          alphabet.push_back({nullptr, ConstantInt::get(c->getContext(), low)});
        alphabet.push_back({c, c});
        if (c->getValue() == high) {
          remaining = false;
          break;
        }
        low = c->getValue() + 1;
      }
      if (remaining)
        alphabet.push_back({nullptr, ConstantInt::get(type->getContext(), low)});
    }
    return true;
  }

  const std::vector<Letter> &inputClasses(Type *type) {
    auto &letters = classes[type];
    if (!letters.empty())
      return letters;
    if (type->isIntegerTy(1)) {
      auto &ctx = type->getContext();
      letters = {ConstantInt::getFalse(ctx), ConstantInt::getTrue(ctx)};
      return letters;
    }
    // A mixed ordering still admits the equality partition. Any ordering
    // comparison on its complement will decline at the point of use.
    relational = true;
    if (!partition(type)) {
      signedOrder.reset();
      relational = false;
      if (!partition(type))
        throw NotConcrete{};
    }
    signedOrder.reset();
    letters.swap(alphabet);
    return letters;
  }

  bool initializeGlobals() {
    for (auto &g : entry.getParent()->globals()) {
      if (auto *c = dyn_cast_or_null<ConstantInt>(
              g.hasInitializer() ? g.getInitializer() : nullptr)) {
        if (g.isThreadLocal() || g.isExternallyInitialized())
          return false;
        globals[&g] = c;
        objects.push_back(&g);
      }
    }
    return true;
  }

public:
  Search(Function &fn, BasicBlock *h, bool relational, bool failureSearch = false)
      : entry(fn), header(h), relational(relational), failureSearch(failureSearch) {}
  std::optional<size_t> explore(bool findCycle) {
    termination = findCycle;
    if (!initializeGlobals())
      return std::nullopt;
    auto *start = &entry.getEntryBlock().front();
    frame = {start, {}, {}, globals};
    schedule(start);
    while (!pending.empty()) {
      auto [node, leaving] = pending.back();
      pending.pop_back();
      if (leaving) {
        node->second = Color::Done;
        continue;
      }
      if (node->second != Color::Pending)
        continue;
      node->second = Color::Active;
      pending.emplace_back(node, true);
      std::tie(frame, globals) = node->first;
      auto *pc = frame.pc;
      run(*pc->getFunction(), frame.registers, pc->getParent(), nullptr, false, pc);
    }
    return discovered.size();
  }

  std::optional<size_t> prove(Loop &loop) {
    if (failureSearch) {
      auto &m = *entry.getParent();
      if (!m.getModuleInlineAsm().empty() ||
          llvm::any_of(m.global_values(), ir::runsAtLoad))
        return std::nullopt;
    }
    for (auto &bb : entry)
      for (auto &i : bb)
        if (auto *c = dyn_cast<CallInst>(&i))
          if (auto *f = ir::calledFunction(*c);
              f && f->getName().starts_with("__VERIFIER_nondet_")) {
            // Replacing a call by an input choice must not skip program code.
            if (input || !loop.contains(&bb) || !provider(*c, *f))
              return std::nullopt;
            input = c;
          }
    if (!input)
      return std::nullopt;
    if (!partition(input->getType()) || !initializeGlobals())
      return std::nullopt;
    for (auto &p : header->phis())
      phis.push_back(&p);
    scalarArithmetic = finiteArithmetic();
    Values initial;
    auto stem = run(entry, initial, &entry.getEntryBlock(), nullptr);
    if (stem.end != End::Header)
      return std::nullopt;
    started = true;
    std::vector<State> pending{next};
    std::vector<unsigned> depths;
    if (failureSearch)
      depths.push_back(0);
    std::set<State> seen{next};
    for (size_t n = 0; n < pending.size(); ++n) {
      // Copy: discovering a successor may reallocate pending.
      State state = pending[n];
      if (failureSearch)
        depth = depths[n];
      for (auto letter : alphabet) {
        if (failureSearch && !letter.value && !otherNonempty)
          continue;
        choice = letter;
        reads = 0;
        Values values;
        size_t k = 0;
        for (auto *g : objects)
          globals[g] = state[k++];
        for (auto *p : phis)
          values[p] = state[k++];
        auto r = run(entry, values, header, nullptr, true);
        if (r.end == End::Header && seen.insert(next).second) {
          if (failureSearch) {
            if (depth == std::numeric_limits<unsigned>::max())
              throw NotConcrete{};
            depths.push_back(depth + 1);
          }
          pending.push_back(next);
        }
      }
    }
    return seen.size();
  }
};

// The header search retains its compact states and bound hints for one
// reactive loop. Use continuations for multiple reads, callee loops and
// recursion. Walk the direct call graph without host recursion.
bool needsStack(Function &entry) {
  unsigned reads = 0, loops = 0;
  std::set<Function *> visiting, done;
  std::vector<Function *> work{&entry};
  bool recursive = false, inCallee = false;
  while (!work.empty()) {
    auto *fn = work.back();
    if (done.contains(fn)) {
      work.pop_back();
      continue;
    }
    if (!visiting.insert(fn).second) {
      visiting.erase(fn);
      done.insert(fn);
      work.pop_back();
      continue;
    }
    DominatorTree dt(*fn);
    LoopInfo info(dt);
    loops += info.getLoopsInPreorder().size();
    inCallee |= fn != &entry && !info.empty();
    for (auto &bb : *fn)
      for (auto &i : bb)
        if (auto *call = dyn_cast<CallInst>(&i))
          if (auto *f = ir::calledFunction(*call)) {
            if (!f->isDeclaration()) {
              if (visiting.contains(f))
                recursive = true;
              else
                work.push_back(f);
            } else if (f->getName().starts_with("__VERIFIER_nondet_")) {
              ++reads;
              inCallee |= fn != &entry;
            }
          }
  }
  return recursive || loops > 1 || (loops && (inCallee || reads > 1));
}
} // namespace

std::optional<size_t> explicitStates(Function &entry,
                                     std::optional<unsigned> *failureBound) {
  if (failureBound)
    failureBound->reset();
  Module &module = *entry.getParent();
  // The interpreter starts at entry and cannot execute module startup/exit
  // hooks, resolvers or callbacks registered by module-level assembly.
  if (!module.getModuleInlineAsm().empty() ||
      any_of(module.global_values(), [](GlobalValue &g) { return ir::runsAtLoad(g); }))
    return std::nullopt;
  if (!entry.arg_empty())
    return std::nullopt;
  if (needsStack(entry)) {
    try {
      return Search(entry, nullptr, false).explore(false);
    } catch (const NotConcrete &) {
      return std::nullopt;
    }
  }
  DominatorTree dt(entry);
  LoopInfo loops(dt);
  if (std::distance(loops.begin(), loops.end()) != 1 ||
      !(*loops.begin())->getSubLoops().empty())
    return std::nullopt;
  auto *loop = *loops.begin();
  for (bool relational : {false, true}) {
    try {
      if (auto result = Search(entry, loop->getHeader(), relational).prove(*loop))
        return result;
    } catch (const NotConcrete &) {
    }
  }
  if (failureBound) {
    try {
      Search(entry, loop->getHeader(), false, true).prove(*loop);
    } catch (const FailureBound &failure) {
      *failureBound = failure.bound;
    } catch (const NotConcrete &) {
    }
  }
  return std::nullopt;
}

bool explicitCycle(Function &entry) {
  auto &m = *entry.getParent();
  if (!entry.hasFnAttribute("vereda.recurrent.registers") ||
      entry.hasFnAttribute("vereda.recurrent.no-cycle") || !entry.arg_empty() ||
      !m.getModuleInlineAsm().empty() || any_of(m.global_values(), ir::runsAtLoad) ||
      !needsStack(entry))
    return false;
  try {
    Search(entry, nullptr, false).explore(true);
  } catch (const Cycle &) {
    return true;
  } catch (const NotConcrete &) {
  }
  return false;
}
} // namespace vereda::analysis
