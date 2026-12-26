#include "analysis/loop_cache.h"
#include "analysis/loops.h"
#include "analysis/andersen.h"
#include "analysis/global_pointer_slots.h"
#include "analysis/candidates.h"
#include "analysis/writes.h"
#include "ir/guarded_range.h"
#include "ir/callee.h"
#include "analysis/intervals.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/DebugProgramInstruction.h>
#include <llvm/Support/KnownBits.h>
#include <llvm/Support/Path.h>
#include <map>
#include <tuple>
#include <set>

using namespace llvm;

namespace vereda::analysis {

// Only constant, in-object addresses have a meaning independent of the path
// on which the descriptor load executes. Escapes and overlapping writes are
// unrestricted: the consumer reads the ordinary byte-memory snapshot.
const LoadInst *candidateCell(const Value *value) {
  auto *load = dyn_cast<LoadInst>(value);
  if (!load || !load->isSimple() || !load->getType()->isIntegerTy() ||
      load->getPointerAddressSpace())
    return nullptr;
  const DataLayout &dl = load->getModule()->getDataLayout();
  int64_t offset = 0;
  auto *base = GetPointerBaseWithConstantOffset(load->getPointerOperand(), offset, dl);
  if (offset < 0)
    return nullptr;
  uint64_t size;
  if (auto *slot = dyn_cast<AllocaInst>(base)) {
    if (!slot->isStaticAlloca())
      return nullptr;
    auto allocation = slot->getAllocationSize(dl);
    if (!allocation || allocation->isScalable())
      return nullptr;
    size = allocation->getFixedValue();
  } else {
    auto *global = dyn_cast<GlobalVariable>(base);
    if (!global || !global->hasInitializer() ||
        dl.getTypeAllocSize(global->getValueType()).isScalable())
      return nullptr;
    size = dl.getTypeAllocSize(global->getValueType()).getFixedValue();
  }
  uint64_t bytes = dl.getTypeStoreSize(load->getType()).getFixedValue();
  return uint64_t(offset) <= size && bytes <= size - uint64_t(offset) ? load : nullptr;
}

// Match source declarations, not LLVM's numbering of temporaries. Only
// consider values available at entry, including captured integer DAGs over
// header phis. Ordinary debug updates inside the header are not entry bindings.
// A header phi supersedes any value recorded on the preheader path.
using Declaration = std::tuple<StringRef, unsigned, unsigned, unsigned>;
using Bindings = std::map<Declaration, Value *>;

static Declaration declaration(const DIVariable &var) {
  auto *scope = dyn_cast_or_null<DILexicalBlock>(var.getScope());
  return {var.getName(), var.getLine(), scope ? scope->getLine() : 0,
          scope ? scope->getColumn() : 0};
}

static bool integerOperation(const Instruction *i) {
  return isa<BinaryOperator, ICmpInst, SelectInst, ZExtInst, SExtInst, TruncInst>(i) &&
         i->getOpcode() != Instruction::SDiv && i->getOpcode() != Instruction::UDiv &&
         i->getOpcode() != Instruction::SRem && i->getOpcode() != Instruction::URem;
}

static bool headerValue(Value *v, BasicBlock *header, DominatorTree &dt) {
  if (!v || (!v->getType()->isIntegerTy() && !v->getType()->isPointerTy()))
    return false;
  if (isa<Argument, ConstantInt>(v))
    return true;
  auto *i = dyn_cast_or_null<Instruction>(v);
  if (!i)
    return false;
  if (i->getParent() != header)
    return dt.dominates(i->getParent(), header);
  return isa<PHINode>(i) || (i->getType()->isIntegerTy() && integerOperation(i) &&
      all_of(i->operands(), [&](Value *op) { return headerValue(op, header, dt); }));
}

static Bindings headerBindings(BasicBlock *header, DominatorTree &dt,
                               std::set<Declaration> *observed = nullptr) {
  Bindings result;
  for (auto *node = dt.getNode(header); node; node = node->getIDom()) {
    BasicBlock *block = node->getBlock();
    Bindings local;
    std::set<Declaration> capturedDeclarations;
    for (Instruction &inst : *block) {
      for (DbgRecord &record : inst.getDbgRecordRange()) {
        auto *d = dyn_cast<DbgVariableRecord>(&record);
        if (!d || !d->isDbgValue() || !d->getDebugLoc() || d->getDebugLoc().getInlinedAt())
          continue;
        Value *v = nullptr;
        if (!d->hasArgList() && d->getNumVariableLocationOps() == 1 &&
            !d->getExpression()->getNumElements())
          v = d->getVariableLocationOp(0);
        bool captured = block == header && inst.getMetadata("vereda.witness.entry");
        if (!headerValue(v, header, dt))
          v = nullptr;
        if (!captured)
          if (auto *def = dyn_cast_or_null<Instruction>(v);
              def && def->getParent() == header && !isa<PHINode>(def))
            v = nullptr;
        auto key = declaration(*d->getVariable());
        if (captured && observed)
          observed->insert(key);
        // Entry observations take precedence over body debug updates.
        // Still read the first ordinary instruction's records for source
        // pointers, which do not have an integer observation.
        if (captured) {
          capturedDeclarations.insert(key);
          local[key] = v;
        } else if (!capturedDeclarations.contains(key))
          local[key] = v;
      }
      if (block == header && !isa<PHINode>(inst) &&
          !inst.getMetadata("vereda.witness.entry"))
        break;
    }
    result.insert(local.begin(), local.end());
  }
  return result;
}

// The copy contains one marker. Import a closed scalar DAG. Its reads are
// evaluated against loop-head snapshots, never executed in the program.
std::string witnessCandidate(Module &program, Module &marked, StringRef origin,
                             std::vector<Candidate> &out) {
  auto *marker = marked.getFunction("__vereda_marker");
  if (!marker || !marker->isDeclaration() || !marker->hasOneUse())
    return "missing or ambiguous marker";
  auto *call = dyn_cast<CallInst>(*marker->user_begin());
  if (!call || call->arg_size() != 1 || !call->getArgOperand(0)->getType()->isIntegerTy(1))
    return "invalid marker signature";
  Function *copy = call->getFunction();
  Function *f = program.getFunction(copy->getName());
  if (!f || f->isDeclaration())
    return "function unavailable in original program";
  DominatorTree copyDT(*copy), dt(*f);
  LoopInfo copyLoops(copyDT), loops(dt);
  auto *loop = copyLoops.getLoopFor(call->getParent());
  if (!loop || loop->getHeader() != call->getParent() || !loop->getStartLoc())
    return "marker is not in a loop header with a start location";
  DebugLoc start = loop->getStartLoc();
  BasicBlock *header = nullptr;
  for (Loop *other : loops.getLoopsInPreorder()) {
    DebugLoc at = other->getStartLoc();
    if (at && !at.getInlinedAt() && at.getLine() == start.getLine() &&
        at.getCol() == start.getCol() &&
        sys::path::filename(at->getFilename()) == sys::path::filename(start->getFilename())) {
      if (header)
        return "ambiguous loop start location";
      header = other->getHeader();
    }
  }
  if (!header)
    return "no original loop at the marked start location";

  auto inputs = headerBindings(call->getParent(), copyDT);
  std::set<Declaration> observed;
  auto originals = headerBindings(header, dt, &observed);
  auto expr = std::make_shared<WitnessExpression>();
  expr->origin = origin.str();
  expr->result = call->getArgOperand(0);
  SmallPtrSet<Value *, 16> seen, originalSeen;
  auto originalDAG = [&](auto &self, Value *v) -> void {
    if (!originalSeen.insert(v).second)
      return;
    auto *i = dyn_cast<Instruction>(v);
    if (i && i->getParent() == header && !isa<PHINode>(i)) {
      for (Value *op : i->operands())
        self(self, op);
      expr->headerInstructions.push_back(i);
    } else
      expr->headerInputs.push_back(v);
  };
  std::string reason = "unsupported integer expression";
  auto collect = [&](auto &self, Value *v) -> bool {
    if (!v->getType()->isIntegerTy() && !v->getType()->isPointerTy())
      return false;
    if (isa<ConstantInt, ConstantPointerNull>(v) || !seen.insert(v).second)
      return true;
    if (auto *g = dyn_cast<GlobalVariable>(v)) {
      auto *original = program.getNamedGlobal(g->getName());
      if (!original || original->getValueType() != g->getValueType()) {
        reason = "global address unavailable at original width: " + g->getName().str();
        return false;
      }
      expr->addresses.emplace_back(g, original);
      return true;
    }
    if (auto *ce = dyn_cast<ConstantExpr>(v)) {
      if (ce->getOpcode() != Instruction::GetElementPtr)
        return false;
      for (Value *op : ce->operands())
        if (!self(self, op))
          return false;
      return true;
    }
    auto *i = dyn_cast<Instruction>(v);
    if (i && i->getParent() == call->getParent() && !isa<PHINode>(i)) {
      if (auto *load = dyn_cast<LoadInst>(i)) {
        auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
        if (!load->isSimple()) {
          reason = "unsupported memory read";
          return false;
        }
        // A load from an array's first element also spells its address
        // as the global itself; it is not a scalar-global binding.
        if (!g || g->getValueType() != load->getType()) {
          if (!self(self, load->getPointerOperand()))
            return false;
          expr->instructions.push_back(i);
          return true;
        }
        Value *original = program.getNamedGlobal(g->getName());
        if (!original) {
          // Entry globals promoted to local SSA carry the original declaration.
          SmallVector<DIGlobalVariableExpression *, 2> debug;
          g->getDebugInfo(debug);
          if (debug.size() == 1)
            original = originals[declaration(*debug[0]->getVariable())];
        }
        auto *global = dyn_cast_or_null<GlobalVariable>(original);
        if (!original || (global ? global->getValueType() : original->getType()) != v->getType()) {
          reason = "global unavailable at original width: " + g->getName().str();
          return false;
        }
        if (!global)
          originalDAG(originalDAG, original);
        expr->inputs.emplace_back(v, original);
        return true;
      }
      if (!isa<BinaryOperator, ICmpInst, SelectInst, ZExtInst, SExtInst, TruncInst, GetElementPtrInst>(i))
        return false;
      for (Value *op : i->operands())
        if (!self(self, op))
          return false;
      expr->instructions.push_back(i);
      return true;
    }
    Value *original = nullptr;
    for (const auto &[key, value] : inputs) {
      if (value != v)
        continue;
      Value *match = originals[key];
      // A vanished header binding must not resolve to the initializer
      // from a dominating block with the same declaration.
      auto headerPhi = [&](auto &self, Value *value, BasicBlock *block) -> bool {
        auto *i = dyn_cast_or_null<Instruction>(value);
        if (!i || i->getParent() != block)
          return false;
        return isa<PHINode>(i) || (integerOperation(i) && any_of(i->operands(),
            [&](Value *op) { return self(self, op, block); }));
      };
      if (!match || match->getType() != v->getType() || (original && original != match) ||
          (!observed.contains(key) &&
           headerPhi(headerPhi, v, call->getParent()) != headerPhi(headerPhi, match, header))) {
        reason = "missing, widened or ambiguous debug binding for " + std::get<0>(key).str();
        return false;
      }
      original = match;
    }
    if (!original) {
      reason = "no header debug variable for operand";
      return false;
    }
    originalDAG(originalDAG, original);
    expr->inputs.emplace_back(v, original);
    return true;
  };
  if (!collect(collect, expr->result))
    return reason;
  Candidate c{header, {}, {}};
  c.witness = std::move(expr);
  out.push_back(std::move(c));
  return {};
}

// A same-width difference loses unsigned order across the sign bit.
// Widen before subtracting so the sign of right - left is exact. Use a
// standard width when possible so the source witness can express the sum.
Candidate unsignedLE(const BasicBlock *header, const Value *left, const Value *right,
                     const APInt &gap) {
  unsigned bits = left->getType()->getIntegerBitWidth();
  unsigned w = bits < 16 ? 16 : bits < 32 ? 32 : bits < 64 ? 64 : bits + 1;
  APInt one(w, 1);
  Candidate c{header, {{right, one}, {left, -one}},
              {ConstantRange(gap.zext(w), APInt::getSignedMinValue(w))}};
  c.zeroExtendTerms = true;
  return c;
}

bool refutedByValues(const Candidate &c, const CandidateValues &values) {
  if (c.allowed.empty() || c.ifSignedLE || c.condition)
    return false;
  unsigned width = c.allowed.front().getBitWidth();
  APInt sum(width, 0);
  for (const auto &[value, coefficient] : c.terms) {
    const APInt *known = nullptr;
    if (auto *constant = dyn_cast<ConstantInt>(value))
      known = &constant->getValue();
    else if (auto it = values.find(value); it != values.end())
      known = &it->second;
    if (!known || coefficient.getBitWidth() != width ||
        (known->getBitWidth() != width &&
         (!c.zeroExtendTerms || known->getBitWidth() > width)))
      return false;
    sum += coefficient * known->zextOrTrunc(width);
  }
  if (c.modulus) {
    if (c.modulus->getBitWidth() != width || c.modulus->isZero())
      return false;
    sum = sum.urem(*c.modulus);
  }
  return all_of(c.allowed, [&](const ConstantRange &range) {
    return range.getBitWidth() == width && !range.contains(sum);
  });
}

static std::vector<Candidate> comparisonRanges(Loop &loop, bool variableBoundsOnly) {
  const BasicBlock &selected = *loop.getHeader();
  std::vector<Candidate> out;
  for (BasicBlock *block : loop.blocks())
    for (Instruction &inst : *block) {
      auto *cmp = dyn_cast<ICmpInst>(&inst);
      if (!cmp || !cmp->isSigned() || !cmp->getOperand(0)->getType()->isIntegerTy())
        continue;
      Value *value = cmp->getOperand(0), *base = cmp->getOperand(1);
      auto predicate = cmp->getPredicate();
      auto atHeader = [&](Value *v) {
        auto *phi = dyn_cast<PHINode>(v);
        return phi && phi->getParent() == &selected;
      };
      if (!atHeader(value)) {
        std::swap(value, base);
        predicate = ICmpInst::getSwappedPredicate(predicate);
      }
      if (!atHeader(value) || !loop.isLoopInvariant(base) ||
          (variableBoundsOnly && isa<ConstantInt>(base)))
        continue;
      unsigned width = value->getType()->getIntegerBitWidth();
      APInt one(width, 1), right(width, 0);
      Candidate c{&selected, {{value, one}}, {}};
      if (auto *constant = dyn_cast<ConstantInt>(base))
        right = constant->getValue();
      else
        c.terms.push_back({base, -one});
      // A signed difference can wrap, so a variable comparison is only a
      // proposal. Entry and preservation must establish the modular range.
      for (auto pred : {predicate, ICmpInst::getInversePredicate(predicate)}) {
        c.allowed = {ConstantRange::makeExactICmpRegion(pred, right)};
        if (llvm::none_of(out, [&](const Candidate &old) {
              return old.terms == c.terms && old.allowed == c.allowed;
            }))
          out.push_back(c);
      }
    }
  // The predicate and its inverse are distinct claims even though they were
  // built by changing the same Candidate. Copies retained between steps keep
  // their ids; proposals in this newly built list each need their own.
  for (Candidate &c : out)
    c.id = nextCandidateId();
  return out;
}

std::vector<Candidate> comparisonCandidates(const BasicBlock &selected) {
  Function &f = *const_cast<Function *>(selected.getParent());
  DominatorTree dt(f);
  LoopInfo li(dt);
  Loop *loop = li.getLoopFor(&selected);
  if (!loop || loop->getHeader() != &selected)
    return {};
  return comparisonRanges(*loop, false);
}

// Follow carried phis through nested exits. Resets on a nested loop's entry
// do not identify its counter with the enclosing carried value. These links
// select proposal operands only; they do not establish an equality.
static std::vector<Candidate> relationalAtHeader(const BasicBlock &selected,
                                                  const DominatorTree &dt, const LoopInfo &li) {
  Loop *selectedLoop = li.getLoopFor(&selected);
  if (!selectedLoop || selectedLoop->getHeader() != &selected)
    return {};
  std::vector<Candidate> out;
  DenseMap<const Value *, const PHINode *> carried;
  SmallPtrSet<const Value *, 8> ambiguous;
  for (const PHINode &phi : selected.phis()) {
    SmallPtrSet<const Value *, 16> seen;
    SmallVector<const PHINode *, 16> work{&phi};
    while (!work.empty()) {
      const PHINode *p = work.pop_back_val();
      if (!seen.insert(p).second)
        continue;
      auto [it, inserted] = carried.try_emplace(p, &phi);
      if (!inserted && it->second != &phi)
        ambiguous.insert(p);
      Loop *owner = li.getLoopFor(p->getParent());
      bool header = owner && owner->getHeader() == p->getParent();
      for (unsigned i = 0; i < p->getNumIncomingValues(); ++i) {
        if (header && !owner->contains(p->getIncomingBlock(i)))
          continue;
        if (auto *next = dyn_cast<PHINode>(p->getIncomingValue(i));
            next && selectedLoop->contains(next->getParent()))
          work.push_back(next);
      }
    }
  }
  auto unitIncrement = [](const PHINode &phi, const Loop &loop) {
    bool back = false;
    for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i) {
      if (!loop.contains(phi.getIncomingBlock(i)))
        continue;
      auto *add = dyn_cast<BinaryOperator>(phi.getIncomingValue(i));
      if (!add || add->getOpcode() != Instruction::Add)
        return false;
      auto *constant = dyn_cast<ConstantInt>(add->getOperand(1));
      if (!constant || !constant->isOne() || add->getOperand(0) != &phi)
        return false;
      back = true;
    }
    return back;
  };
  auto propose = [&](Value *left, Value *right, ICmpInst::Predicate predicate) {
    unsigned width = left->getType()->getIntegerBitWidth();
    Candidate c{&selected, {}, {}};
    APInt offset(width, 0), one(width, 1);
    // Discover leaves in the original left-to-right order. Then propagate
    // each accumulated coefficient once down the shared expression DAG.
    SmallVector<const BinaryOperator *, 16> postorder;
    DenseMap<const Value *, APInt> weights;
    DenseMap<const Value *, unsigned> leaves;
    auto expand = [&](auto &&self, const Value *v) -> bool {
      if (!v->getType()->isIntegerTy(width))
        return false;
      if (!weights.try_emplace(v, width, 0).second || isa<ConstantInt>(v))
        return true;
      if (auto *op = dyn_cast<BinaryOperator>(v)) {
        if (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub) {
          if (!self(self, op->getOperand(0)) || !self(self, op->getOperand(1)))
            return false;
          postorder.push_back(op);
          return true;
        }
        if (op->getOpcode() == Instruction::Mul || op->getOpcode() == Instruction::Shl)
          if (auto *constant = dyn_cast<ConstantInt>(op->getOperand(1))) {
            if ((op->getOpcode() == Instruction::Shl && constant->getValue().uge(width)) ||
                !self(self, op->getOperand(0)))
              return false;
            postorder.push_back(op);
            return true;
          }
      }
      const Value *term = v;
      if (auto *inst = dyn_cast<Instruction>(v)) {
        bool available = (inst->getParent() == &selected && isa<PHINode>(inst)) ||
                         (inst->getParent() != &selected && dt.dominates(inst->getParent(), &selected));
        if (!available) {
          auto it = carried.find(v);
          if (it == carried.end() || ambiguous.contains(v))
            return false;
          term = it->second;
        }
      } else if (!isa<Argument>(v))
        return false;
      auto [it, fresh] = leaves.try_emplace(term, c.terms.size());
      if (fresh)
        c.terms.emplace_back(term, APInt(width, 0));
      if (term != v)
        leaves[v] = unsigned(it->second);
      return true;
    };
    if (!expand(expand, left) || !expand(expand, right))
      return;
    weights[left] += one;
    weights[right] -= one;
    for (auto *op : reverse(postorder)) {
      APInt scale = weights.lookup(op);
      if (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub) {
        weights[op->getOperand(0)] += scale;
        weights[op->getOperand(1)] += op->getOpcode() == Instruction::Sub ? -scale : scale;
      } else {
        APInt factor = cast<ConstantInt>(op->getOperand(1))->getValue();
        if (op->getOpcode() == Instruction::Shl)
          factor = one.shl(factor.getZExtValue());
        weights[op->getOperand(0)] += scale * factor;
      }
    }
    for (const auto &[v, scale] : weights)
      if (auto *constant = dyn_cast<ConstantInt>(v))
        offset += scale * constant->getValue();
      else if (auto it = leaves.find(v); it != leaves.end())
        c.terms[it->second].second += scale;
    llvm::erase_if(c.terms, [](const auto &term) { return term.second.isZero(); });
    if (!llvm::any_of(c.terms, [&](const auto &term) {
          auto *phi = dyn_cast<PHINode>(term.first);
          return phi && phi->getParent() == &selected;
        }))
      return;
    c.allowed = {ConstantRange::makeExactICmpRegion(predicate, -offset)};
    if (llvm::none_of(out, [&](const Candidate &old) {
          return old.terms == c.terms && old.allowed == c.allowed;
        }))
      out.push_back(std::move(c));
  };
  // Initial values of enclosing counters supply constant lower-bound
  // proposals for derived starts such as j = 2*i and k = j. Modular
  // differences alone admit negative aliases and cannot express signed order.
  DenseMap<Value *, ConstantInt *> starts;
  auto initial = [&](auto &&self, Value *value) -> ConstantInt * {
    if (auto *constant = dyn_cast<ConstantInt>(value))
      return constant;
    // Leave a null result while following a cycle.
    auto [it, fresh] = starts.try_emplace(value, nullptr);
    if (!fresh)
      return it->second;
    ConstantInt *result = nullptr;
    if (auto *phi = dyn_cast<PHINode>(value)) {
      Loop *owner = li.getLoopFor(phi->getParent());
      if (owner && owner->getHeader() == phi->getParent())
        if (BasicBlock *preheader = owner->getLoopPreheader())
          result = self(self, phi->getIncomingValueForBlock(preheader));
    } else if (auto *op = dyn_cast<BinaryOperator>(value)) {
      if (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub ||
          op->getOpcode() == Instruction::Mul || op->getOpcode() == Instruction::Shl) {
        ConstantInt *left = self(self, op->getOperand(0));
        ConstantInt *right = self(self, op->getOperand(1));
        if (left && right)
          result = dyn_cast_or_null<ConstantInt>(ConstantExpr::get(op->getOpcode(), left, right));
      }
    }
    starts[value] = result;
    return result;
  };
  for (BasicBlock *block : selectedLoop->blocks()) {
    Loop *owner = li.getLoopFor(block);
    if (owner && owner->getHeader() == block)
      for (PHINode &phi : block->phis()) {
        if (!phi.getType()->isIntegerTy() || !unitIncrement(phi, *owner))
          continue;
        for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i)
          if (!owner->contains(phi.getIncomingBlock(i)))
            propose(&phi, phi.getIncomingValue(i), ICmpInst::ICMP_SGE);
        if (ConstantInt *start = initial(initial, &phi))
          propose(&phi, start, ICmpInst::ICMP_SGE);
      }
    for (Instruction &inst : *block) {
      auto *cmp = dyn_cast<ICmpInst>(&inst);
      if (!cmp || !cmp->isSigned())
        continue;
      propose(cmp->getOperand(0), cmp->getOperand(1), cmp->getPredicate());
      propose(cmp->getOperand(0), cmp->getOperand(1), ICmpInst::getInversePredicate(cmp->getPredicate()));
      // A unit increment approaching a strict upper exit bound suggests an
      // inclusive header bound and an exact exit value at enclosing headers.
      // Wrapping and resets can invalidate either; both remain checked claims.
      auto *branch = dyn_cast<CondBrInst>(block->getTerminator());
      if (!owner || !branch || branch->getCondition() != cmp ||
          owner->contains(branch->getSuccessor(0)) == owner->contains(branch->getSuccessor(1)))
        continue;
      Value *value = cmp->getOperand(0), *limit = cmp->getOperand(1);
      auto predicate = cmp->getPredicate();
      if (!isa<PHINode>(value)) {
        std::swap(value, limit);
        predicate = ICmpInst::getSwappedPredicate(predicate);
      }
      auto *phi = dyn_cast<PHINode>(value);
      if (!phi || phi->getParent() != owner->getHeader() || !unitIncrement(*phi, *owner) ||
          !owner->isLoopInvariant(limit))
        continue;
      if (!owner->contains(branch->getSuccessor(0)))
        predicate = ICmpInst::getInversePredicate(predicate);
      if (predicate == ICmpInst::ICMP_SLT) {
        propose(value, limit, ICmpInst::ICMP_SLE);
        if (owner != selectedLoop)
          propose(value, limit, ICmpInst::ICMP_EQ);
      }
    }
  }
  return out;
}

