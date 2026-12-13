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
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <vector>

using namespace llvm;
namespace vereda::analysis {
namespace {
struct NotConcrete {};
struct FailureBound { unsigned bound; };
// A null value denotes a class. Its representative is valid only for
// comparisons with literals, never for computation or mutable state.
struct Letter {
  ConstantInt *value, *representative;
  Letter(ConstantInt *v = nullptr, ConstantInt *rep = nullptr)
      : value(v), representative(rep) {}
};
using Values = std::map<const Value *, Letter>;
using State = std::vector<ConstantInt *>;
enum class End { Returned, Stopped, Header };
struct Result {
  End end;
  ConstantInt *value = nullptr;
};

bool exactCall(CallInst &call, Function &f) {
  return !call.hasOperandBundles() && call.getCalledFunction() == &f &&
         call.getFunctionType() == f.getFunctionType() &&
         call.getCallingConv() == f.getCallingConv();
}

bool provider(CallInst &call, Function &f) {
  return f.getName().starts_with("__VERIFIER_nondet_") &&
         !f.getName().starts_with("__VERIFIER_nondet_uninitialised") &&
         f.getName() != "__VERIFIER_nondet_memory" &&
         call.getType()->isIntegerTy() && call.arg_empty() && f.isDeclaration() &&
         exactCall(call, f) && f.arg_empty() && f.getCallingConv() == CallingConv::C &&
         !call.doesNotReturn() && !f.doesNotReturn();
}

class Search {
  Function &entry;
  BasicBlock *header;
  CallInst *input;
  std::map<GlobalVariable *, ConstantInt *> globals;
  Values prefix;
  struct Caller {
    CallInst *call;
    Values values;
    std::set<BasicBlock *> visited;
  };
  std::vector<Caller> callers; // innermost first, fixed for one search
  struct Decision { size_t index, count; };
  std::vector<Decision> decisions;
  size_t cursor = 0;
  std::vector<GlobalVariable *> objects;
  std::vector<PHINode *> phis;
  std::map<Type *, std::vector<Letter>> alphabets;
  bool relational;
  std::set<Function *> active;
  Letter choice;
  unsigned reads = 0;
  bool started = false;
  bool failureSearch;
  bool emptyComplement = false;
  unsigned depth = 0;
  State next;
  std::set<ConstantInt *> arithmeticDomain;
  bool scalarArithmetic = false;

