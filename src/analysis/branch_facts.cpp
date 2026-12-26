#include "analysis/branch_facts.h"
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {

BranchFacts::BranchFacts(const BasicBlock &header) : header(&header) {
  auto &f = const_cast<Function &>(*header.getParent());
  DominatorTree dt(f);
  if (!dt.isReachableFromEntry(&header))
    return;
  for (auto *n = dt.getNode(&header)->getIDom(); n; n = n->getIDom())
    above.insert(n->getBlock());
  for (const PHINode &phi : header.phis())
    if (phi.getType()->isIntegerTy()) {
      copy(const_cast<PHINode *>(&phi));
      for (Value *v : phi.incoming_values())
        if (isa<Argument>(v) || (isa<Instruction>(v) && above.contains(cast<Instruction>(v)->getParent())))
          copy(v);
      terms.insert(&phi);
      for (auto [v, from] : zip(phi.incoming_values(), phi.blocks()))
        if (!dt.dominates(&header, from) && leaves.contains(v))
          terms.insert(v);
    }
  sides.emplace_back();
  SetVector<Value *> guards, tests;
  auto add = [&](CmpInst::Predicate p, Value *a, Value *b) {
    if (carried.contains(a) || carried.contains(b))
      tests.insert(emit(new ICmpInst(p, a, b)));
  };
  for (Instruction &i : llvm::instructions(f)) {
    if (!dt.isReachableFromEntry(i.getParent()))
      continue;
    Value *condition = nullptr;
    if (auto *br = dyn_cast<CondBrInst>(&i))
      condition = br->getCondition();
    else if (auto *sel = dyn_cast<SelectInst>(&i); sel && !sel->getCondition()->getType()->isVectorTy())
      condition = sel->getCondition();
    if (condition)
      if (Value *guard = copy(condition); guard && !isa<Constant>(guard))
        guards.insert(guard);
    auto *cmp = dyn_cast<ICmpInst>(&i);
    if (!cmp)
      continue;
    Value *a = copy(cmp->getOperand(0)), *b = copy(cmp->getOperand(1));
    if (!a || !b)
      continue;
    add(ICmpInst::ICMP_EQ, a, b);
    add(ICmpInst::ICMP_NE, a, b);
    for (bool sign : {false, true}) {
      if (!cmp->isEquality() && cmp->isSigned() != sign)
        continue;
      for (auto p : {ICmpInst::ICMP_ULT, ICmpInst::ICMP_UGT, ICmpInst::ICMP_ULE, ICmpInst::ICMP_UGE})
        add(sign ? ICmpInst::getSignedPredicate(p) : p, a, b);
    }
  }
  for (Value *test : tests)
    facts.push_back({test});
  for (Value *guard : guards)
    for (bool truth : {true, false})
      sides.push_back({guard, truth});
  for (auto &[v, leaf] : leaves)
    width = std::max(width, v->getType()->getIntegerBitWidth());
}

// Number equal expressions once.
Value *BranchFacts::emit(Instruction *inst) {
  std::vector<Value *> operands(inst->op_begin(), inst->op_end());
  auto *cmp = dyn_cast<ICmpInst>(inst);
  auto [it, fresh] = numbered.try_emplace(
      {inst->getOpcode(), cmp ? cmp->getPredicate() : 0, inst->getType(), operands}, inst);
  if (!fresh) {
    if (auto *known = cast<Instruction>(it->second); !known->hasName())
      known->setName(inst->getName());
    inst->deleteValue();
    return it->second;
  }
  storage->values.push_back(inst);
  if (any_of(operands, [&](Value *v) { return carried.contains(v); }))
    carried.insert(inst);
  return inst;
}

// Rebuild root over leaves, or null if some part cannot be computed at the
// header: a memory read, an input, a merge or an operation that may be
// undefined or poison.
Value *BranchFacts::copy(Value *root) {
  SmallVector<std::pair<Value *, bool>> work{{root, false}};
  while (!work.empty()) {
    auto [v, ready] = work.pop_back_val();
    if (!ready && !copies.try_emplace(v, nullptr).second)
      continue;
    if (!v->getType()->isIntegerTy())
      continue;
    if (isa<ConstantInt>(v)) {
      copies[v] = v;
      continue;
    }
    auto *i = dyn_cast<Instruction>(v);
    auto *phi = dyn_cast<PHINode>(v);
    bool atHeader = phi && phi->getParent() == header;
    if (isa<Argument>(v) || atHeader || (i && above.contains(i->getParent()))) {
      storage->inputs.push_back(std::make_shared<Argument>(v->getType(), v->getName()));
      auto *leaf = storage->inputs.back().get();
      if (atHeader)
        carried.insert(leaf);
      leaves.insert({v, leaf});
      copies[v] = leaf;
      continue;
    }
    if (!i || (phi ? phi->getNumIncomingValues() != 1
                   : !isa<BinaryOperator, CastInst, ICmpInst, SelectInst, FreezeInst>(i) ||
                         !isSafeToSpeculativelyExecute(i) ||
                         canCreateUndefOrPoison(cast<Operator>(i), /*ConsiderFlagsAndMetadata=*/false)))
      continue;
    if (!ready) {
      work.emplace_back(v, true);
      for (Value *op : i->operands())
        work.emplace_back(op, false);
      continue;
    }
    SmallVector<Value *, 3> operands;
    for (Value *op : i->operands())
      operands.push_back(copies.lookup(op));
    if (is_contained(operands, nullptr))
      continue;
    if (phi || isa<FreezeInst>(i)) {
      copies[v] = operands[0];
      continue;
    }
    auto *clone = i->clone();
    clone->dropPoisonGeneratingAnnotations();
    clone->setDebugLoc({});
    for (auto [n, op] : enumerate(operands))
      clone->setOperand(n, op);
    clone->setName(v->getName());
    copies[v] = emit(clone);
  }
  return copies.lookup(root);
}

// Rewrite the equations of a side with the smallest numbers these two steps
// reach. Neither changes the solutions. An equation can be scaled by an
// odd number: 3x = y can come out as x = K * y with K the inverse of 3.
// Euclid's algorithm on a coefficient and the modulus lists the multiples that
// make it small. And a multiple of another equation can be taken off: with
// 2^31 * x = 0, y = (2^31 + 1) * x is y = x. The constant counts too: from one
// run that started with n = 1234 and has x = 1235, x = n + 1 is left, not the
// value of an input.
void BranchFacts::reduce(std::vector<Row> &rows) {
  // A common power of two is not counted: 2^31 * x = 0 is x = 0 modulo 2.
  auto size = [&](const Row &row) {
    unsigned bits = width - commonShift(row);
    APInt sum = row.constant.lshr(width - bits).trunc(bits).abs().zext(2 * width);
    for (const APInt &k : row.coefficients)
      sum += k.lshr(width - bits).trunc(bits).abs().zext(2 * width);
    return sum;
  };
  auto replace = [&](Row &row, Row other) {
    if (!size(other).ult(size(row)))
      return false;
    row = std::move(other);
    row.claim = nullptr;
    return true;
  };
  auto scaled = [&](Row &row) {
    for (const APInt &k : row.coefficients) {
      // Invariant: factor * k == rest modulo 2^width.
      APInt before(width + 1, 0), rest = k.zext(width + 1);
      before.setBit(width);
      APInt last(width, 0), factor(width, 1);
      while (!rest.isZero()) {
        if (factor[0]) {
          Row other = row;
          for (APInt &c : other.coefficients)
            c *= factor;
          other.constant *= factor;
          if (replace(row, std::move(other)))
            return true;
        }
        APInt quotient = before.udiv(rest);
        before -= quotient * rest;
        last -= quotient.trunc(width) * factor;
        std::swap(before, rest);
        std::swap(last, factor);
      }
    }
    return false;
  };
  auto combined = [&](Row &row, const Row &by) {
    auto columns = zip(concat<const APInt>(row.coefficients, ArrayRef(row.constant)),
                       concat<const APInt>(by.coefficients, ArrayRef(by.constant)));
    for (auto [k, d] : columns) {
      if (k.isZero() || d.isZero())
        continue;
      APInt quotient = APIntOps::RoundingSDiv(k.sext(width + 1), d.sext(width + 1),
                                              APInt::Rounding::DOWN).trunc(width);
      for (const APInt &q : {quotient, quotient + 1}) {
        Row other = row;
        for (auto [c, e] : zip(other.coefficients, by.coefficients))
          c -= q * e;
        other.constant -= q * by.constant;
        if (replace(row, std::move(other)))
          return true;
      }
    }
    return false;
  };
  for (bool smaller = true; std::exchange(smaller, false);)
    for (Row &row : rows) {
      while (scaled(row))
        smaller = true;
      for (const Row &by : rows)
        if (&by != &row)
          while (combined(row, by))
            smaller = true;
    }
}

unsigned BranchFacts::commonShift(const Row &row) const {
  unsigned shift = width;
  for (const APInt &k : row.coefficients)
    shift = std::min(shift, k.countr_zero());
  return shift;
}

// Divide by the common power of two: 2^31 * x == 0 modulo 2^32 is a claim on
// the low bit of x.
std::shared_ptr<const Candidate> BranchFacts::equation(const Row &row) const {
  unsigned shift = commonShift(row);
  APInt constant = row.constant.lshr(shift);
  Candidate c{header, {}, {ConstantRange(constant)}};
  if (shift)
    c.modulus = APInt::getOneBitSet(width, width - shift);
  for (auto [v, k] : zip(terms, row.coefficients))
    if (!k.isZero()) {
      c.terms.emplace_back(v, k.ashr(shift));
      c.zeroExtendTerms |= !v->getType()->isIntegerTy(width);
    }
  return std::make_shared<Candidate>(std::move(c));
}

BranchFacts::State BranchFacts::evaluate(const CandidateValues &state) const {
  State at;
  at.inputs = state;
  for (auto &[v, leaf] : leaves)
    if (auto it = state.find(v); it != state.end())
      at.values[leaf] = ConstantInt::get(v->getContext(), it->second);
  const auto &dl = header->getDataLayout();
  for (Instruction *i : storage->values) {
    SmallVector<Constant *, 3> operands;
    for (Value *op : i->operands())
      operands.push_back(isa<Constant>(op) ? cast<Constant>(op) : at.values.lookup(op));
    if (is_contained(operands, nullptr))
      continue;
    auto *cmp = dyn_cast<ICmpInst>(i);
    Constant *value = cmp ? ConstantFoldCompareInstOperands(cmp->getPredicate(), operands[0],
                                                            operands[1], dl)
                          : ConstantFoldInstOperands(i, operands, dl);
    if (isa_and_nonnull<ConstantInt>(value))
      at.values[i] = value;
  }
  return at;
}

bool BranchFacts::refuted(const Fact &fact, const State &at) const {
  if (fact.linear)
    return refutedByValues(*fact.linear, at.inputs);
  auto *result = isa<Constant>(fact.test) ? cast<Constant>(fact.test) : at.values.lookup(fact.test);
  return result && result->isNullValue();
}

APInt BranchFacts::residual(const Row &row, const State &at) const {
  APInt sum = -row.constant;
  for (auto [v, k] : zip(terms, row.coefficients))
    if (!k.isZero())
      sum += k * at.inputs.at(v).zext(width);
  return sum;
}

// Weaken side's facts just enough to hold at a new state.
bool BranchFacts::weaken(Side &side, const State &at) {
  bool changed = !side.reached;
  if (!side.reached) {
    side.reached = true;
    side.facts.resize(facts.size(), true);
    for (auto [n, v] : enumerate(terms)) {
      Row row{std::vector<APInt>(terms.size(), APInt(width, 0)), at.inputs.at(v).zext(width)};
      row.coefficients[n] = APInt(width, 1);
      side.rows.push_back(std::move(row));
    }
  }
  for (unsigned n : side.facts.set_bits())
    if (refuted(facts[n], at)) {
      side.facts.reset(n);
      changed = true;
    }
  // Of the equations the state breaks, the one whose residual has the fewest
  // factors of two repairs the others, as its residual divides theirs. Scaled
  // until its own residual vanishes, it keeps what is still true of it.
  std::vector<std::pair<Row *, APInt>> broken;
  for (Row &row : side.rows)
    if (APInt r = residual(row, at); !r.isZero())
      broken.emplace_back(&row, r);
  if (broken.empty())
    return changed;
  auto weight = [](const auto &b) {
    return std::pair(b.second.countr_zero(),
                     count_if(b.first->coefficients, [](const APInt &k) { return !k.isZero(); }));
  };
  auto &[pivot, r] = *llvm::min_element(
      broken, [&](const auto &a, const auto &b) { return weight(a) < weight(b); });
  unsigned zeros = r.countr_zero();
  APInt inverse = r.lshr(zeros).multiplicativeInverse();
  auto scale = [](Row &row, const APInt &k) {
    for (APInt &c : row.coefficients)
      c *= k;
    row.constant *= k;
  };
  for (auto &[row, other] : broken) {
    if (row == pivot)
      continue;
    APInt factor = other.lshr(zeros) * inverse;
    for (auto [c, p] : zip(row->coefficients, pivot->coefficients))
      c -= factor * p;
    row->constant -= factor * pivot->constant;
    row->claim = nullptr;
  }
  scale(*pivot, APInt::getOneBitSet(width + 1, width - zeros).trunc(width));
  pivot->claim = nullptr;
  erase_if(side.rows, [](const Row &row) {
    return all_of(row.coefficients, [](const APInt &k) { return k.isZero(); });
  });
  reduce(side.rows);
  return true;
}

std::shared_ptr<WitnessExpression> BranchFacts::expression(Value *result) const {
  auto expression = std::make_shared<WitnessExpression>();
  expression->ownedInstructions = storage;
  expression->result = result;
  DenseSet<const Value *> used{result};
  for (Instruction *i : reverse(storage->values))
    if (used.contains(i)) {
      expression->instructions.push_back(i);
      used.insert(i->op_begin(), i->op_end());
    }
  std::reverse(expression->instructions.begin(), expression->instructions.end());
  for (auto &[v, leaf] : leaves)
    if (used.contains(leaf))
      expression->inputs.emplace_back(leaf, v);
  raw_string_ostream os(expression->origin);
  if (auto *cmp = dyn_cast<ICmpInst>(result))
    os << cmp->getOperand(0)->getNameOrAsOperand() << " " << cmp->getPredicate() << " "
       << cmp->getOperand(1)->getNameOrAsOperand();
  else
    os << result->getNameOrAsOperand();
  return expression;
}

Candidate BranchFacts::candidate(const Claim &claim) const {
  Candidate c{header, {}, {}};
  if (claim.fact.linear) {
    c = *claim.fact.linear;
    c.id = nextCandidateId();
  } else
    c.witness = expression(claim.fact.test);
  if (claim.guard) {
    auto condition = expression(claim.guard);
    condition->negate = !claim.truth;
    c.condition = std::move(condition);
  }
  return c;
}

void BranchFacts::add(ArrayRef<Candidate> known) {
  for (const Candidate &c : known)
    if (c.header == header && !c.allowed.empty() && !c.ifSignedLE && !c.condition &&
        c.memoryTerms.empty() && all_of(c.terms, [&](const auto &term) {
          return isa<ConstantInt>(term.first) || leaves.contains(term.first);
        }))
      facts.push_back({nullptr, std::make_shared<Candidate>(c)});
}

bool BranchFacts::exclude(const CandidateValues &state) {
  if (carried.empty() || any_of(leaves, [&](const auto &input) { return !state.contains(input.first); }))
    return false;
  State at = evaluate(state);
  auto claim = [&](const Side &side, const Fact &fact) {
    if (any_of(chosen, [&](const Claim &c) {
          return c.guard == side.guard && c.truth == side.truth && c.fact.test == fact.test &&
                 c.fact.linear == fact.linear;
        }))
      return false;
    chosen.push_back({side.guard, side.truth, fact});
    return true;
  };
  for (Side &side : sides) {
    auto *guard = side.guard ? at.values.lookup(side.guard) : nullptr;
    if (side.guard && (!guard || guard->isOneValue() != side.truth))
      continue;
    if (!side.reached && claim(side, {ConstantInt::getFalse(header->getContext())}))
      return true;
    for (Row &row : side.rows)
      // An equation between fixed values says nothing about the loop.
      if (!residual(row, at).isZero() && any_of(zip(terms, row.coefficients), [&](const auto &term) {
            return isa<PHINode>(std::get<0>(term)) &&
                   cast<PHINode>(std::get<0>(term))->getParent() == header &&
                   !std::get<1>(term).isZero();
          })) {
        if (!row.claim)
          row.claim = equation(row);
        if (claim(side, {nullptr, row.claim}))
          return true;
      }
    for (unsigned n : side.facts.set_bits())
      if (refuted(facts[n], at) && claim(side, facts[n]))
        return true;
  }
  return false;
}

bool BranchFacts::kept(const Claim &claim) const {
  auto &side = *find_if(sides, [&](const Side &side) {
    return side.guard == claim.guard && side.truth == claim.truth;
  });
  if (!side.reached)
    return true;
  return any_of(side.rows, [&](const Row &row) {
           return row.claim && row.claim == claim.fact.linear;
         }) ||
         any_of(side.facts.set_bits(), [&](unsigned n) {
           return facts[n].test == claim.fact.test && facts[n].linear == claim.fact.linear;
         });
}

bool BranchFacts::admit(const CandidateValues &state) {
  if (any_of(leaves, [&](const auto &input) { return !state.contains(input.first); }))
    return false;
  State at = evaluate(state);
  bool changed = false;
  for (Side &side : sides) {
    auto *guard = side.guard ? at.values.lookup(side.guard) : nullptr;
    if (side.guard && !guard)
      return false;
    if (!side.guard || guard->isOneValue() == side.truth)
      changed |= weaken(side, at);
  }
  erase_if(chosen, [&](const Claim &claim) { return !kept(claim); });
  return changed;
}

std::vector<BranchFacts::Claim> BranchFacts::standing() {
  std::vector<Claim> out;
  for (Side &side : sides) {
    if (!side.reached) {
      out.push_back({side.guard, side.truth, {ConstantInt::getFalse(header->getContext())}});
      continue;
    }
    for (Row &row : side.rows) {
      if (!row.claim)
        row.claim = equation(row);
      out.push_back({side.guard, side.truth, {nullptr, row.claim}});
    }
    // What holds everywhere is no news on a side.
    for (unsigned n : side.facts.set_bits())
      if (!side.guard || !sides.front().facts.test(n))
        out.push_back({side.guard, side.truth, facts[n]});
  }
  return out;
}

std::vector<Candidate> BranchFacts::candidates() const {
  std::vector<Candidate> out;
  for (const Claim &claim : chosen)
    out.push_back(candidate(claim));
  return out;
}

} // namespace vereda::analysis