// A header phi that indexes a fixed-size object in its loop, directly or
// through an extension, proposed below that object's element count. The
// exit test of a search such as loop-acceleration/array_4's (for (i = 0;
// A[i] != 0; i++), with A's last element 0) says nothing about i, so
// intervals lose it, yet the bound is inductive while the loop keeps the
// element that stops it.
static std::vector<Candidate> sizeCandidates(Function &f) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  const DataLayout &dl = f.getDataLayout();
  std::vector<Candidate> out;
  for (Instruction &i : instructions(f)) {
    auto *gep = dyn_cast<GetElementPtrInst>(&i);
    if (!gep || gep->getNumIndices() != 1)
      continue;
    Value *index = gep->getOperand(1);
    if (isa<SExtInst, ZExtInst>(index))
      index = cast<CastInst>(index)->getOperand(0);
    auto *phi = dyn_cast<PHINode>(index);
    Loop *loop = phi ? li.getLoopFor(phi->getParent()) : nullptr;
    if (!loop || loop->getHeader() != phi->getParent() || !loop->contains(gep) ||
        !phi->getType()->isIntegerTy())
      continue;
    std::optional<TypeSize> size;
    if (auto *a = dyn_cast<AllocaInst>(gep->getPointerOperand()))
      size = a->getAllocationSize(dl);
    else if (auto *g = dyn_cast<GlobalVariable>(gep->getPointerOperand()))
      size = dl.getTypeAllocSize(g->getValueType());
    uint64_t stride = dl.getTypeAllocSize(gep->getSourceElementType()).getKnownMinValue();
    unsigned width = phi->getType()->getIntegerBitWidth();
    if (!size || size->isScalable() || !stride)
      continue;
    uint64_t n = size->getFixedValue() / stride;
    if (n == 0 || (width < 64 && n >= (uint64_t(1) << width)))
      continue;
    out.push_back({phi->getParent(), {{phi, APInt(width, 1)}},
                   {ConstantRange(APInt(width, 0), APInt(width, n))}});
  }
  return out;
}

std::vector<Candidate> relationalCandidates(const BasicBlock &selected) {
  Function &f = *const_cast<Function *>(selected.getParent());
  DominatorTree dt(f);
  LoopInfo li(dt);
  std::vector<Candidate> out;
  for (Loop *loop = li.getLoopFor(&selected); loop; loop = loop->getParentLoop())
    for (auto &candidate : relationalAtHeader(*loop->getHeader(), dt, li))
      out.push_back(std::move(candidate));
  return out;
}