  // Only a single literal-valued header phi may persist in this additional
  // arithmetic mode. Union every initial and next value, ignoring conditions:
  // phi/select nodes choose existing values rather than creating new ones.
  bool finiteArithmetic() {
    if (header->getParent() != &entry || !objects.empty() || phis.size() != 1 ||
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
    // SSA definitions outside the loop are immutable for this prefix.
    // Each input retains its own class even after later reads.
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
      s.push_back(globals.at(g));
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
             bool atHeader = false, CallInst *resume = nullptr,
             std::set<BasicBlock *> visited = {}) {
    if (!active.insert(&fn).second)
      throw NotConcrete{};
    struct Guard {
      std::set<Function *> &active;
      Function *fn;
      ~Guard() { active.erase(fn); }
    } guard{active, &fn};
    while (true) {
      if (bb == header && !atHeader) {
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
      if (!resume && !visited.insert(bb).second)
        throw NotConcrete{};
      if (!atHeader && from)
        enter(bb, from, values);
      atHeader = false;
      BasicBlock *dest = nullptr;
      auto first = resume ? std::next(resume->getIterator()) : bb->begin();
      resume = nullptr;
      for (auto &i : make_range(first, bb->end())) {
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
        if (auto *r = dyn_cast<ReturnInst>(&i))
          return {End::Returned, r->getReturnValue()
                                     ? concrete(r->getReturnValue(), values)
                                     : nullptr};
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
          if (cmp->hasPoisonGeneratingFlags())
            throw NotConcrete{};
          auto left = get(cmp->getOperand(0), values);
          auto right = get(cmp->getOperand(1), values);
          auto *a = left.value, *b = right.value;
          bool answer;
          if (!a || !b) {
            // A computed concrete value need not be one of the literals
            // partitioning the input domain, so it cannot refine this class.
            auto *representative = (a ? right : left).representative;
            Value *literal = cmp->getOperand(!a ? 1 : 0);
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
          // A finite literal-state certificate admits only local concrete
          // additions/subtractions. Other arithmetic stays with BMC.
          if (b->hasPoisonGeneratingFlags())
            throw NotConcrete{};
          switch (b->getOpcode()) {
          case Instruction::Add:
          case Instruction::Sub:
            if (!scalarArithmetic)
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
          bool nondet = provider(*call, *callee);
          if (name.starts_with("__VERIFIER_nondet_") && !nondet)
            throw NotConcrete{};
          // Relational partitions admit ordinary direct calls in the prefix.
          // The loop and the failure-hint pass keep their builtin-only rules.
          if (relational || failureSearch) {
            if (!exactCall(*call, *callee) || callee->isVarArg() ||
                callee->getCallingConv() != CallingConv::C)
              throw NotConcrete{};
            if (callee->isDeclaration()) {
              bool condition = name == "__VERIFIER_assume" || name == "__VERIFIER_assert";
              bool status = name == "exit" || name == "_Exit";
              bool zero = name == "reach_error" || name == "__VERIFIER_error" || name == "abort";
              if ((!nondet && !condition && !status && !zero) ||
                  call->arg_size() != (condition || status ? 1u : 0u) ||
                  (!nondet && !call->getType()->isVoidTy()) ||
                  ((condition || status) && !call->getArgOperand(0)->getType()->isIntegerTy(32)) ||
                  ((nondet || condition) && call->doesNotReturn()))
                throw NotConcrete{};
              if (status)
                concrete(call->getArgOperand(0), values);
            } else if (started || failureSearch || name.starts_with("__VERIFIER_") ||
                       call->doesNotReturn()) {
              throw NotConcrete{};
            }
          }
          if (nondet && call->use_empty() && call != input)
            continue;
          if (call == input) {
            if (!started || ++reads != 1)
              throw NotConcrete{};
            values[&i] = choice;
          } else if (nondet) {
            if (started || failureSearch)
              throw NotConcrete{};
            const auto &letters = partition(call->getType());
            if (cursor == decisions.size())
              decisions.push_back({0, letters.size()});
            values[&i] = letters[decisions[cursor++].index];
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
                depth < std::numeric_limits<unsigned>::max())
              throw FailureBound{depth + 1};
            throw NotConcrete{};
          } else if (name == "exit" || name == "_Exit" || name == "abort") {
            if (!callee->isDeclaration())
              throw NotConcrete{};
            return {End::Stopped};
          } else {
            // A second invocation cannot share the suspended callers.
            if (started && callee == header->getParent())
              throw NotConcrete{};
            if (callee->isDeclaration() || callee->isVarArg() ||
                !exactCall(*call, *callee))
              throw NotConcrete{};
            Values args;
            for (auto &arg : callee->args()) {
              Value *actual = ir::calledArgument(*call, arg);
              if (!actual)
                throw NotConcrete{};
              args[&arg] = get(actual, values);
            }
            auto r = run(*callee, args, &callee->getEntryBlock(), nullptr);
            if (!started && r.end == End::Header)
              callers.push_back({call, std::move(values), std::move(visited)});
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
      from = bb;
      bb = dest;
    }
  }

  const std::vector<Letter> &partition(Type *type) {
    auto &alphabet = alphabets[type];
    if (!alphabet.empty())
      return alphabet;
    std::optional<bool> signedOrder;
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
                throw NotConcrete{};
              signedOrder = sign;
            }
    if (!signedOrder) {
      unsigned width = type->getIntegerBitWidth();
      bool nonempty = width >= std::numeric_limits<size_t>::digits ||
                      literals.size() < (size_t(1) << width);
      for (auto *c : literals)
        alphabet.push_back({c, c});
      if (nonempty)
        alphabet.push_back({nullptr, nullptr});
      else if (type == input->getType())
        emptyComplement = true;
    } else {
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
    return alphabet;
  }

public:
  Search(Function &fn, BasicBlock *h, CallInst *read, bool relational,
         bool failureSearch = false)
      : entry(fn), header(h), input(read), relational(relational),
        failureSearch(failureSearch) {}
  std::optional<size_t> prove() {
    for (auto &g : entry.getParent()->globals()) {
      if (auto *c = dyn_cast_or_null<ConstantInt>(
              g.hasInitializer() ? g.getInitializer() : nullptr)) {
        if (g.isThreadLocal() || g.isExternallyInitialized())
          return std::nullopt;
        globals[&g] = c;
        objects.push_back(&g);
      }
    }
    for (auto &p : header->phis())
      phis.push_back(&p);
    scalarArithmetic = finiteArithmetic();
    auto initialGlobals = globals;
    size_t count = 0;
    // Enumerate dynamic read sequences. Changing one decision discards its
    // suffix, since the new path may encounter entirely different reads.
    do {
      cursor = 0;
      globals = initialGlobals;
      callers.clear();
      prefix.clear();
      Values initial;
      if (run(entry, initial, &entry.getEntryBlock(), nullptr).end == End::Header)
        count += explore();
      while (!decisions.empty() && ++decisions.back().index == decisions.back().count)
        decisions.pop_back();
    } while (!decisions.empty());
    return count ? std::optional<size_t>(count) : std::nullopt;
  }

private:
  size_t explore() {
    started = true;
    auto alphabet = partition(input->getType());
    // Preserve the legacy conservative loop check for an empty complement.
    // It cannot supply a prefix choice or a failure hint.
    if (emptyComplement && !failureSearch)
      alphabet.push_back({nullptr, nullptr});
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
        choice = letter;
        reads = 0;
        Values values;
        size_t k = 0;
        for (auto *g : objects)
          globals[g] = state[k++];
        for (auto *p : phis)
          values[p] = state[k++];
        for (const auto &frame : callers)
          active.insert(frame.call->getFunction());
        auto r = run(*header->getParent(), values, header, nullptr, true);
        // Returning from the loop function still leaves caller code to check.
        for (const auto &frame : callers) {
          auto *call = frame.call;
          active.erase(call->getFunction());
          if (r.end != End::Returned)
            continue;
          Values saved = frame.values;
          if (!call->getType()->isVoidTy()) {
            if (!r.value)
              throw NotConcrete{};
            saved[call] = r.value;
          }
          r = run(*call->getFunction(), saved, call->getParent(), nullptr,
                  false, call, frame.visited);
        }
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
    started = false;
    return seen.size();
  }
};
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
  BasicBlock *header = nullptr;
  CallInst *input = nullptr;
  SmallVector<Function *> work{&entry};
  SmallPtrSet<Function *, 16> seen;
  while (!work.empty()) {
    auto *fn = work.pop_back_val();
    if (!seen.insert(fn).second)
      continue;
    DominatorTree dt(*fn);
    LoopInfo loops(dt);
    for (auto &bb : *fn)
      for (auto &i : bb)
        if (auto *call = dyn_cast<CallInst>(&i)) {
          auto *f = ir::calledFunction(*call);
          if (!f)
            continue;
          if (!f->isDeclaration())
            work.push_back(f);
          auto *loop = loops.getLoopFor(&bb);
          if (!loop || !provider(*call, *f))
            continue;
          // A discarded read never competes with a used loop input.
          bool nested = loop->getParentLoop() || !loop->getSubLoops().empty();
          if (call->use_empty() && (input || nested))
            continue;
          if ((input && !input->use_empty()) || nested)
            return std::nullopt;
          input = call;
          header = loop->getHeader();
        }
  }
  if (!input)
    return std::nullopt;
  for (bool relational : {false, true}) {
    try {
      if (auto result = Search(entry, header, input, relational).prove())
        return result;
    } catch (const NotConcrete &) {
    }
  }
  if (failureBound) {
    try {
      Search(entry, header, input, false, true).prove();
    } catch (const FailureBound &failure) {
      *failureBound = failure.bound;
    } catch (const NotConcrete &) {
    }
  }
  return std::nullopt;
}
} // namespace vereda::analysis