// A deliberately finite proposal family, not a relational abstract interpreter.
// Direct stores in one function establish locality; constants written to or
// compared with each cell supply scales and endpoints. Ignore large writers
// rather than constructing their quadratic pair set (notably ECA dispatchers).
// No proposal is trusted: entry and preservation use the ordinary consumer.
static std::vector<Candidate> globalCellCandidates(Function &entry,
                                                    ArrayRef<Candidate> scalarCandidates) {
  constexpr unsigned maxCellsPerWriter = 8, maxConstantsPerCell = 8;
  struct Cell {
    GlobalVariable *global;
    std::vector<APInt> constants;
  };
  std::vector<Cell> cells;
  // This finite-cell family relates two varying, bounded cells. A full
  // scalar range supplies no finite vocabulary; a singleton contributes
  // only a unary threshold on its partner, not a correlation. Use the same
  // eligibility for globals and phis. These scalar proposals select operands
  // only: they are never assumed here or by the reachable base check.
  std::map<std::pair<const BasicBlock *, const Value *>, const Candidate *> varyingAtHeader;
  for (const Candidate &c : scalarCandidates)
    if (c.terms.size() == 1 && c.terms.front().second.isOne() &&
        !c.modulus && !c.ifSignedLE && !c.allowed.empty() &&
        !c.allowed.front().isFullSet()) {
      if (c.allowed.size() > 1 || !c.allowed.front().isSingleElement())
        varyingAtHeader.try_emplace({c.header, c.terms.front().first}, &c);
    }
  DenseMap<Function *, SmallVector<Function *, 4>> directCalls;
  DenseMap<Function *, SmallVector<const Value *, 4>> directStores;
  SmallPtrSet<Function *, 16> reachable;
  SmallVector<Function *, 16> work{&entry};
  while (!work.empty()) {
    Function *f = work.pop_back_val();
    if (f->isDeclaration() || !reachable.insert(f).second)
      continue;
    for (Instruction &i : instructions(f)) {
      if (auto *store = dyn_cast<StoreInst>(&i))
        if (isa<GlobalVariable>(store->getPointerOperand()))
          directStores[f].push_back(store->getPointerOperand());
      if (auto *call = dyn_cast<CallBase>(&i))
        if (Function *callee = ir::calledFunction(*call); callee && !callee->isDeclaration()) {
          directCalls[f].push_back(callee);
          work.push_back(callee);
        }
    }
  }
  // This family uses one-iteration checks. A nested loop (also through a
  // call) instead needs an exit relation: assuming header correlations
  // there triggers the inner-transition refinement machinery and its much
  // larger obligations. Keep these templates in flat loop components.
  // This is a CFG/call-graph test, independent of task size or solve time.
  // Mark descendants too: proposing at the inner header would reintroduce
  // the same obligations into its enclosing step.
  LoopCache cache;
  SmallPtrSet<const BasicBlock *, 32> nestedHeaders;
  for (Function *f : reachable) {
    auto &li = cache.get(*f).loops;
    for (Loop *outer : li) {
      SmallPtrSet<const BasicBlock *, 16> headers;
      for (Loop *loop : outer->getLoopsInPreorder())
        headers.insert(loop->getHeader());
      SmallVector<Function *, 16> callees;
      auto callsIn = [&](const BasicBlock &block) {
        for (const Instruction &i : block)
          if (auto *call = dyn_cast<CallBase>(&i))
            if (Function *callee = ir::calledFunction(*call); callee && !callee->isDeclaration())
              callees.push_back(callee);
      };
      for (const BasicBlock *block : outer->blocks())
        callsIn(*block);
      SmallPtrSet<Function *, 16> seen;
      while (!callees.empty()) {
        Function *callee = callees.pop_back_val();
        if (!seen.insert(callee).second)
          continue;
        auto &calleeLI = cache.get(*callee).loops;
        for (Loop *loop : calleeLI.getLoopsInPreorder())
          headers.insert(loop->getHeader());
        append_range(callees, directCalls[callee]);
      }
      if (headers.size() > 1 || seen.contains(f))
        nestedHeaders.insert(headers.begin(), headers.end());
    }
  }
  for (GlobalVariable &g : entry.getParent()->globals()) {
    if (g.isConstant() || !g.getValueType()->isIntegerTy())
      continue;
    Cell cell{&g, {}};
    bool scalar = true, written = false;
    auto add = [&](const Value *v) {
      if (auto *c = dyn_cast<ConstantInt>(v))
        if (c->getType() == g.getValueType() &&
            !is_contained(cell.constants, c->getValue()))
          cell.constants.push_back(c->getValue());
    };
    if (g.hasInitializer())
      add(g.getInitializer());
    for (User *u : g.users()) {
      if (auto *store = dyn_cast<StoreInst>(u)) {
        scalar &= store->getPointerOperand() == &g && store->isSimple() &&
                  store->getValueOperand()->getType() == g.getValueType();
        if (reachable.contains(store->getFunction())) {
          written = true;
          add(store->getValueOperand());
        }
      } else if (auto *load = dyn_cast<LoadInst>(u)) {
        scalar &= load->getPointerOperand() == &g && load->isSimple() &&
                  load->getType() == g.getValueType();
        if (reachable.contains(load->getFunction()))
          for (User *use : load->users())
            if (auto *cmp = dyn_cast<ICmpInst>(use)) {
              add(cmp->getOperand(0));
              add(cmp->getOperand(1));
            }
      } else
        scalar = false;
    }
    if (scalar && written && !cell.constants.empty() &&
        cell.constants.size() <= maxConstantsPerCell) {
      llvm::sort(cell.constants, [](const APInt &a, const APInt &b) { return a.slt(b); });
      cells.push_back(std::move(cell));
    }
  }
  // Main's exit status is not a safety check. Keep phis only if their
  // value can reach control flow, a call argument, a store, or a callee's
  // return. Follow operands to a fixed point, including phi cycles; a
  // return-only carried value must not generate memory-cell relations.
  SmallPtrSet<const Value *, 32> live;
  SmallVector<const Value *, 32> pending;
  for (Function *f : reachable)
    for (Instruction &i : instructions(f)) {
      if (isa<CallBase, StoreInst, CondBrInst, SwitchInst>(i) ||
          (isa<ReturnInst>(i) && f != &entry))
        for (const Value *operand : i.operand_values())
          pending.push_back(operand);
    }
  while (!pending.empty()) {
    const Value *value = pending.pop_back_val();
    if (!live.insert(value).second)
      continue;
    if (auto *i = dyn_cast<Instruction>(value))
      for (const Value *operand : i->operand_values())
        pending.push_back(operand);
  }
  // Only cells of the same width can participate in a relation. Charge
  // the writer limit within that family, including its singleton cells.
  DenseMap<const Value *, unsigned> cellIndex;
  DenseMap<Type *, SmallVector<unsigned, 8>> cellsByType;
  for (unsigned n = 0; n < cells.size(); ++n) {
    cellIndex[cells[n].global] = n;
    cellsByType[cells[n].global->getValueType()].push_back(n);
  }
  std::set<std::pair<unsigned, unsigned>> pairs;
  for (Function *f : reachable) {
    DenseMap<Type *, SmallVector<unsigned, 8>> byType;
    unsigned full = 0;
    SmallPtrSet<Function *, 16> seen;
    SmallVector<Function *, 16> callees{f};
    while (!callees.empty() && full < cellsByType.size()) {
      Function *callee = callees.pop_back_val();
      if (callee->isDeclaration() || !seen.insert(callee).second)
        continue;
      for (const Value *dest : directStores[callee]) {
        auto it = cellIndex.find(dest);
        if (it == cellIndex.end())
          continue;
        auto &writes = byType[cells[it->second].global->getValueType()];
        if (writes.size() > maxCellsPerWriter || is_contained(writes, it->second))
          continue;
        writes.push_back(it->second);
        if (writes.size() > maxCellsPerWriter)
          ++full;
      }
      append_range(callees, directCalls[callee]);
    }
    for (const auto &[type, writes] : byType)
      if (writes.size() <= maxCellsPerWriter)
        for (unsigned a : writes)
          for (unsigned b : writes)
            if (a != b)
              pairs.emplace(a, b);
  }
  std::vector<Candidate> out;
  std::set<std::tuple<const BasicBlock *, const Value *, const Value *>> exclusions;
  auto propose = [&](const BasicBlock *header, const Value *left, const Value *right,
                     const std::vector<APInt> &constants) {
    auto a = varyingAtHeader.find({header, left});
    auto b = varyingAtHeader.find({header, right});
    if (nestedHeaders.contains(header) || a == varyingAtHeader.end() || b == varyingAtHeader.end() ||
        (isa<PHINode>(left) && !live.contains(left)) ||
        (isa<PHINode>(right) && !live.contains(right)))
      return;
    unsigned width = left->getType()->isIntegerTy()
                         ? left->getType()->getIntegerBitWidth()
                         : cast<GlobalVariable>(left)->getValueType()->getIntegerBitWidth();
    // Independent exclusions can survive even when a joint interval
    // includes an unreachable component. Check each literal separately
    // and test whether the two cells can coincide under wrapping.
    APInt one(width, 1);
    if (exclusions.emplace(header, left, nullptr).second)
      for (const APInt &c : constants)
        out.push_back({header, {{left, one}}, {ConstantRange(c).inverse()}});
    if (!exclusions.contains({header, right, left})) {
      exclusions.emplace(header, left, right);
      // Avoid checking a redundant disequality for disjoint scalar ranges.
      if (any_of(a->second->allowed, [&](const ConstantRange &l) {
            return any_of(b->second->allowed, [&](const ConstantRange &r) {
              return !l.intersectWith(r).isEmptySet();
            });
          }))
        out.push_back({header, {{left, one}, {right, -one}},
                       {ConstantRange(APInt(width, 0)).inverse()}});
    }
    APInt low = constants.front(), high = constants.back();
    if (high.isMaxSignedValue())
      return;
    for (const APInt &scale : constants) {
      if (scale.isZero())
        continue;
      for (APInt coefficient : {scale, -scale})
        out.push_back({header, {{left, APInt(width, 1)}, {right, coefficient}},
                       {ConstantRange(low, high + 1)}});
    }
  };
  for (Function *f : reachable) {
    auto &li = cache.get(*f).loops;
    for (Loop *loop : li.getLoopsInPreorder()) {
      for (auto [a, b] : pairs)
        propose(loop->getHeader(), cells[a].global, cells[b].global, cells[a].constants);
      // Scalar replacement can turn private global cells into header phis.
      // Keep that representation in the same finite family. Constants on
      // their incoming expressions and comparisons supply the vocabulary.
      SmallVector<const PHINode *, 8> eligible;
      DenseMap<Type *, SmallVector<const PHINode *, 8>> phisByType;
      for (const PHINode &phi : loop->getHeader()->phis())
        if (phi.getType()->isIntegerTy() && live.contains(&phi) &&
            varyingAtHeader.contains({loop->getHeader(), &phi})) {
          eligible.push_back(&phi);
          phisByType[phi.getType()].push_back(&phi);
        }
      for (const PHINode *phi : eligible) {
        const auto &phis = phisByType[phi->getType()];
        if (phis.size() > maxCellsPerWriter)
          continue;
        std::vector<APInt> constants;
        SmallPtrSet<const Value *, 32> seen;
        SmallVector<const Value *, 16> values{phi};
        auto add = [&](const Value *v) {
          if (auto *c = dyn_cast<ConstantInt>(v))
            if (c->getType() == phi->getType() && !is_contained(constants, c->getValue()))
              constants.push_back(c->getValue());
        };
        while (!values.empty() && constants.size() <= maxConstantsPerCell) {
          const Value *value = values.pop_back_val();
          if (!seen.insert(value).second)
            continue;
          add(value);
          // A constant has no use list of its own; it is a leaf.
          if (isa<Constant>(value))
            continue;
          for (const User *u : value->users())
            if (auto *cmp = dyn_cast<ICmpInst>(u)) {
              add(cmp->getOperand(0));
              add(cmp->getOperand(1));
            }
          if (auto *inst = dyn_cast<Instruction>(value))
            if (isa<PHINode, BinaryOperator, SelectInst>(inst))
              for (const Value *operand : inst->operand_values())
                if (operand->getType() == phi->getType() &&
                    !(isa<BinaryOperator>(inst) && isa<ConstantInt>(operand)))
                  values.push_back(operand);
        }
        if (constants.empty() || constants.size() > maxConstantsPerCell)
          continue;
        llvm::sort(constants, [](const APInt &a, const APInt &b) { return a.slt(b); });
        for (const PHINode *other : phis)
          if (other != phi && other->getType() == phi->getType())
            propose(loop->getHeader(), phi, other, constants);
        auto globals = cellsByType.find(phi->getType());
        if (globals != cellsByType.end() && phis.size() + globals->second.size() <= maxCellsPerWriter)
          for (unsigned index : globals->second) {
            const Cell &cell = cells[index];
            propose(loop->getHeader(), phi, cell.global, constants);
            propose(loop->getHeader(), cell.global, phi, cell.constants);
          }
      }
    }
  }
  return out;
}

// Follow the acyclic arithmetic that scales a length. At a phi, join
// incoming edge ranges without following recurrences through the back edge.
static ConstantRange divisorRange(Value *v, Instruction &use, DominatorTree &dt) {
  auto range = ir::guardedRange(v, use.getParent(), nullptr, dt);
  if (auto *phi = dyn_cast<PHINode>(v)) {
    auto incoming = ConstantRange::getEmpty(range.getBitWidth());
    for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
      incoming = incoming.unionWith(ir::guardedRange(phi->getIncomingValue(i),
                    phi->getIncomingBlock(i), phi->getParent(), dt));
    return range.intersectWith(incoming);
  }
  if (auto *ext = dyn_cast<ZExtInst>(v))
    return range.intersectWith(divisorRange(ext->getOperand(0), *ext, dt)
                               .zeroExtend(range.getBitWidth()));
  if (auto *shift = dyn_cast<BinaryOperator>(v); shift && shift->getOpcode() == Instruction::Shl)
    if (auto *k = dyn_cast<ConstantInt>(shift->getOperand(1)); k && k->getValue().ult(range.getBitWidth()))
      return range.intersectWith(divisorRange(shift->getOperand(0), *shift, dt)
                                 .shl(ConstantRange(k->getValue())));
  return range;
}

static void quotientProductCandidates(Function &f, std::vector<Candidate> &out) {
  if (none_of(instructions(f), [](const auto &i) { return i.getOpcode() == Instruction::UDiv; }))
    return;
  DominatorTree dt(f);
  SmallPtrSet<Value *, 4> lengths;
  for (Instruction &i : instructions(f)) {
    unsigned op = i.getOpcode();
    bool sign = op == Instruction::SDiv || op == Instruction::SRem;
    // Only reachable code: there an instruction cannot use itself, so the
    // walks over zext and shl below end.
    if ((!sign && op != Instruction::UDiv && op != Instruction::URem) ||
        !dt.isReachableFromEntry(i.getParent()))
      continue;
    Value *v = i.getOperand(1);
    if (!v->getType()->isIntegerTy())
      return;
    auto range = divisorRange(v, i, dt);
    if (range.isEmptySet() || range.contains(APInt(range.getBitWidth(), 0)) ||
        (sign && range.contains(APInt::getAllOnes(range.getBitWidth()))))
      return;
    if (op == Instruction::UDiv) {
      while (true) {
        lengths.insert(v);
        if (auto *ext = dyn_cast<ZExtInst>(v))
          v = ext->getOperand(0);
        else if (auto *shift = dyn_cast<BinaryOperator>(v);
                 shift && shift->getOpcode() == Instruction::Shl && isa<ConstantInt>(shift->getOperand(1)))
          v = shift->getOperand(0);
        else
          break;
      }
    }
  }
  LoopInfo loops(dt);
  for (Instruction &i : instructions(f)) {
    auto *mul = dyn_cast<IntrinsicInst>(&i);
    auto *loop = loops.getLoopFor(i.getParent());
    if (!loop || !mul || mul->getIntrinsicID() != Intrinsic::smul_with_overflow)
      continue;
    Value *x = mul->getArgOperand(0), *y = mul->getArgOperand(1);
    if ((!lengths.contains(x) && !lengths.contains(y)) ||
        !loop->isLoopInvariant(x) || !loop->isLoopInvariant(y))
      continue;
    Candidate c{loop->getHeader(), {}, {}};
    c.positiveProduct = std::make_pair(x, y);
    out.push_back(std::move(c));
  }
}

// Follow exit values through LCSSA, bypass merges and constant offsets to
// phis on entry to a sibling loop. A merge or an offset can invalidate the
// source range, so each receiving phi needs its own checked claim.
static SmallVector<PHINode *> receivingCounters(Value *counter, Value *tested,
                                                  Loop &source, LoopInfo &loops) {
  SmallVector<PHINode *> receivers;
  SmallVector<Value *> work{counter, tested};
  SmallPtrSet<Value *, 16> seen;
  while (!work.empty()) {
    Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    for (Use &use : v->uses()) {
      auto *i = dyn_cast<Instruction>(use.getUser());
      if (!i || source.contains(i))
        continue;
      auto *phi = dyn_cast<PHINode>(i);
      Loop *owner = loops.getLoopFor(i->getParent());
      if (owner != source.getParentLoop()) {
        if (phi && owner && owner->getParentLoop() == source.getParentLoop() &&
            owner->getHeader() == phi->getParent() && !owner->contains(phi->getIncomingBlock(use)) &&
            !llvm::is_contained(receivers, phi))
          receivers.push_back(phi);
        continue;
      }
      if (phi || (i->getOpcode() == Instruction::Add && isa<ConstantInt>(i->getOperand(1))))
        work.push_back(i);
    }
  }
  return receivers;
}

// Collect possible unit updates through branches and selects. Stop at
// header phis so the search never follows a previous iteration.
static bool countsBits(PHINode &phi, Loop &loop) {
  SmallVector<Value *> work;
  SmallPtrSet<Value *, 8> seen;
  for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i)
    if (loop.contains(phi.getIncomingBlock(i)))
      work.push_back(phi.getIncomingValue(i));
  bool added = false;
  while (!work.empty()) {
    Value *v = work.pop_back_val();
    if (v == &phi || !seen.insert(v).second)
      continue;
    if (auto *merge = dyn_cast<PHINode>(v);
        merge && loop.contains(merge) && merge->getParent() != loop.getHeader()) {
      llvm::append_range(work, merge->incoming_values());
      continue;
    }
    if (auto *select = dyn_cast<SelectInst>(v)) {
      work.push_back(select->getTrueValue());
      work.push_back(select->getFalseValue());
      continue;
    }
    auto *add = dyn_cast<BinaryOperator>(v);
    if (!add || add->getOpcode() != Instruction::Add)
      return false;
    Value *base = add->getOperand(0), *delta = add->getOperand(1);
    if (delta == &phi)
      std::swap(base, delta);
    if (base != &phi || !computeKnownBits(delta, phi.getDataLayout()).getMaxValue().ule(1))
      return false;
    added = true;
  }
  return added;
}

std::optional<LoopGuard> normalizeLoopGuard(const Loop &loop, const BasicBlock *block) {
  auto *br = dyn_cast<CondBrInst>(block->getTerminator());
  auto *cmp = br ? dyn_cast<ICmpInst>(br->getCondition()) : nullptr;
  if (!cmp)
    return std::nullopt;
  bool in0 = loop.contains(br->getSuccessor(0)), in1 = loop.contains(br->getSuccessor(1));
  bool exits = in0 != in1;
  auto pred = exits && !in0 ? cmp->getInversePredicate() : cmp->getPredicate();
  Value *tested = cmp->getOperand(0), *limit = cmp->getOperand(1);
  if (loop.isLoopInvariant(tested)) {
    std::swap(tested, limit);
    pred = ICmpInst::getSwappedPredicate(pred);
  }
  if (!loop.isLoopInvariant(limit))
    return std::nullopt;
  return LoopGuard{tested, limit, pred, exits};
}

// A guard on the sum itself suggests an inclusive bound at the header.
// A counter starting ahead of the sum also suggests a minimum distance
// between the two. All proposals require entry and preservation checks.
static void unsignedGuardBounds(Loop &loop, LoopInfo &loops, std::vector<Candidate> &out) {
  BasicBlock *header = loop.getHeader(), *entry = loop.getLoopPreheader();
  if (!entry)
    return;
  for (BasicBlock *block : loop.blocks()) {
    if (loops.getLoopFor(block) != &loop)
      continue;
    auto guard = normalizeLoopGuard(loop, block);
    if (!guard || !ICmpInst::isUnsigned(guard->pred))
      continue;
    auto *index = dyn_cast<PHINode>(guard->tested);
    if (!index || index->getParent() != header ||
        !guard->tested->getType()->isIntegerTy() || guard->tested->getType()->isIntegerTy(1))
      continue;
    if (block != header) {
      if ((guard->pred == ICmpInst::ICMP_ULT || guard->pred == ICmpInst::ICMP_UGE) &&
          countsBits(*index, loop))
        out.push_back(unsignedLE(header, index, guard->limit));
      continue;
    }
    auto *start = dyn_cast<ConstantInt>(index->getIncomingValueForBlock(entry));
    if (guard->pred != ICmpInst::ICMP_ULT || (start && start->isZero()))
      continue;
    auto step = constantStep(*index, loop);
    if (!step || !step->isOne())
      continue;
    out.push_back(unsignedLE(header, index, guard->limit));
    if (!start)
      continue;
    for (PHINode &sum : header->phis()) {
      if (&sum == index || sum.getType() != guard->tested->getType())
        continue;
      auto *initial = dyn_cast<ConstantInt>(sum.getIncomingValueForBlock(entry));
      if (!initial || initial->getValue().ugt(start->getValue()) || !countsBits(sum, loop))
        continue;
      out.push_back(unsignedLE(header, &sum, index, start->getValue() - initial->getValue()));
      // If the loop can be skipped with index > limit, the bound on
      // the index fails on entry. The sum may still be within the limit.
      out.push_back(unsignedLE(header, &sum, guard->limit));
    }
  }
}

static void sequentialRanges(Loop &loop, LoopInfo &loops, DominatorTree &dt,
                             std::vector<Candidate> &out) {
  BasicBlock *entry = loop.getLoopPreheader();
  if (!entry)
    return;
  SmallVector<BasicBlock *> exits;
  loop.getExitingBlocks(exits);
  for (BasicBlock *exit : exits) {
    auto guard = normalizeLoopGuard(loop, exit);
    if (!guard || (guard->pred != ICmpInst::ICMP_NE && guard->pred != ICmpInst::ICMP_SLT))
      continue;
    Value *tested = guard->tested, *limit = guard->limit;
    Value *counter = tested;
    if (auto *inc = dyn_cast<BinaryOperator>(tested); inc && inc->getOpcode() == Instruction::Add)
      if (auto *stride = dyn_cast<ConstantInt>(inc->getOperand(1)); stride && stride->isOne())
        counter = inc->getOperand(0);
    auto *phi = dyn_cast<PHINode>(counter);
    if (!phi || phi->getParent() != loop.getHeader() || !phi->getType()->isIntegerTy())
      continue;
    auto *start = dyn_cast<ConstantInt>(phi->getIncomingValueForBlock(entry));
    if (!start)
      continue;
    auto receivers = receivingCounters(phi, tested, loop, loops);
    if (receivers.empty())
      continue;
    auto step = constantStep(*phi, loop);
    if (!step || !step->isOne())
      continue;
    APInt one = *step;
    auto propose = [&](PHINode *value, ICmpInst::Predicate upper) {
      BasicBlock *header = value->getParent();
      out.push_back({header, {{value, one}},
                     {ConstantRange::makeExactICmpRegion(ICmpInst::ICMP_SGE, start->getValue())}});
      if (auto *def = dyn_cast<Instruction>(limit); def && !dt.properlyDominates(def->getParent(), header))
        return;
      out.push_back({header, {{value, one}, {limit, -one}},
                     {ConstantRange::makeExactICmpRegion(upper, APInt(one.getBitWidth(), 0))}});
    };
    // A test of the increment can keep the source strictly below the
    // limit. Its exit value, or a later header value, may equal the limit.
    propose(phi, counter == tested ? ICmpInst::ICMP_SLE : ICmpInst::ICMP_SLT);
    for (PHINode *receiver : receivers)
      propose(receiver, ICmpInst::ICMP_SLE);
  }
}

static bool counterWidth(const PHINode &phi) {
  auto *ty = dyn_cast<IntegerType>(phi.getType());
  return ty && ty->getBitWidth() >= 8 && ty->getBitWidth() <= 64;
}

// Both proposals need one element per index at a loop-invariant base.
// Only the pointwise prefix proof handles a truncated counter.
static PHINode *storeIndex(Loop &loop, StoreInst &store, bool allowTruncation) {
  auto *gep = dyn_cast<GetElementPtrInst>(store.getPointerOperand());
  if (!store.isSimple() || !gep || gep->getNumIndices() != 1 ||
      !loop.isLoopInvariant(gep->getPointerOperand()))
    return nullptr;
  Value *index = gep->getOperand(1);
  if (isa<SExtInst, ZExtInst>(index) || (allowTruncation && isa<TruncInst>(index)))
    index = cast<Instruction>(index)->getOperand(0);
  auto *phi = dyn_cast<PHINode>(index);
  auto *ty = dyn_cast<IntegerType>(store.getValueOperand()->getType());
  if (!phi || phi->getParent() != loop.getHeader() || !counterWidth(*phi) || !ty ||
      ty->getBitWidth() < 8 || ty->getBitWidth() > 64 || !isPowerOf2_32(ty->getBitWidth()) ||
      gep->getDataLayout().getTypeAllocSize(gep->getSourceElementType()) != ty->getBitWidth() / 8)
    return nullptr;
  return phi;
}

// Reuse the comparisons required by the consumer as proposals for the
// producer. Object identity here only selects the predicate to try. The
// actual memory transition has to prove it, including every aliasing store.
using ElementGoals = MapVector<const Value *, Candidate::ElementGoal>;

static void observeElement(ICmpInst &cmp, bool truth, ElementGoals &goals) {
  for (unsigned side : {0u, 1u}) {
    auto *read = dyn_cast<LoadInst>(cmp.getOperand(side));
    if (!read || !read->isSimple() || !read->getType()->isIntegerTy())
      continue;
    auto *gep = dyn_cast<GetElementPtrInst>(read->getPointerOperand());
    if (!gep || gep->getNumIndices() != 1)
      continue;
    auto pred = truth ? cmp.getPredicate() : cmp.getInversePredicate();
    if (side)
      pred = ICmpInst::getSwappedPredicate(pred);
    auto *other = cmp.getOperand(1 - side);
    auto *base = getUnderlyingObject(gep);
    if (auto *c = dyn_cast<ConstantInt>(other)) {
      auto r = ConstantRange::makeExactICmpRegion(pred, c->getValue());
      if (!r.isFullSet() && !r.isEmptySet())
        goals[base].range = std::move(r);
    } else if (pred == ICmpInst::ICMP_EQ) {
      Value *index = gep->getOperand(1);
      if (isa<SExtInst, ZExtInst, TruncInst>(index))
        index = cast<Instruction>(index)->getOperand(0);
      if (index == other)
        goals[base].equalsIndex = true;
    }
  }
}

// A conditional store is a proposal too. Preservation has to rule out holes.
static void writtenPrefix(Loop &loop, const ElementGoals &goals, std::vector<Candidate> &out) {
  auto *header = loop.getHeader();
  if (loop.getParentLoop() || !loop.getSubLoops().empty() ||
      !hasSingleElement(header->phis()))
    return;
  StoreInst *store = nullptr;
  bool multiple = false;
  for (BasicBlock *bb : loop.blocks())
    for (Instruction &i : *bb)
      if (auto *w = dyn_cast<StoreInst>(&i)) {
        if (store) {
          if (goals.empty())
            return;
          multiple = true;
          if (!goals.contains(getUnderlyingObject(w->getPointerOperand())) ||
              !storeIndex(loop, *w, /*allowTruncation=*/true))
            continue;
        }
        store = w;
      }
  if (!store || !storeIndex(loop, *store, /*allowTruncation=*/true))
    return;
  Candidate c{header, {}, {}};
  c.prefixStore = store;
  auto it = goals.find(getUnderlyingObject(store->getPointerOperand()));
  if (it != goals.end()) {
    auto goal = it->second;
    if (goal.range && !store->getValueOperand()->getType()->isIntegerTy(goal.range->getBitWidth()))
      goal.range.reset();
    if (goal.range || goal.equalsIndex) {
      goal.multipleWriters = multiple;
      goal.includeSeed = any_of(loop.blocks(), [&](BasicBlock *bb) {
        return any_of(*bb, [&](Instruction &i) {
          auto *load = dyn_cast<LoadInst>(&i);
          return load && getUnderlyingObject(load->getPointerOperand()) == it->first;
        });
      });
      c.elementGoal = std::make_shared<Candidate::ElementGoal>(std::move(goal));
    }
  }
  if (multiple && !c.elementGoal)
    return;
  out.push_back(std::move(c));
}

struct ComponentRecurrences {
  AssumptionCache ac;
  TargetLibraryInfoImpl tlii;
  TargetLibraryInfo tli;
  ScalarEvolution se;

  ComponentRecurrences(Function &f, DominatorTree &dt, LoopInfo &loops)
      : ac(f), tlii(f.getParent()->getTargetTriple()), tli(tlii), se(f, tli, ac, dt, loops) {}
};

using Goals = SmallVector<std::pair<ICmpInst *, bool>>;

// Claim a later comparison of an array element for the elements an earlier
// loop has read. The comparison may use the values that loop leaves behind,
// other elements at the same index, and the branches that lead to it.
static void readPrefix(Loop &loop, const Goals &goals, DominatorTree &dt, ScalarEvolution &se,
                       std::vector<Candidate> &out) {
  auto *header = loop.getHeader();
  auto *latch = loop.getLoopLatch();
  if (loop.getParentLoop() || !loop.getSubLoops().empty() || !latch)
    return;
  // One load for each distinct recurrence of addresses.
  MapVector<const SCEVAddRecExpr *, const LoadInst *> reads;
  for (BasicBlock *bb : loop.blocks())
    for (Instruction &i : *bb)
      if (auto *load = dyn_cast<LoadInst>(&i))
        if (auto *address = dyn_cast<SCEVAddRecExpr>(addressOf(se, load->getPointerOperand()));
            address && address->isAffine() && address->getLoop() == &loop)
          reads.insert({address, load});
  if (reads.empty())
    return;
  auto before = [&](const Value *v) {
    auto *i = dyn_cast<Instruction>(v);
    return isa<Argument>(v) || (isa<Constant>(v) && !isa<UndefValue>(v)) ||
           (i && dt.properlyDominates(i->getParent(), header));
  };
  auto propose = [&](ICmpInst *cmp, bool truth, unsigned side) {
    auto pred = truth ? cmp->getPredicate() : cmp->getInversePredicate();
    if (side)
      pred = CmpInst::getSwappedPredicate(pred);
    // The element itself, possibly widened: the step replaces one that
    // breaks the claim by a value next to the other operand.
    const Value *operand = cmp->getOperand(side);
    if (isa<SExtInst, ZExtInst>(operand))
      operand = cast<Instruction>(operand)->getOperand(0);
    auto *element = dyn_cast<LoadInst>(operand);
    if (!element || !element->isSimple() || !element->getType()->isIntegerTy())
      return;
    unsigned width = element->getType()->getIntegerBitWidth();
    if (width < 8 || width > 64 || !isPowerOf2_32(width))
      return;
    // The address is start + step * n, for the iteration n of a later loop
    // or for a value n that it depends on.
    auto claim = [&](const SCEV *start, const SCEV *step, const BasicBlock *later,
                     const Value *index) {
      Candidate::ReadGoal goal{nullptr, element, later, index, 0, side, pred, {}, {}, {}};
      SmallPtrSet<const Value *, 16> seen;
      std::function<bool(const Value *)> collect = [&](const Value *v) {
        if (v == goal.index || v == element || before(v) || seen.contains(v))
          return true;
        auto *i = const_cast<Instruction *>(dyn_cast<Instruction>(v));
        if (!i)
          return false;
        if (loop.contains(i)) {
          if (isa<PHINode>(i) && i->getParent() == header)
            return true;
          for (PHINode &phi : header->phis())
            if (phi.getIncomingValueForBlock(latch) == v) {
              goal.updates.push_back({v, &phi});
              return seen.insert(v).second;
            }
          return false;
        }
        auto *load = dyn_cast<LoadInst>(i);
        auto *phi = dyn_cast<PHINode>(i);
        if (phi && phi->getParent() == goal.later && se.isSCEVable(phi->getType()))
          if (auto *r = dyn_cast<SCEVAddRecExpr>(se.getSCEV(phi));
              r && r->getLoop()->getHeader() == goal.later)
            return true;
        if (phi ? phi->getNumIncomingValues() != 1
                : !(isa<BinaryOperator, CastInst, CmpInst, SelectInst, GetElementPtrInst>(i) ||
                    (load && load->isSimple() &&
                     (i->getType()->isIntegerTy() || i->getType()->isPointerTy()))))
          return false;
        if (!all_of(i->operands(), [&](const Use &use) { return collect(use); }))
          return false;
        goal.instructions.push_back(i);
        return seen.insert(v).second;
      };
      if (!collect(cmp->getOperand(0)) || !collect(cmp->getOperand(1)))
        return;
      // Without a branch it cannot evaluate, the claim is only stronger.
      BasicBlock *target = cmp->getParent();
      for (auto *node = dt.getNode(target)->getIDom(); node && !loop.contains(node->getBlock());
           node = node->getIDom())
        if (auto *branch = dyn_cast<CondBrInst>(node->getBlock()->getTerminator()))
          for (unsigned n : {0u, 1u})
            if (dt.dominates(BasicBlockEdge(node->getBlock(), branch->getSuccessor(n)), target)) {
              size_t mark = goal.instructions.size(), updates = goal.updates.size();
              auto known = seen;
              if (collect(branch->getCondition())) {
                goal.guards.push_back({branch->getCondition(), n == 0});
              } else {
                goal.instructions.resize(mark);
                goal.updates.resize(updates);
                seen = std::move(known);
              }
            }
      for (auto [recurrence, read] : reads) {
        // Both read the same elements, some iterations apart. The step puts the
        // claim in the array as one ascending run of whole elements.
        auto *stride = dyn_cast<SCEVConstant>(recurrence->getStepRecurrence(se));
        auto *distance = dyn_cast<SCEVConstant>(se.getMinusSCEV(recurrence->getStart(), start));
        if (!stride || !distance || step != stride || stride->getAPInt().slt(width / 8) ||
            !distance->getAPInt().srem(stride->getAPInt()).isZero())
          continue;
        goal.read = read;
        goal.shift = distance->getAPInt().sdiv(stride->getAPInt()).getSExtValue();
        Candidate c{header, {}, {}};
        c.prefixStore = cmp;
        c.readGoal = std::make_shared<Candidate::ReadGoal>(goal);
        out.push_back(std::move(c));
      }
    };
    const SCEV *address = addressOf(se, element->getPointerOperand());
    if (auto *r = dyn_cast<SCEVAddRecExpr>(address)) {
      if (r->isAffine() && r->getLoop() != &loop)
        claim(r->getStart(), r->getStepRecurrence(se), r->getLoop()->getHeader(), nullptr);
      return;
    }
    SmallSetVector<Value *, 2> values;
    SCEVExprContains(address, [&](const SCEV *e) {
      if (auto *u = dyn_cast<SCEVUnknown>(e); u && u->getType()->isIntegerTy())
        values.insert(u->getValue());
      return false;
    });
    for (Value *v : values) {
      if (auto *i = dyn_cast<Instruction>(v); i && loop.contains(i))
        continue;
      auto at = [&](uint64_t n) {
        ValueToSCEVMapTy map{{v, se.getConstant(v->getType(), n)}};
        return SCEVParameterRewriter::rewrite(address, se, map);
      };
      claim(at(0), se.getMinusSCEV(at(1), at(0)), nullptr, v);
    }
  };
  for (auto [cmp, truth] : goals)
    if (!loop.contains(cmp) && dt.dominates(header, cmp->getParent()))
      for (unsigned side : {0u, 1u})
        propose(cmp, truth, side);
}

// A deliberately broad proposal: a rejected scalar or a store with holes
// loses only a candidate. The walker checks empty entry and every back edge.
// The loops that read the array without writing say what to add up.
static void predicateCounts(LoopInfo &li, Loop &loop, std::vector<Candidate> &out) {
  if (loop.getParentLoop() || !loop.getSubLoops().empty()) return;
  for (BasicBlock *bb : loop.blocks())
    for (Instruction &inst : *bb) {
      auto *store = dyn_cast<StoreInst>(&inst);
      auto *phi = store ? storeIndex(loop, *store, /*allowTruncation=*/false) : nullptr;
      if (!phi) continue;
      SmallVector<Loop *, 2> readers;
      auto *array = getUnderlyingObject(store->getPointerOperand());
      for (Loop *reader : li)
        if (reader->isInnermost() &&
            none_of(reader->blocks(), [](BasicBlock *b) { return any_of(*b, IsaPred<StoreInst>); }) &&
            any_of(reader->blocks(), [&](BasicBlock *b) {
              return any_of(*b, [&](Instruction &i) {
                auto *load = dyn_cast<LoadInst>(&i);
                return load && load->getType() == store->getValueOperand()->getType() &&
                       getUnderlyingObject(load->getPointerOperand()) == array;
              });
            }))
          readers.push_back(reader);
      for (PHINode &count : loop.getHeader()->phis()) {
        if (&count == phi || !counterWidth(count) || readers.empty()) continue;
        for (Loop *reader : readers)
          for (PHINode &fold : reader->getHeader()->phis())
            if (fold.getType() == count.getType()) {
              Candidate c{loop.getHeader(), {}, {}};
              c.prefixStore = store;
              c.predicateIndex = phi;
              c.predicateCounter = &count;
              c.predicateFold = &fold;
              out.push_back(std::move(c));
            }
        // A strict guard on this count suggests its closed bound after a
        // unit increment. It remains a proposal, checked on every back edge.
        for (BasicBlock *block : loop.blocks())
          for (Instruction &inst : *block)
            if (auto *cmp = dyn_cast<ICmpInst>(&inst);
                cmp && cmp->getOperand(0) == &count &&
                (cmp->getPredicate() == ICmpInst::ICMP_SLT ||
                 cmp->getPredicate() == ICmpInst::ICMP_ULT))
              if (auto *limit = dyn_cast<ConstantInt>(cmp->getOperand(1));
                  limit && limit->getValue().isStrictlyPositive() &&
                  !limit->getValue().isMaxSignedValue()) {
                APInt upper = limit->getValue() + 1;
                out.push_back(Candidate{loop.getHeader(), {{&count, APInt(upper.getBitWidth(), 1)}},
                                        {ConstantRange(APInt(upper.getBitWidth(), 0), upper)}});
              }
      }
      return;
    }
}

// A store through an opaque address can introduce an object missing
// from the inclusion graph. Try its value together with the load hints.
// A partial overwrite can change the offset, so propose only object IDs.
// Entry and preservation still check the actual loaded pointer.
static void storedObjects(Loop &loop, DominatorTree &dt, Andersen &graph,
                          ArrayRef<const StoreInst *> stores, std::vector<Candidate> &out) {
  auto *header = loop.getHeader();
  const auto &dl = header->getDataLayout();
  SlotMerges merges;
  SmallSetVector<const Value *, 8> targets, cells;
  // Bound both the number of checks and the size of each disjunction.
  constexpr unsigned limit = 16;
  // Dominating stores supplement the graph even when their destination
  // is opaque. The graph alone can also supply the entire proposal.
  for (auto *s : stores)
    if (dt.dominates(s, header)) {
      targets.insert(s->getValueOperand());
      if (targets.size() > limit)
        return;
    }
  for (auto *bb : loop.blocks())
    for (auto &i : *bb) {
      auto *s = dyn_cast<StoreInst>(&i);
      if (!s)
        continue;
      auto *load = dyn_cast<LoadInst>(getUnderlyingObject(s->getPointerOperand()));
      if (!load)
        continue;
      auto slots = globalPointerSlots(merges, *load);
      if (slots.empty())
        continue;
      auto hints = graph.hints(load);
      if (hints.empty())
        continue;
      for (auto [base, offset] : hints) {
        if (!base)
          targets.insert(ConstantPointerNull::get(cast<PointerType>(load->getType())));
        else if (auto *g = dyn_cast<GlobalVariable>(base); g && !g->getAddressSpace())
          targets.insert(base);
        if (targets.size() > limit)
          return;
      }
      for (auto [base, offset] : slots) {
        auto *g = cast<GlobalVariable>(const_cast<Value *>(base));
        auto *index = ConstantInt::get(dl.getIntPtrType(header->getContext()), offset);
        cells.insert(ConstantExpr::getGetElementPtr(Type::getInt8Ty(header->getContext()), g, index));
        if (cells.size() > limit)
          return;
      }
    }
  if (cells.empty() || targets.empty())
    return;
  auto addresses = std::make_shared<std::vector<const Value *>>(targets.begin(), targets.end());
  for (const auto *cell : cells) {
    Candidate c{header, {}, {}};
    c.pointer = cell;
    c.objectsOnly = true;
    c.addresses = addresses;
    out.push_back(std::move(c));
  }
}

// Try a common finite domain for pointer phis and pointer cells.
// Constants used to initialise pointers are only hints: the ordinary
// candidate checks must also cover every alias, call and subsequent store.
static void pointerSets(Loop &loop, DominatorTree &dt, Andersen &graph,
                        ArrayRef<const StoreInst *> initializers,
                        std::vector<Candidate> &out) {
  auto *header = loop.getHeader();
  SmallSetVector<const Value *, 4> values, cells;
  // A dominating store may select among several addresses. Include
  // each alternative, including null, without enumerating paths.
  SmallPtrSet<const Value *, 16> seen;
  auto addressesOf = [&](const Value *value) {
    SmallVector<const Value *, 8> pending{value};
    while (!pending.empty()) {
      auto *v = pending.pop_back_val();
      if (!seen.insert(v).second)
        continue;
      auto *expr = dyn_cast<GEPOperator>(v);
      if (isa<GlobalVariable, ConstantPointerNull>(v) ||
          (expr && isa<ConstantExpr>(expr) && expr->hasAllConstantIndices() &&
           !expr->getType()->getPointerAddressSpace() &&
           isa<GlobalVariable>(expr->getPointerOperand())))
        values.insert(v);
      else if (auto *select = dyn_cast<SelectInst>(v)) {
        pending.push_back(select->getTrueValue());
        pending.push_back(select->getFalseValue());
      } else if (auto *phi = dyn_cast<PHINode>(v)) {
        for (const Value *incoming : phi->incoming_values())
          pending.push_back(incoming);
      } else if (auto *call = dyn_cast<CallInst>(v)) {
        // Directly returned static addresses are hints too. Both entry
        // and preservation still check the real return on each path.
        if (auto *f = call->getCalledFunction(); f && seen.insert(f).second)
          for (const BasicBlock &bb : *f)
            if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
              if (auto *address = dyn_cast_or_null<Constant>(ret->getReturnValue());
                  address && address->getType() == call->getType())
                pending.push_back(address);
      }
    }
  };
  bool hasPointerPhi = false;
  for (const PHINode &phi : header->phis())
    if (phi.getType()->isPointerTy() && !phi.getType()->getPointerAddressSpace()) {
      hasPointerPhi = true;
      SmallSetVector<const Value *, 4> stable;
      bool heap = false;
      for (auto [base, off] : graph.hints(&phi)) {
        if (!base) {
          values.insert(ConstantPointerNull::get(cast<PointerType>(phi.getType())));
          continue;
        }
        if (off || base->getType() != phi.getType())
          continue;
        if (isa<GlobalVariable>(base)) {
          values.insert(base);
          stable.insert(base);
        } else if (auto *call = dyn_cast<CallInst>(base);
                   call && call->getFunction() == header->getParent() &&
                   !loop.contains(call) && dt.dominates(call, header)) {
          stable.insert(call);
          heap = true;
        }
      }
      // Propose equality to actual pre-loop SSA results, which already
      // include allocation failure. Never substitute a site for all its
      // generations or infer liveness. An independent null or any other
      // missing alternative can refute initiation or preservation.
      if (heap) {
        Candidate c{header, {}, {}};
        c.pointer = &phi;
        c.addresses =
            std::make_shared<std::vector<const Value *>>(stable.begin(), stable.end());
        out.push_back(std::move(c));
      } else
        cells.insert(&phi);
      for (const Value *v : phi.incoming_values())
        addressesOf(v);
    }
  if (!hasPointerPhi)
    return;
  const DataLayout &dl = header->getDataLayout();
  for (const StoreInst *s : initializers) {
    if (!dt.dominates(s, header))
      continue;
    int64_t off;
    auto *g = dyn_cast<GlobalVariable>(
        GetPointerBaseWithConstantOffset(s->getPointerOperand(), off, dl));
    if (!g || g->isDeclaration() || off < 0 || !g->getValueType()->isSized())
      continue;
    TypeSize size = dl.getTypeAllocSize(g->getValueType());
    if (size.isScalable() || uint64_t(off) + dl.getPointerSize() > size.getFixedValue())
      continue;
    cells.insert(s->getPointerOperand());
    addressesOf(s->getValueOperand());
  }
  if (values.empty())
    return;
  auto addresses = std::make_shared<std::vector<const Value *>>(values.begin(), values.end());
  for (const Value *v : cells) {
    Candidate c{header, {}, {}};
    c.pointer = v;
    c.addresses = addresses;
    out.push_back(std::move(c));
  }
}

// A memory value observed before an opaque call is a proposal only.
// Require the normal initiation and preservation queries for each one.
// Aliases and calls may refute it, in which case the step is replayed.
static void stackCells(Loop &loop, DominatorTree &dt, std::vector<Candidate> &out) {
  SmallPtrSet<const AllocaInst *, 8> cells;
  bool opaque = false;
  for (BasicBlock *bb : loop.blocks())
    for (Instruction &i : *bb) {
      if (auto *c = dyn_cast<CallBase>(&i)) {
        auto *f = ir::calledFunction(*c);
        opaque |= f && f->isDeclaration() && !f->isIntrinsic() && c->mayWriteToMemory() &&
                  !f->getName().starts_with("__VERIFIER_");
      }
      if (auto *load = dyn_cast<LoadInst>(&i))
        if (auto *a = dyn_cast<AllocaInst>(load->getPointerOperand());
            a && a->isStaticAlloca() && !loop.contains(a) && load->isSimple() &&
            a->getAllocatedType() == load->getType() && load->getType()->isIntegerTy())
          cells.insert(a);
    }
  if (!opaque)
    return;
  for (auto *a : cells)
    for (auto *user : a->users())
      if (auto *store = dyn_cast<StoreInst>(user);
          store && store->getPointerOperand() == a && !loop.contains(store) &&
          dt.dominates(store, loop.getHeader()))
        if (auto *c = dyn_cast<ConstantInt>(store->getValueOperand());
            c && c->getType() == a->getAllocatedType())
          out.push_back({loop.getHeader(), {{a, APInt(c->getBitWidth(), 1)}},
                         {ConstantRange(c->getValue())}});
}

static constexpr unsigned MaxProposalsPerHeader = 32;

// Re-evaluate a small integer expression from the current arrival. Only
// constants and this header's registers may be leaves. In particular a
// nondeterministic input of the current iteration is never a state guard.
static bool registerExpression(Value *v, BasicBlock *header, WitnessExpression &expr,
                               unsigned depth = 0) {
  if (depth > 8 || expr.headerInstructions.size() >= 16)
    return false;
  if (isa<ConstantInt>(v))
    return true;
  if (auto *phi = dyn_cast<PHINode>(v)) {
    if (phi->getParent() != header || !phi->getType()->isIntegerTy())
      return false;
    if (!is_contained(expr.headerInputs, phi))
      expr.headerInputs.push_back(phi);
    return true;
  }
  auto *i = dyn_cast<Instruction>(v);
  if (!i || !i->getType()->isIntegerTy())
    return false;
  if (is_contained(expr.headerInstructions, i))
    return true;
  switch (i->getOpcode()) {
  case Instruction::Trunc:
  case Instruction::ZExt:
  case Instruction::SExt:
  case Instruction::And:
  case Instruction::Xor:
  case Instruction::ICmp:
    break;
  case Instruction::LShr:
  case Instruction::AShr: {
    auto *amount = dyn_cast<ConstantInt>(i->getOperand(1));
    if (!amount || amount->getValue().uge(i->getType()->getIntegerBitWidth()))
      return false;
    break;
  }
  default:
    return false;
  }
  for (Value *op : i->operands())
    if (!registerExpression(op, header, expr, depth + 1))
      return false;
  expr.headerInstructions.push_back(i);
  return true;
}

static void detach(WitnessExpression &claim) {
  // Private expressions must not add users to the program's PHIs:
  // subsequent analyses traverse those use lists as program IR.
  auto storage = std::make_shared<ProposalInstructions>();
  DenseMap<Value *, Value *> copies;
  for (auto &[binding, input] : claim.inputs) {
    auto leaf = std::make_shared<Argument>(input->getType());
    copies[binding] = leaf.get();
    binding = leaf.get();
    storage->inputs.push_back(std::move(leaf));
  }
  for (auto *inst : claim.instructions) {
    auto *copy = inst->clone();
    for (unsigned j = 0; j < copy->getNumOperands(); ++j)
      if (auto found = copies.find(copy->getOperand(j)); found != copies.end())
        copy->setOperand(j, found->second);
    copies[inst] = copy;
    storage->values.push_back(copy);
  }
  claim.result = copies.lookup(claim.result);
  if (claim.guard) claim.guard = copies.lookup(claim.guard);
  claim.instructions = storage->values;
  claim.ownedInstructions = std::move(storage);
}

// Pair back-edge updates through a common expression. Only a small projection
// DAG is copied; fresh inputs and arithmetic are never interpreted as state.
// The resulting claim is still subject to initiation and preservation.
static void registerUpdateEqualities(Loop &loop, std::vector<Candidate> &out) {
  auto *header = loop.getHeader();
  unsigned intPhis = 0;
  for (PHINode &phi : header->phis())
    if (phi.getType()->isIntegerTy())
      ++intPhis;
  if (intPhis < 2)
    return;
  constexpr unsigned maxRoutes = 4, maxDepth = 6;
  auto pick = [&](Value *v, unsigned route) {
    SmallPtrSet<PHINode *, 8> seen;
    while (auto *p = dyn_cast<PHINode>(v)) {
      if (p->getParent() == header || !seen.insert(p).second ||
          route >= p->getNumIncomingValues())
        break;
      v = p->getIncomingValue(route);
    }
    return v;
  };
  auto projectable = [](Instruction *i) {
    switch (i->getOpcode()) {
    case Instruction::Trunc: case Instruction::ZExt: case Instruction::SExt:
    case Instruction::And: case Instruction::Xor:
      return true;
    case Instruction::LShr: case Instruction::AShr:
      return isa<ConstantInt>(i->getOperand(1));
    default:
      return false;
    }
  };
  // Every successful projection replaces some node of the left update by
  // the other register. Index those possible replacements, including the
  // arms exposed when a validity flag selects a common update.
  DenseMap<std::pair<BasicBlock *, Value *>, SmallVector<PHINode *, 2>> updates;
  for (PHINode &phi : header->phis()) {
    if (!phi.getType()->isIntegerTy())
      continue;
    for (unsigned edge = 0; edge < phi.getNumIncomingValues(); ++edge) {
      auto *block = phi.getIncomingBlock(edge);
      if (!loop.contains(block))
        continue;
      Value *input = phi.getIncomingValue(edge);
      for (unsigned route = 0; route < (isa<PHINode>(input) ? maxRoutes : 1); ++route) {
        Value *v = pick(input, route);
        if (v == &phi || isa<Constant>(v))
          continue;
        updates[{block, v}].push_back(&phi);
        if (auto *sel = dyn_cast<SelectInst>(v)) {
          updates[{block, sel->getTrueValue()}].push_back(&phi);
          updates[{block, sel->getFalseValue()}].push_back(&phi);
        }
      }
    }
  }
  unsigned count = 0, attempts = 0;
  for (auto &narrow : header->phis()) {
    if (!narrow.getType()->isIntegerTy())
      continue;
    SmallSetVector<PHINode *, 8> matches;
    for (unsigned edge = 0; edge < narrow.getNumIncomingValues(); ++edge) {
      auto *block = narrow.getIncomingBlock(edge);
      if (!loop.contains(block))
        continue;
      auto collect = [&](auto &&self, Value *v, unsigned depth) -> void {
        if (v != &narrow)
          if (auto it = updates.find({block, v}); it != updates.end())
            matches.insert(it->second.begin(), it->second.end());
        auto *i = dyn_cast<Instruction>(v);
        if (i && depth < maxDepth && projectable(i))
          for (Value *op : i->operands())
            self(self, op, depth + 1);
      };
      Value *input = narrow.getIncomingValue(edge);
      for (unsigned route = 0; route < (isa<PHINode>(input) ? maxRoutes : 1); ++route) {
        Value *v = pick(input, route);
        if (auto *sel = dyn_cast<SelectInst>(v)) {
          collect(collect, sel->getTrueValue(), 0);
          collect(collect, sel->getFalseValue(), 0);
        } else
          collect(collect, v, 0);
      }
    }
    auto ordered = matches.takeVector();
    llvm::sort(ordered, [](PHINode *a, PHINode *b) { return a->comesBefore(b); });
    for (PHINode *match : ordered) {
      if (match == &narrow)
        continue;
      auto &wide = *match;
      for (unsigned edge = 0; edge < narrow.getNumIncomingValues(); ++edge) {
        auto *block = narrow.getIncomingBlock(edge);
        if (!loop.contains(block))
          continue;
        int other = wide.getBasicBlockIndex(block);
        if (other < 0)
          continue;
        if (++attempts > 4096 || count == 64)
          return;
        auto *join = dyn_cast<PHINode>(narrow.getIncomingValue(edge));
        if (join && join->getParent() == header) join = nullptr;
        unsigned routes = join ? std::min(maxRoutes, join->getNumIncomingValues()) : 1;
        for (unsigned route = 0; route < routes; ++route) {
        // Record the exact (joinBlock, pred) path while unwrapping non-header
        // PHIs (cycle-safe via seen) so sibling PHIs match by predecessor
        // BasicBlock rather than positional operand index.
        SmallVector<std::pair<BasicBlock *, BasicBlock *>, 4> path;
        SmallPtrSet<PHINode *, 8> seen;
        Value *leftBase = narrow.getIncomingValue(edge);
        while (auto *p = dyn_cast<PHINode>(leftBase)) {
          if (p->getParent() == header || !seen.insert(p).second ||
              route >= p->getNumIncomingValues())
            break;
          path.emplace_back(p->getParent(), p->getIncomingBlock(route));
          leftBase = p->getIncomingValue(route);
        }
        auto pickPath = [&](Value *v) -> Value * {
          SmallPtrSet<PHINode *, 8> seenOther;
          size_t step = 0;
          while (auto *p = dyn_cast<PHINode>(v)) {
            if (p->getParent() == header || !seenOther.insert(p).second)
              break;
            if (step < path.size() && p->getParent() == path[step].first) {
              int idx = p->getBasicBlockIndex(path[step].second);
              if (idx < 0)
                return nullptr;
              v = p->getIncomingValue(idx);
            } else if (route < p->getNumIncomingValues()) {
              v = p->getIncomingValue(route);
            } else {
              break;
            }
            ++step;
          }
          return v;
        };
        for (unsigned arm = 0; arm != 2; ++arm) {
          Value *left = leftBase;
          Value *right = pickPath(wide.getIncomingValue(other));
          if (!left || !right || left == &narrow || right == &wide || isa<Constant>(right))
            continue;
          WitnessExpression expr;
          expr.origin = "register update field";
          expr.ownedInstructions = std::make_shared<ProposalInstructions>();
          auto own = [&](Instruction *i) {
            expr.ownedInstructions->values.push_back(i);
            return i;
          };

          // Matching conditional updates supply a validity condition. Carry it
          // through a Boolean register updated from the same condition.
          if (auto *a = dyn_cast<SelectInst>(left))
            if (auto *b = dyn_cast<SelectInst>(right);
                b && a->getCondition() == b->getCondition()) {
              for (auto &flag : header->phis()) {
                int at = flag.getBasicBlockIndex(block);
                if (at < 0) continue;
                Value *update = pickPath(flag.getIncomingValue(at));
                if (!update) continue;
                if (auto *ext = dyn_cast<ZExtInst>(update))
                  update = ext->getOperand(0);
                if (flag.getType()->isIntegerTy() && update == a->getCondition()) {
                  expr.guard = flag.getType()->isIntegerTy(1) ? static_cast<Value *>(&flag)
                      : own(new TruncInst(&flag, Type::getInt1Ty(header->getContext())));
                  expr.guardValue = arm == 0;
                  left = arm == 0 ? a->getTrueValue() : a->getFalseValue();
                  right = arm == 0 ? b->getTrueValue() : b->getFalseValue();
                  break;
                }
              }
            }
          if (arm && !expr.guard)
            continue;
          auto project = [&](auto &&self, Value *v, unsigned depth) -> Value * {
            if (v == right)
              return &wide;
            if (isa<ConstantInt>(v))
              return v;
            auto *i = dyn_cast<Instruction>(v);
            if (!i || depth == maxDepth || !projectable(i))
              return nullptr;
            SmallVector<Value *, 2> operands;
            for (Value *op : i->operands()) {
              Value *mapped = self(self, op, depth + 1);
              if (!mapped) return nullptr;
              operands.push_back(mapped);
            }
            auto *copy = own(i->clone());
            for (unsigned j = 0; j < operands.size(); ++j)
              copy->setOperand(j, operands[j]);
            return copy;
          };
          Value *projection = project(project, left, 0);
          if (!projection || projection->getType() != narrow.getType())
            continue;
          expr.result = own(new ICmpInst(ICmpInst::ICMP_EQ, &narrow, projection));
          if (!registerExpression(expr.result, header, expr) || expr.headerInputs.size() != 2 ||
              (expr.guard && !registerExpression(expr.guard, header, expr)))
            continue;
          auto propose = [&](WitnessExpression claim) {
            claim.origin += " " + std::to_string(count);
            for (auto *p : claim.headerInputs)
              claim.inputs.emplace_back(const_cast<Value *>(p), p);
            claim.instructions = std::move(claim.headerInstructions);
            claim.headerInputs.clear();
            detach(claim);
            Candidate c{header, {}, {}};
            c.witness = std::make_shared<WitnessExpression>(std::move(claim));
            out.push_back(std::move(c));
            return ++count == 64;
          };
          if (propose(expr)) return;
          if (!expr.guard)
            for (auto *body : loop.blocks()) {
              auto *br = dyn_cast<CondBrInst>(body->getTerminator());
              if (!br) continue;
              auto guarded = expr;
              guarded.guard = br->getCondition();
              if (!registerExpression(guarded.guard, header, guarded)) continue;
              for (bool polarity : {true, false}) {
                guarded.guardValue = polarity;
                if (propose(guarded)) return;
              }
            }
        }
        }
      }
    }
  }
}

// A chain of single-input LCSSA copies names the same register. Do not
// select one arm of a merge, even when another arm looks unreachable.
static PHINode *carriedRegister(Value *v, LoopInfo &loops) {
  SmallPtrSet<PHINode *, 4> path;
  auto *phi = dyn_cast<PHINode>(v);
  while (phi && !loops.isLoopHeader(phi->getParent())) {
    if (phi->getNumIncomingValues() != 1 || !path.insert(phi).second)
      return nullptr;
    phi = dyn_cast<PHINode>(phi->getIncomingValue(0));
  }
  return phi;
}

// A value that stays unchanged on one arm suggests two phases. Propose
// the checked comparison on the updating arm and the entry value on the
// other. Neither direction, nor even a single phase change, is assumed.
static std::pair<Value *, bool> updateArm(const PHINode &phi, Loop &loop, DominatorTree &dt) {
  auto *latch = loop.getLoopLatch();
  if (!latch)
    return {};
  auto *back = phi.getIncomingValueForBlock(latch);
  if (auto *sel = dyn_cast<SelectInst>(back)) {
    if ((sel->getTrueValue() == &phi) != (sel->getFalseValue() == &phi))
      return {sel->getCondition(), sel->getFalseValue() == &phi};
  }
  auto *merge = dyn_cast<PHINode>(back);
  if (!merge || merge->getNumIncomingValues() != 2 || merge->getParent() == loop.getHeader())
    return {};
  auto *node = dt.getNode(merge->getParent());
  if (!node || !node->getIDom())
    return {};
  auto *br = dyn_cast<CondBrInst>(node->getIDom()->getBlock()->getTerminator());
  if (!br)
    return {};
  for (unsigned i : {0u, 1u}) {
    if (merge->getIncomingValue(i) != &phi || merge->getIncomingValue(1 - i) == &phi)
      continue;
    // Edge dominance includes a direct edge from the branch into the PHI.
    auto kept = [&](unsigned side) {
      return dt.dominates(BasicBlockEdge(br->getParent(), br->getSuccessor(side)),
                          merge->getOperandUse(i));
    };
    bool yes = kept(0);
    if (yes != kept(1))
      return {br->getCondition(), !yes};
  }
  return {};
}

// Load the cell in the arrival snapshot. holds() checks readability,
// alignment and initialisation even if the comparison has a guard.
static bool appendCell(LoadInst &load, BasicBlock *header, DominatorTree &dt,
                       SmallSetVector<Instruction *, 8> &reads) {
  if (!load.isSimple() || load.getPointerAddressSpace())
    return false;
  // Rebuild only fixed addresses. In particular a post-loop index or a
  // pointer loaded at the exit cannot serve as a header input.
  SmallVector<Instruction *, 4> path;
  Value *base = load.getPointerOperand();
  while (auto *gep = dyn_cast<GEPOperator>(base)) {
    if (!gep->hasAllConstantIndices())
      return false;
    if (auto *inst = dyn_cast<Instruction>(base))
      path.push_back(inst);
    base = gep->getPointerOperand();
  }
  if (auto *g = dyn_cast<GlobalVariable>(base)) {
    if (!g->hasInitializer() || g->isThreadLocal() || g->isConstant())
      return false;
  } else {
    auto *a = dyn_cast<AllocaInst>(base);
    if (!a || !dt.dominates(a, header) || !framePrivateLocal(a))
      return false;
  }
  reads.insert(path.rbegin(), path.rend());
  reads.insert(&load);
  return true;
}

struct PostCounts {
  unsigned cells = 0, guards = 0, products = 0;
};

// An expression of several changing registers can have a constant step
// even if none of its operands does. Project each arithmetic side of a
// post-loop property, and tie its value to an ordinary induction variable.
// Evaluating at zero gives the constant term of its one-step difference.
// This is only a proposal: the step checks all inputs and branch choices.
static void expressionRecurrence(Value *root, LoopInfo &loops, DominatorTree &dt,
                                 std::optional<ComponentRecurrences> &components,
                                 std::vector<Candidate> &out,
                                 DenseMap<BasicBlock *, PostCounts> &counts) {
  auto *op = dyn_cast<BinaryOperator>(root);
  if (!op || !op->getType()->isIntegerTy())
    return;
  unsigned w = root->getType()->getIntegerBitWidth();
  auto arithmetic = [](Value *v) {
    auto *b = dyn_cast<BinaryOperator>(v);
    return b && (b->getOpcode() == Instruction::Add ||
                 b->getOpcode() == Instruction::Sub ||
                 b->getOpcode() == Instruction::Mul);
  };
  Loop *loop = nullptr;
  WitnessExpression expr;
  SmallPtrSet<Value *, 16> seen;
  SmallVector<std::pair<Value *, bool>> work{{root, false}};
  bool product = false;
  while (!work.empty()) {
    auto [v, ready] = work.pop_back_val();
    if (ready) {
      expr.instructions.push_back(cast<Instruction>(v));
      continue;
    }
    if (!seen.insert(v).second || isa<ConstantInt>(v))
      continue;
    if (arithmetic(v)) {
      auto *b = cast<BinaryOperator>(v);
      product |= b->getOpcode() == Instruction::Mul &&
                 !isa<ConstantInt>(b->getOperand(0)) && !isa<ConstantInt>(b->getOperand(1));
      work.emplace_back(v, true);
      for (Value *arg : b->operands())
        work.emplace_back(arg, false);
    } else {
      auto *phi = carriedRegister(v, loops);
      if (!phi || (loop && loop->getHeader() != phi->getParent()))
        return;
      loop = loops.getLoopFor(phi->getParent());
      expr.inputs.emplace_back(v, phi);
    }
  }
  if (!product || !loop || loop->contains(op))
    return;
  auto *header = loop->getHeader();
  auto *entry = loop->getLoopPreheader();
  auto *back = loop->getLoopLatch();
  if (!entry || !back || counts[header].products >= MaxProposalsPerHeader)
    return;

  // Target expressions that are simpler than their components. When all
  // inputs already have additive recurrences in this loop, leave them to
  // scalar evolution rather than adding products to the induction query.
  if (!components)
    components.emplace(*header->getParent(), dt, loops);
  if (llvm::all_of(expr.inputs, [&](auto binding) {
        auto *phi = cast<PHINode>(binding.second);
        auto *r = dyn_cast<SCEVAddRecExpr>(components->se.getSCEV(const_cast<PHINode *>(phi)));
        return r && r->getLoop() == loop;
      }))
    return;

  // Sample one arm of each merge and use zero for unknown inputs. A
  // different arm or a term we do not understand can spoil the proposal,
  // but cannot bypass its inductive check. Share subexpressions and break
  // cycles at zero, including cycles through nested loops.
  DenseMap<Value *, APInt> values;
  auto evaluate = [&](Value *value) {
    work.emplace_back(value, false);
    while (!work.empty()) {
      auto [v, ready] = work.pop_back_val();
      if (!ready && !values.try_emplace(v, w, 0).second)
        continue;
      if (auto *c = dyn_cast<ConstantInt>(v))
        values[v] = c->getValue();
      else if (arithmetic(v)) {
        auto *b = cast<BinaryOperator>(v);
        if (!ready) {
          work.emplace_back(v, true);
          for (Value *arg : b->operands())
            work.emplace_back(arg, false);
          continue;
        }
        auto &x = values[b->getOperand(0)], &y = values[b->getOperand(1)];
        values[v] = b->getOpcode() == Instruction::Add ? x + y
                    : b->getOpcode() == Instruction::Sub ? x - y : x * y;
      } else {
        Value *arm = nullptr;
        if (auto *p = dyn_cast<PHINode>(v); p && p->getParent() != header && loop->contains(p))
          arm = p->getIncomingValue(0);
        else if (auto *s = dyn_cast<SelectInst>(v))
          arm = s->getTrueValue();
        if (!arm)
          continue;
        if (ready)
          values[v] = values[arm];
        else {
          work.emplace_back(v, true);
          work.emplace_back(arm, false);
        }
      }
    }
    return values[value];
  };
  for (auto [arg, original] : expr.inputs) {
    auto *p = cast<PHINode>(original);
    auto *start = dyn_cast<ConstantInt>(p->getIncomingValueForBlock(entry));
    if (!start)
      return;
    values[arg] = start->getValue();
  }
  APInt initial = evaluate(root);
  values.clear();
  for (auto [arg, original] : expr.inputs)
    values[arg] = APInt(w, 0);
  APInt origin = evaluate(root);
  values.clear();
  DenseMap<Value *, APInt> next;
  for (auto [arg, original] : expr.inputs) {
    auto *p = cast<PHINode>(original);
    next[arg] = evaluate(p->getIncomingValueForBlock(back));
  }
  values = std::move(next);
  APInt delta = evaluate(root) - origin;
  expr.ownedInstructions = std::make_shared<ProposalInstructions>();
  auto own = [&](Instruction *i) {
    expr.ownedInstructions->values.push_back(i);
    expr.instructions.push_back(i);
    return i;
  };
  Value *rhs = ConstantInt::get(root->getType(), initial);
  if (!delta.isZero()) {
    for (PHINode &phi : header->phis()) {
      if (phi.getType() != root->getType())
        continue;
      auto *start = dyn_cast<ConstantInt>(phi.getIncomingValueForBlock(entry));
      auto step = constantStep(phi, *loop);
      if (!start || !step || (!step->isOne() && !step->isAllOnes()))
        continue;
      expr.inputs.emplace_back(&phi, &phi);
      auto *count = own(BinaryOperator::CreateSub(&phi, start));
      auto *scale = ConstantInt::get(root->getType(), step->isOne() ? delta : -delta);
      rhs = own(BinaryOperator::CreateAdd(rhs, own(BinaryOperator::CreateMul(count, scale))));
      break;
    }
    if (isa<ConstantInt>(rhs))
      return;
  }
  expr.result = own(new ICmpInst(ICmpInst::ICMP_EQ, root, rhs));
  expr.origin = "expression recurrence";
  expr.productRecurrence = true;
  detach(expr);
  Candidate c{header, {}, {}};
  c.witness = std::make_shared<WitnessExpression>(std::move(expr));
  out.push_back(std::move(c));
  ++counts[header].products;
}

// Project the comparison and its guard together. A saved load that
// dominates the header remains an SSA input. A fixed reload after the
// loop instead proposes a read at every arrival, subject to both checks.
static void postHeaderExpression(CmpInst &cmp, bool truth, LoopInfo &loops,
                                 DominatorTree &dt, std::vector<Candidate> &out,
                                 DenseMap<BasicBlock *, PostCounts> &counts,
                                 BasicBlock *header = nullptr, Value *guard = nullptr,
                                 bool polarity = true) {
  WitnessExpression expr;
  expr.result = &cmp;
  expr.guard = guard;
  expr.guardValue = polarity;
  expr.negate = !truth;
  SmallVector<LoadInst *, 4> loads;
  SmallPtrSet<Value *, 16> seen;
  SmallVector<std::pair<Value *, bool>> work{{&cmp, false}};
  if (guard)
    work.emplace_back(guard, false);
  while (!work.empty()) {
    auto [v, ready] = work.pop_back_val();
    if (ready) {
      expr.instructions.push_back(cast<Instruction>(v));
      continue;
    }
    if (!seen.insert(v).second || isa<ConstantInt, ConstantFP>(v))
      continue;
    Type *ty = v->getType();
    if (!ty->isIntegerTy() && !ty->isFloatingPointTy())
      return;
    auto *op = dyn_cast<Instruction>(v);
    // Do not add a product or division to an otherwise cheap induction
    // query. A precomputed result may still be a dominating input.
    if (op && ty->isIntegerTy() && op->getOpcode() != Instruction::Mul &&
        (integerOperation(op) || isa<FCmpInst>(op))) {
      // Shift poison cannot be modelled by a total bit-vector operation.
      if (op->isShift()) {
        auto *n = dyn_cast<ConstantInt>(op->getOperand(1));
        if (!n || n->getValue().uge(ty->getIntegerBitWidth()))
          return;
      }
      work.emplace_back(v, true);
      for (Value *arg : op->operands())
        work.emplace_back(arg, false);
      continue;
    }
    auto *phi = carriedRegister(v, loops);
    if (phi && !loops.getLoopFor(phi->getParent())->contains(&cmp)) {
      // Prefer the inner header when another operand is an enclosing phi.
      if (!guard && (!header || dt.dominates(header, phi->getParent())))
        header = phi->getParent();
      expr.inputs.emplace_back(v, phi);
    } else if (auto *load = dyn_cast<LoadInst>(v))
      loads.push_back(load);
    else if (op || isa<Argument>(v))
      expr.inputs.emplace_back(v, v);
    else
      return;
  }
  // Without a carried register, find the nearest exited loop dominating
  // the comparison. At least one load must actually follow that loop.
  if (!header && !loads.empty())
    for (auto *n = dt.getNode(cmp.getParent()); n; n = n->getIDom()) {
      auto *loop = loops.getLoopFor(n->getBlock());
      if (loop && loop->getHeader() == n->getBlock() && !loop->contains(&cmp) &&
          any_of(loads, [&](auto *load) {
            return dt.dominates(loop->getHeader(), load->getParent()) && !loop->contains(load);
          })) {
        header = loop->getHeader();
        break;
      }
    }
  if (!header)
    return;
  Loop &loop = *loops.getLoopFor(header);
  auto &count = counts[header];
  SmallSetVector<Instruction *, 8> reads;
  for (auto *load : loads) {
    if (dt.properlyDominates(load->getParent(), header))
      expr.inputs.emplace_back(load, load);
    else if (count.cells >= MaxProposalsPerHeader || loop.contains(load) ||
             !dt.dominates(header, load->getParent()) || !appendCell(*load, header, dt, reads))
      return;
  }
  expr.instructions.insert(expr.instructions.begin(), reads.begin(), reads.end());
  for (auto &input : expr.inputs) {
    auto *i = dyn_cast<Instruction>(input.second);
    if (i && !(isa<PHINode>(i) && i->getParent() == header) &&
        !dt.properlyDominates(i->getParent(), header))
      return;
  }
  auto propose = [&](WitnessExpression claim) {
    if (claim.guard)
      ++count.guards;
    if (!reads.empty() && claim.result == &cmp)
      ++count.cells;
    Candidate c{header, {}, {}};
    c.witness = std::make_shared<WitnessExpression>(std::move(claim));
    out.push_back(std::move(c));
  };
  if (guard) {
    if (count.guards < MaxProposalsPerHeader)
      propose(std::move(expr));
    return;
  }
  // Keep a direct integer comparison in the compact range representation.
  unsigned side = isa<ConstantInt>(cmp.getOperand(0));
  auto *k = dyn_cast<ConstantInt>(cmp.getOperand(1 - side));
  if (k && expr.instructions.size() == 1 && expr.inputs.size() == 1) {
    auto pred = side ? cmp.getSwappedPredicate() : cmp.getPredicate();
    if (!truth)
      pred = CmpInst::getInversePredicate(pred);
    Candidate c{header, {}, {}};
    c.terms.emplace_back(expr.inputs.front().second, APInt(k->getBitWidth(), 1));
    c.allowed.push_back(ConstantRange::makeExactICmpRegion(pred, k->getValue()));
    out.push_back(std::move(c));
  } else
    propose(expr);
  // A short-circuit assertion or a conditional error edge may only need
  // the comparison on one branch. Rebuild its guard with the same rules.
  for (auto *n = dt.getNode(cmp.getParent()); n && n->getBlock() != header;) {
    n = n->getIDom();
    if (!n || loop.contains(n->getBlock()) ||
        count.guards >= MaxProposalsPerHeader ||
        (!reads.empty() && count.cells >= MaxProposalsPerHeader))
      break;
    auto *br = dyn_cast<CondBrInst>(n->getBlock()->getTerminator());
    if (!br)
      continue;
    auto required = [&](unsigned side) {
      return dt.dominates(BasicBlockEdge(br->getParent(), br->getSuccessor(side)), cmp.getParent());
    };
    bool yes = required(0);
    if (yes != required(1))
      postHeaderExpression(cmp, truth, loops, dt, out, counts, header, br->getCondition(), yes);
  }
  if (!loop.getLoopPreheader())
    return;
  for (auto &input : expr.inputs) {
    if (!reads.empty() && count.cells >= MaxProposalsPerHeader)
      break;
    auto *phi = dyn_cast<PHINode>(input.second);
    if (!phi || phi->getParent() != header || !phi->getType()->isIntegerTy() ||
        count.guards + 2 > MaxProposalsPerHeader)
      continue;
    auto [condition, active] = updateArm(*phi, loop, dt);
    // A threshold suggests a change of phase. Equality tests such as
    // masked low bits often alternate, making the entry value unsuitable.
    auto *threshold = dyn_cast_or_null<ICmpInst>(condition);
    if (!threshold || threshold->isEquality())
      continue;
    auto claim = expr;
    claim.guard = condition;
    claim.guardValue = active;
    if (!registerExpression(condition, header, claim))
      continue;
    WitnessExpression kept;
    kept.guard = condition;
    kept.guardValue = !active;
    kept.headerInputs = claim.headerInputs;
    kept.headerInstructions = claim.headerInstructions;
    propose(std::move(claim));
    auto *start = dyn_cast<ConstantInt>(phi->getIncomingValueForBlock(loop.getLoopPreheader()));
    if (!start)
      continue;
    // An unattached leaf avoids changing the register's LLVM use list.
    auto storage = std::make_shared<ProposalInstructions>();
    auto leaf = std::make_shared<Argument>(phi->getType());
    kept.inputs.emplace_back(leaf.get(), phi);
    kept.result = new ICmpInst(ICmpInst::ICMP_EQ, leaf.get(), start);
    kept.instructions.push_back(cast<Instruction>(kept.result));
    storage->values = kept.instructions;
    storage->inputs.push_back(std::move(leaf));
    kept.ownedInstructions = std::move(storage);
    kept.origin = "inactive register";
    propose(std::move(kept));
  }
}

// A comparison can expose a useful projection even when the program only
// tests it intermittently. Try equality at every header and under each
// enclosing state test. Dominance selects proposals, never assumptions.
static void registerEqualities(Loop &loop, DominatorTree &dt, std::vector<Candidate> &out) {
  auto *header = loop.getHeader();
  unsigned count = 0;
  for (auto *block : loop.blocks()) {
    for (auto &inst : *block) {
      auto *cmp = dyn_cast<ICmpInst>(&inst);
      if (!cmp || !cmp->isEquality())
        continue;
      WitnessExpression expr;
      expr.result = cmp;
      expr.negate = cmp->getPredicate() == ICmpInst::ICMP_NE;
      if (!registerExpression(cmp, header, expr) || expr.headerInputs.size() != 2 ||
          expr.headerInputs[0]->getType() == expr.headerInputs[1]->getType())
        continue;
      auto propose = [&](WitnessExpression claim) {
        Candidate c{header, {}, {}};
        c.witness = std::make_shared<WitnessExpression>(std::move(claim));
        out.push_back(std::move(c));
        ++count;
      };
      propose(expr);
      if (count == MaxProposalsPerHeader)
        return;
      for (auto *n = dt.getNode(block); n && n->getBlock() != header;) {
        n = n->getIDom();
        if (!n)
          break;
        auto *br = dyn_cast<CondBrInst>(n->getBlock()->getTerminator());
        if (!br)
          continue;
        bool yes = dt.dominates(br->getSuccessor(0), block);
        bool no = dt.dominates(br->getSuccessor(1), block);
        if (yes == no)
          continue;
        auto guarded = expr;
        guarded.guard = br->getCondition();
        guarded.guardValue = yes;
        if (!registerExpression(guarded.guard, header, guarded))
          continue;
        propose(std::move(guarded));
        if (count == MaxProposalsPerHeader)
          return;
      }
    }
  }
}

// An assertion on a value leaving a loop sometimes holds at every visit.
// Recover the individual comparisons forced by a successful check, including
// the short-circuit form in which a failing arm supplies zero to a join.
// These are proposals only. Entry and preservation must establish each one.
static void postLoopComparisons(Function &f, LoopInfo &loops, DominatorTree &dt,
                                ElementGoals &goals, Goals &comparisons,
                                std::vector<Candidate> &out) {
  if (loops.empty())
    return;
  DenseMap<BasicBlock *, PostCounts> counts;
  SmallPtrSet<Value *, 16> proposed;
  std::optional<ComponentRecurrences> components;
  DenseMap<const Value *, SmallVector<const Value *, 2>> copies;
  SmallVector<std::pair<Value *, bool>> work;
  auto avoid = [&](BasicBlock *from, BasicBlock *to) {
    if (auto *br = dyn_cast<CondBrInst>(from->getTerminator()))
      if (br->getSuccessor(0) != br->getSuccessor(1))
        work.emplace_back(br->getCondition(), br->getSuccessor(1) == to);
  };
  for (auto &i : instructions(f)) {
    if (auto *w = dyn_cast<StoreInst>(&i))
      if (auto *r = dyn_cast<LoadInst>(w->getValueOperand()))
        copies[getUnderlyingObject(w->getPointerOperand())].push_back(
            getUnderlyingObject(r->getPointerOperand()));
    auto *call = dyn_cast<CallBase>(&i);
    if (!call || !call->getCalledFunction())
      continue;
    auto name = call->getCalledFunction()->getName();
    if (name == "__VERIFIER_assert" && call->arg_size() == 1)
      work.emplace_back(call->getArgOperand(0), true);
    if (ir::reportsError(name, call->arg_size()))
      for (auto *pred : predecessors(i.getParent()))
        avoid(pred, i.getParent());
  }
  SmallPtrSet<Value *, 16> seen[2];
  while (!work.empty()) {
    auto [v, truth] = work.pop_back_val();
    auto *i = dyn_cast<Instruction>(v);
    if (!i || !i->getType()->isIntegerTy() || !seen[truth].insert(v).second)
      continue;
    if (isa<ZExtInst, SExtInst>(i)) {
      work.emplace_back(i->getOperand(0), truth);
      continue;
    }
    if (auto *phi = dyn_cast<PHINode>(i)) {
      if (loops.isLoopHeader(phi->getParent()))
        continue;
      for (unsigned n = 0; n < phi->getNumIncomingValues(); ++n) {
        auto *arg = phi->getIncomingValue(n);
        if (auto *c = dyn_cast<ConstantInt>(arg)) {
          if (c->isZero() == truth)
            avoid(phi->getIncomingBlock(n), phi->getParent());
        } else
          work.emplace_back(arg, truth);
      }
      continue;
    }
    if (i->getType()->isIntegerTy(1) &&
        i->getOpcode() == (truth ? Instruction::And : Instruction::Or)) {
      for (Value *arg : i->operands())
        work.emplace_back(arg, truth);
      continue;
    }
    if (auto *cmp = dyn_cast<ICmpInst>(i)) {
      observeElement(*cmp, truth, goals);
      comparisons.push_back({cmp, truth});
    }
    if (auto *cmp = dyn_cast<CmpInst>(i)) {
      postHeaderExpression(*cmp, truth, loops, dt, out, counts);
      for (Value *arg : cmp->operands())
        if (proposed.insert(arg).second)
          expressionRecurrence(arg, loops, dt, components, out, counts);
    }
  }

  // A copied array may be the only one the consumer observes. Propagate
  // the proposal, never a proved fact. Each writer has its own obligations.
  SmallVector<const Value *> pending;
  for (auto &item : goals)
    pending.push_back(item.first);
  while (!pending.empty()) {
    auto *dst = pending.pop_back_val();
    auto found = copies.find(dst);
    if (found == copies.end())
      continue;
    auto goal = goals.lookup(dst);
    for (auto *src : found->second)
      if (goals.try_emplace(src, goal).second)
        pending.push_back(src);
  }
}

std::vector<Candidate> reachableCandidates(Function &entry, bool additionalRecurrences,
                                           bool quotientProducts,
                                           CandidateCallOptions calls) {
  std::vector<Candidate> out =
      additionalRecurrences ? std::vector<Candidate>{} : intervalCandidates(entry, calls);
  // Relational templates can require several refutation queries. Existing
  // scalar/recurrence claims often prove the loop without them, so use the
  // ordinary inconclusive-step retry rather than making eager obligations.
  if (additionalRecurrences) {
    bool forgotGlobals = false;
    auto scalar = intervalCandidates(entry, calls, &forgotGlobals);
    for (auto &c : globalCellCandidates(entry, scalar))
      out.push_back(std::move(c));
    // Optimistically preserving a cell through opaque calls gives a unary
    // proposal, not evidence that it correlates with every bounded cell.
    if (forgotGlobals) {
      calls.proposePreserved = true;
      for (const auto &c : intervalCandidates(entry, calls))
        if (c.terms.size() == 1 && isa<GlobalVariable>(c.terms.front().first) &&
            !is_contained(scalar, c))
          out.push_back(c);
    }
  }
  // A counting loop's phi reaches the object's size on its last test, so the
  // size bound would be wrong there and cost a restart; the intervals bound
  // such a phi already. Only a phi they leave unbounded gets a size bound.
  SmallPtrSet<const Value *, 16> bounded;
  for (const Candidate &c : out)
    if (c.terms.size() == 1)
      bounded.insert(c.terms.front().first);
  Andersen graph(entry);
  SmallPtrSet<Function *, 16> seen;
  SmallVector<Function *, 16> work{&entry};
  while (!work.empty()) {
    Function *f = work.pop_back_val();
    if (f->isDeclaration() || !seen.insert(f).second)
      continue;
    if (!additionalRecurrences) {
      DominatorTree dt(*f);
      LoopInfo loops(dt);
      for (Loop *loop : loops) predicateCounts(loops, *loop, out);
      // A checked finite pointer set can keep the first symbolic load
      // from expanding into a read at an arbitrary byte of every object.
      SmallVector<const StoreInst *, 4> stores, initializers;
      bool pointerPhi = false, indirectWrite = false;
      for (auto &i : instructions(*f)) {
        pointerPhi |= isa<PHINode>(i) && i.getType()->isPointerTy();
        auto *s = dyn_cast<StoreInst>(&i);
        if (!s)
          continue;
        // Keep function order. Dominance still depends on the selected header.
        if (s->isSimple() && !s->getPointerAddressSpace() &&
            isa<Constant>(s->getPointerOperand()) &&
            isa<GlobalVariable, ConstantPointerNull, SelectInst>(s->getValueOperand()) &&
            s->getValueOperand()->getType()->isPointerTy() &&
            !s->getValueOperand()->getType()->getPointerAddressSpace())
          initializers.push_back(s);
        indirectWrite |= isa<LoadInst>(getUnderlyingObject(s->getPointerOperand()));
        if (s->isSimple() && !s->getPointerAddressSpace() &&
            !isa<Constant>(s->getPointerOperand()) && isa<GlobalVariable>(s->getValueOperand()) &&
            !s->getValueOperand()->getType()->getPointerAddressSpace())
          stores.push_back(s);
      }
      if (pointerPhi)
        for (Loop *loop : loops)
          pointerSets(*loop, dt, graph, initializers, out);
      if (indirectWrite)
        for (Loop *loop : loops.getLoopsInPreorder())
          storedObjects(*loop, dt, graph, stores, out);
      if (quotientProducts)
        quotientProductCandidates(*f, out);
    } else {
      // A property inside the nest may fail in the abstract step before it
      // reaches an inner cut. Propose the enclosing counter comparisons at
      // their own header, where entry and preservation can check them.
      DominatorTree dt(*f);
      LoopInfo loops(dt);
      ElementGoals goals;
      Goals comparisons;
      if (calls.unreachCall)
        postLoopComparisons(*f, loops, dt, goals, comparisons, out);
      std::optional<ComponentRecurrences> recurrences;
      if (!comparisons.empty())
        recurrences.emplace(*f, dt, loops);
      for (Loop *loop : loops.getLoopsInPreorder())
        if (!loop->getSubLoops().empty())
          for (auto &c : comparisonRanges(*loop, true))
            out.push_back(std::move(c));
      for (Loop *loop : loops.getLoopsInPreorder()) {
        registerEqualities(*loop, dt, out);
        registerUpdateEqualities(*loop, out);
        unsignedGuardBounds(*loop, loops, out);
        sequentialRanges(*loop, loops, dt, out);
      }
      for (Loop *loop : loops) {
        stackCells(*loop, dt, out);
        writtenPrefix(*loop, goals, out);
        if (!comparisons.empty())
          readPrefix(*loop, comparisons, dt, recurrences->se, out);
      }
    }
    for (auto &c : recurrenceCandidates(*f, additionalRecurrences, &graph))
      out.push_back(std::move(c));
    if (!additionalRecurrences)
      for (auto &c : sizeCandidates(*f))
        if (!bounded.contains(c.terms.front().first))
          out.push_back(std::move(c));
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i))
        if (Function *callee = ir::calledFunction(*call))
          work.push_back(callee);
  }
  // Producers can propose the same claim; the step would check it twice. They
  // can also write it in two forms, with a constant start kept as a term or
  // folded into the allowed values. So compare candidates with constant terms of
  // the sum's width folded into the allowed values (exact under wrapping, but
  // not under a remainder) and the terms sorted. The first form proposed stays.
  ModuleSlotTracker slots(entry.getParent(), false);
  auto normal = [&](Candidate c) {
    unsigned w = c.allowed.empty() ? 1 : c.allowed.front().getBitWidth();
    if (!c.modulus &&
        all_of(c.allowed, [&](const ConstantRange &r) { return r.getBitWidth() == w; })) {
      APInt offset(w, 0);
      erase_if(c.terms, [&](const auto &term) {
        auto *constant = dyn_cast<ConstantInt>(term.first);
        if (!constant || constant->getBitWidth() != w || term.second.getBitWidth() != w)
          return false;
        offset += term.second * constant->getValue();
        return true;
      });
      for (ConstantRange &r : c.allowed)
        r = r.subtract(offset);
    }
    stable_sort(c.terms, [](const auto &l, const auto &r) { return l.first < r.first; });
    return c.describe(slots);
  };
  std::set<std::pair<const BasicBlock *, std::string>> unique;
  erase_if(out, [&](const Candidate &c) { return !unique.emplace(c.header, normal(c)).second; });
  return out;
}

} // namespace vereda::analysis
