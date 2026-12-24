#include "analysis/intervals.h"
#include "analysis/numerical.h"
#include "ir/callee.h"
#include "util/assert.h"
#include "util/persistent_array.h"
#include <climits>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/SCCIterator.h>
#include <llvm/ADT/SmallBitVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PatternMatch.h>
#include <memory>
#include <optional>

using namespace llvm;
using namespace llvm::PatternMatch;

namespace vereda::analysis {
namespace {

// Persistent map over tracked scalar globals (indexed by Program::globals).
// States share unchanged subtrees across blocks, so copies are O(1) and joins,
// widenings, narrowings and equality checks touch only changed globals.
using GlobalMap = util::PersistentArray<ConstantRange>;

// Ranges valid where a block starts or ends: tracked scalar globals in a
// persistent tree, plus local values narrowed by path conditions (and, in a
// function's return state, the function key for an integer return value).
// A local value without an entry has the range it was defined with.
struct Env {
  GlobalMap globals;
  DenseMap<const Value *, ConstantRange> locals;

  Env() = default;
  bool operator==(const Env &o) const { return globals == o.globals && locals == o.locals; }
};

// Values the function compares with, and their neighbours, by the call
// inlined code came from (null for the function's own) and width, in signed
// order: a widened bound stops at the next one. A loop inlined at many calls
// thus widens with its own copy's constants, as in the callee, instead of
// climbing through every copy's one pass at a time.
using Thresholds = DenseMap<std::pair<const DILocation *, unsigned>, std::vector<APInt>>;

const DILocation *inlinedAt(const Instruction &i) {
  return i.getDebugLoc() ? i.getDebugLoc()->getInlinedAt() : nullptr;
}

// Moves a bound that grew to the next threshold, or else to its signed
// extreme, so that a header's ranges change only a few times. The result
// contains both ranges. The thresholds are those of the code inlined at at
// (or the function's own) of that width, and cell's, both sorted.
ConstantRange widen(const ConstantRange &old, const ConstantRange &now, const Thresholds &marks,
                    const DILocation *at, ArrayRef<APInt> cell) {
  ArrayRef<APInt> sorted;
  if (auto it = marks.find({at, old.getBitWidth()}); it != marks.end())
    sorted = it->second;
  ArrayRef<APInt> sets[2] = {sorted, cell};
  return numerical::joinOrWiden(old, now, numerical::WidenPolicy::SignedThresholds, sets);
}

// The constants an instruction compares or switches with.
SmallVector<const APInt *, 4> compared(const User *u) {
  SmallVector<const APInt *, 4> cs;
  if (auto *cmp = dyn_cast<ICmpInst>(u))
    for (const Value *v : cmp->operands())
      if (auto *c = dyn_cast<ConstantInt>(v))
        cs.push_back(&c->getValue());
  if (auto *sw = dyn_cast<SwitchInst>(u))
    for (auto c : sw->cases())
      cs.push_back(&c.getCaseValue()->getValue());
  return cs;
}

void sortUnique(std::vector<APInt> &ts) {
  sort(ts, [](const APInt &a, const APInt &b) { return a.slt(b); });
  ts.erase(std::unique(ts.begin(), ts.end()), ts.end());
}

// Follow value alternatives through SSA merges, including cycles that
// retain the old state. A global has already passed the whole-cell audit
// below. Inspect stores across the module, including transition helpers.
// This is only a proposal. Entry and preservation still have to hold even
// if, for example, an external call can change the cell.
using Domain = SmallVector<ConstantRange, 1>;

Domain constantDomain(const Value &cell) {
  SmallVector<const Value *> work;
  auto *global = dyn_cast<GlobalVariable>(&cell);
  if (global) {
    if (!global->hasInitializer())
      return {};
    for (const User *u : global->users())
      if (auto *store = dyn_cast<StoreInst>(u))
        work.push_back(store->getValueOperand());
    if (work.empty())
      return {};
    work.push_back(global->getInitializer());
  } else {
    work.push_back(&cell);
  }

  SmallPtrSet<const Value *, 16> seen;
  std::vector<APInt> constants;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    if (auto *c = dyn_cast<ConstantInt>(v))
      constants.push_back(c->getValue());
    else if (auto *phi = dyn_cast<PHINode>(v)) {
      for (const Value *incoming : phi->incoming_values())
        work.push_back(incoming);
    } else if (auto *select = dyn_cast<SelectInst>(v)) {
      work.push_back(select->getTrueValue());
      work.push_back(select->getFalseValue());
    } else if (auto *load = dyn_cast<LoadInst>(v);
               !global || !load || load->getPointerOperand() != global)
      return {};
  }

  // Coalesce adjacent literals without filling holes between them.
  sortUnique(constants);
  Domain domain;
  for (const APInt &c : constants) {
    if (!domain.empty() && domain.back().getUpper() == c)
      domain.back() = ConstantRange::getNonEmpty(domain.back().getLower(), c + 1);
    else
      domain.emplace_back(c);
  }
  return domain;
}

// One input and one last result per function. Growing inputs are joined,
// then widened; summaries cover every call site that has reached the function.
struct FunctionState {
  Env input, returned;
  std::vector<Candidate> candidates;
  Thresholds thresholds;
  unsigned growths = 0;
  bool ready = false;
  bool initialized = false;
  bool returns = false;
};

class Program {
public:
  explicit Program(const Module &module, CandidateCallOptions calls = {}) : calls(calls) {
    // Only whole scalar cells whose addresses never escape are tracked.
    // Unsupported uses leave a cell permanently unknown.
    for (const GlobalVariable &g : module.globals()) {
      if (!g.getValueType()->isIntegerTy())
        continue;
      bool scalar = true;
      for (const User *u : g.users()) {
        if (auto *load = dyn_cast<LoadInst>(u)) {
          scalar &= load->getPointerOperand() == &g && load->getType() == g.getValueType() &&
                    load->isSimple();
        } else if (auto *store = dyn_cast<StoreInst>(u)) {
          scalar &= store->getPointerOperand() == &g &&
                    store->getValueOperand()->getType() == g.getValueType() && store->isSimple();
        } else {
          scalar = false;
        }
      }
      if (!scalar)
        continue;
      globalIndex[&g] = globals.size();
      globals.push_back(&g);
      domains.push_back(constantDomain(g));
      // The constants the program compares the cell with, and their
      // neighbours: the function that loops over a cell, or passes it on,
      // need not be the one that tests it.
      std::vector<APInt> &ts = cells[&g];
      for (const User *access : g.users())
        for (const User *u : access->users())
          for (const APInt *c : compared(u))
            for (APInt t : {*c - 1, *c, *c + 1})
              ts.push_back(t);
      sortUnique(ts);
    }
    fullGlobals = GlobalMap::build(globals.size(), [&](uint32_t i) {
      return ConstantRange::getFull(globals[i]->getValueType()->getIntegerBitWidth());
    });
  }

  // A stopped path contributes no globals to a return or backedge. Follow
  // ordinary defined callees even when noreturn, for candidates in their loops.
  bool stopsAt(const CallBase &call, const Function &callee) const {
    if (!isa<CallInst>(call)) // An invoke can still unwind.
      return false;
    StringRef name = callee.getName();
    if (calls.unreachCall && name == "reach_error")
      return true;
    if (!callee.isDeclaration())
      return false;
    return call.doesNotReturn() || name == "abort" || name == "exit" || name == "_Exit" ||
           (!calls.multiProperty && (name == "__VERIFIER_error" || isAssertFail(name, call.arg_size())));
  }

  std::optional<uint32_t> indexOf(const Value *v) const {
    auto *g = dyn_cast<GlobalVariable>(v);
    if (!g)
      return std::nullopt;
    auto it = globalIndex.find(g);
    if (it == globalIndex.end())
      return std::nullopt;
    return it->second;
  }

  ArrayRef<APInt> cell(const Value *v) const {
    auto it = cells.find(v);
    return it == cells.end() ? ArrayRef<APInt>() : ArrayRef<APInt>(it->second);
  }

  const FunctionState &analyse(const Function &f, Env seed);

  CandidateCallOptions calls;
  SmallPtrSet<const Function *, 16> active;
  bool forgotGlobals = false;
  bool recursive = false;
  bool changed = false;
  SmallVector<const GlobalVariable *, 4> globals;
  std::vector<Domain> domains;
  DenseMap<const GlobalVariable *, uint32_t> globalIndex;
  GlobalMap fullGlobals;
  DenseMap<const Value *, std::vector<APInt>> cells;
  DenseMap<const Function *, std::unique_ptr<FunctionState>> functions;
};

Thresholds thresholds(const Function &f) {
  Thresholds thresholds;
  for (const BasicBlock *b : ReversePostOrderTraversal<const Function *>(&f))
    for (const Instruction &i : *b)
      for (const APInt *c : compared(&i))
        for (APInt t : {*c - 1, *c, *c + 1})
          thresholds[{inlinedAt(i), c->getBitWidth()}].push_back(t);
  for (auto &[w, ts] : thresholds)
    sortUnique(ts);
  return thresholds;
}

class Intervals {
public:
  explicit Intervals(const Function &f, Env seed, Program &program,
                     const Thresholds &thresholds)
      : program(program), entry(&f.getEntryBlock()), thresholds(thresholds),
        globals(program.globals), initial(std::move(seed)) {
    for (const BasicBlock *b : ReversePostOrderTraversal<const Function *>(&f)) {
      position[b] = order.size();
      order.push_back(b);
    }
    // A block entered by a retreating edge heads a loop; every cycle has
    // one, so widening there ends the ascent.
    for (const BasicBlock *b : order)
      for (const BasicBlock *p : predecessors(b))
        if (auto it = position.find(p); it != position.end() && it->second >= position[b])
          headers.insert(b);
    // Strongly connected components come sinks first, so no path leads
    // from a block to one of a higher rank.
    unsigned n = 0;
    for (auto it = scc_begin(&f); !it.isAtEnd(); ++it, ++n)
      for (const BasicBlock *b : *it)
        rank[b] = n;
    revisit.resize(order.size(), true);
    while (pass(true))
      ;
    // Two descending passes recover bounds the widening lost, such as a
    // counter's exit test.
    pass(false);
    pass(false);
  }

  std::vector<Candidate> results() const {
    std::vector<Candidate> out;
    for (const BasicBlock *b : order) {
      if (!headers.contains(b))
        continue;
      auto propose = [&](const Value *v, const ConstantRange &r, const Domain &domain) {
        if (r.isEmptySet())
          return;
        APInt one(r.getBitWidth(), 1);
        if (!r.isFullSet())
          out.push_back({b, {{v, one}}, {r}});
        if (!domain.empty() && !any_of(domain, [&](const ConstantRange &part) {
              return part.contains(r);
            }))
          out.push_back({b, {{v, one}}, domain});
      };
      if (auto state = in.find(b); state != in.end())
        state->second.globals.forEach([&](uint32_t i, const ConstantRange &r) {
          propose(globals[i], r, program.domains[i]);
        });
      for (const PHINode &phi : b->phis())
        if (auto it = values.find(&phi); it != values.end())
          propose(&phi, it->second, constantDomain(phi));
    }
    return out;
  }

  bool canReturn() const {
    return any_of(order, [&](const BasicBlock *b) {
      return isa<ReturnInst>(b->getTerminator()) && out.contains(b);
    });
  }

  // Return blocks join both cells and an integer result. A function key
  // names the result only in this temporary return environment.
  Env returns() const {
    Env joined;
    // No reached return used to leave globals absent from the sparse map,
    // which reads as full. The first reached return replaces this fallback;
    // unioning it with full would discard all return-state precision.
    joined.globals = program.fullGlobals;
    bool first = true;
    const Function *fn = entry->getParent();
    for (const BasicBlock *b : order)
      if (auto *ret = dyn_cast<ReturnInst>(b->getTerminator()))
        if (auto it = out.find(b); it != out.end()) {
          if (first) {
            joined.globals = it->second.globals;
          } else {
            joined.globals = GlobalMap::combine(
                joined.globals, it->second.globals,
                [](uint32_t, const ConstantRange &a, const ConstantRange &b) {
                  return numerical::joinRange(a, b);
                });
          }
          if (const Value *v = ret->getReturnValue(); v && v->getType()->isIntegerTy()) {
            ConstantRange r = get(it->second, v);
            auto old = joined.locals.find(fn);
            joined.locals.insert_or_assign(
                fn, first || old == joined.locals.end() ? r : numerical::joinRange(old->second, r));
          }
          first = false;
        }
    return joined;
  }

private:
  Program &program;
  const BasicBlock *entry;
  std::vector<const BasicBlock *> order;
  DenseMap<const BasicBlock *, unsigned> position;
  SmallBitVector revisit;
  DenseSet<const BasicBlock *> headers;
  const Thresholds &thresholds;
  const SmallVector<const GlobalVariable *, 4> &globals;
  Env initial;
  // Each integer instruction's range as last computed, phis included.
  DenseMap<const Value *, ConstantRange> values;
  // Where a header starts and a block ends; a block without an end is not
  // reached. Only a header's start is read again, to widen or narrow it.
  DenseMap<const BasicBlock *, Env> in, out;
  DenseMap<const BasicBlock *, unsigned> rank;
  DenseMap<const Value *, unsigned> readRanks;
  DenseMap<const BasicBlock *, SmallVector<std::pair<const LoadInst *, uint32_t>, 2>>
      trailingLoads;

  // The lowest rank of a block that may read v's entry: its own (a load
  // narrows itself), its users', and, for the comparisons, casts and
  // boolean operators that assume() and the assume calls look through,
  // their users'.
  unsigned readRank(const Value *v) {
    if (auto it = readRanks.find(v); it != readRanks.end())
      return it->second;
    readRanks[v] = UINT_MAX;
    unsigned low = UINT_MAX;
    if (auto *i = dyn_cast<Instruction>(v))
      if (auto at = rank.find(i->getParent()); at != rank.end())
        low = at->second;
    for (const User *u : v->users()) {
      auto *i = dyn_cast<Instruction>(u);
      auto at = i ? rank.find(i->getParent()) : rank.end();
      if (at == rank.end())
        continue;
      low = std::min(low, at->second);
      if (isa<ICmpInst, ZExtInst>(i) ||
          (i->getType()->isIntegerTy(1) && isa<BinaryOperator, SelectInst>(i)))
        low = std::min(low, readRank(i));
    }
    return readRanks[v] = low;
  }

  // Drops the entries no block reachable from b reads: otherwise a function
  // of many loops in a row, as inlining several calls makes, carries every
  // exit test it narrowed to its end, and each block copies them all.
  void prune(Env &e, const BasicBlock *b) {
    unsigned at = rank.lookup(b);
    e.locals.remove_if([&](const auto &item) { return readRank(item.first) > at; });
  }

  ConstantRange get(const Env &e, const Value *v) const {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return ConstantRange(c->getValue());
    if (auto idx = program.indexOf(v))
      return e.globals.get(*idx);
    if (auto it = e.locals.find(v); it != e.locals.end())
      return it->second;
    if (auto it = values.find(v); it != values.end())
      return it->second;
    Type *type = isa<GlobalVariable>(v) ? cast<GlobalVariable>(v)->getValueType() : v->getType();
    return ConstantRange::getFull(type->getIntegerBitWidth());
  }

  static bool tracked(const Value *v) {
    return v->getType()->isIntegerTy() && isa<Instruction, Argument>(v);
  }

  // Narrows e to the paths where cond equals holds; false where no path
  // can take that value.
  bool assume(Env &e, const Value *cond, bool holds) {
    ConstantRange c = get(e, cond);
    if (const APInt *known = c.getSingleElement())
      return known->isOne() == holds;
    if (tracked(cond))
      e.locals.insert_or_assign(cond, ConstantRange(APInt(1, holds)));
    const Value *x, *y;
    if (match(cond, m_Not(m_Value(x))))
      return assume(e, x, !holds);
    if (holds ? match(cond, m_LogicalAnd(m_Value(x), m_Value(y)))
              : match(cond, m_LogicalOr(m_Value(x), m_Value(y))))
      return assume(e, x, holds) && assume(e, y, holds);
    auto *cmp = dyn_cast<ICmpInst>(cond);
    if (!cmp || !cmp->getOperand(0)->getType()->isIntegerTy())
      return true;
    CmpInst::Predicate pred = holds ? cmp->getPredicate() : cmp->getInversePredicate();
    const Value *a = cmp->getOperand(0), *b = cmp->getOperand(1);
    auto refined = numerical::refineICmp(pred, get(e, a), get(e, b));
    if (!refined.feasible)
      return false;
    if (tracked(a))
      e.locals.insert_or_assign(a, refined.lhs);
    if (tracked(b))
      e.locals.insert_or_assign(b, refined.rhs);
    return true;
  }

  // The state on the edge from p to b, or false if the edge cannot be taken.
  bool edge(const BasicBlock *p, const BasicBlock *b, Env &e) {
    auto it = out.find(p);
    if (it == out.end())
      return false;
    e = it->second;
    const Instruction *term = p->getTerminator();
    if (auto *br = dyn_cast<CondBrInst>(term); br && br->getSuccessor(0) != br->getSuccessor(1))
      if (!assume(e, br->getCondition(), br->getSuccessor(0) == b))
        return false;
    if (auto *sw = dyn_cast<SwitchInst>(term); sw && sw->getDefaultDest() != b) {
      const Value *v = sw->getCondition();
      ConstantRange cases = ConstantRange::getEmpty(v->getType()->getIntegerBitWidth());
      for (auto c : sw->cases())
        if (c.getCaseSuccessor() == b)
          cases = cases.unionWith(ConstantRange(c.getCaseValue()->getValue()));
      ConstantRange r = get(e, v).intersectWith(cases);
      if (r.isEmptySet())
        return false;
      if (tracked(v))
        e.locals.insert_or_assign(v, r);
    }
    // A branch's constraint on a load also constrains its cell if nothing
    // could have written memory since that load. Later blocks then reload
    // the narrowed range, as a counter's increment does after its exit test.
    auto [loads, fresh] = trailingLoads.try_emplace(p);
    if (fresh)
      for (const Instruction &i : reverse(*p)) {
        if (auto *load = dyn_cast<LoadInst>(&i))
          if (auto idx = program.indexOf(load->getPointerOperand()))
            loads->second.emplace_back(load, *idx);
        if (i.mayWriteToMemory())
          break;
      }
    // Keep the original intersection order even for wrapped ranges.
    for (auto [load, idx] : reverse(loads->second))
      e.globals.set(idx, e.globals.get(idx).intersectWith(get(e, load)));
    return true;
  }

  ConstantRange transfer(const Env &e, const Instruction &i) const {
    unsigned w = i.getType()->getIntegerBitWidth();
    auto integer = [](const Value *v) { return v->getType()->isIntegerTy(); };
    if (auto *load = dyn_cast<LoadInst>(&i))
      if (auto idx = program.indexOf(load->getPointerOperand()))
        return e.globals.get(*idx);
    if (auto *bo = dyn_cast<BinaryOperator>(&i))
      return numerical::evalBinary(bo->getOpcode(), get(e, bo->getOperand(0)),
                                   get(e, bo->getOperand(1)));
    if (auto *c = dyn_cast<CastInst>(&i); c && integer(c->getOperand(0)))
      return numerical::evalCast(c->getOpcode(), get(e, c->getOperand(0)), w);
    if (auto *cmp = dyn_cast<ICmpInst>(&i); cmp && integer(cmp->getOperand(0)))
      return numerical::evalICmp(cmp->getPredicate(), get(e, cmp->getOperand(0)),
                                 get(e, cmp->getOperand(1)));
    if (auto *s = dyn_cast<SelectInst>(&i); s && integer(s->getCondition()))
      return numerical::evalSelect(get(e, s->getCondition()), get(e, s->getTrueValue()),
                                   get(e, s->getFalseValue()));
    if (auto *fr = dyn_cast<FreezeInst>(&i); fr && !isa<UndefValue>(fr->getOperand(0)))
      return get(e, fr->getOperand(0));
    if (auto *ii = dyn_cast<IntrinsicInst>(&i);
        ii && ConstantRange::isIntrinsicSupported(ii->getIntrinsicID())) {
      SmallVector<ConstantRange, 2> ops;
      for (const Value *arg : ii->args()) {
        if (!integer(arg))
          return ConstantRange::getFull(w);
        ops.push_back(get(e, arg));
      }
      return ConstantRange::intrinsic(ii->getIntrinsicID(), ops);
    }
    return ConstantRange::getFull(w);
  }

  // At a header, the new range widens the last (ascending) or narrows it.
  ConstantRange update(const Value *v, const ConstantRange *old, const ConstantRange &now,
                       const BasicBlock *header, bool ascending) const {
    if (!header || !old)
      return now;
    return ascending ? widen(*old, now, thresholds, inlinedAt(*header->getTerminator()),
                             program.cell(v))
                     : numerical::narrowRange(*old, now);
  }

  bool set(const Value *v, const ConstantRange &r) {
    auto [it, fresh] = values.try_emplace(v, r);
    if (fresh)
      return true;
    if (it->second == r)
      return false;
    it->second = r;
    return true;
  }

  // One pass over the blocks in reverse post order; true if anything changed.
  bool pass(bool ascending) {
    bool changed = false;
    // Outside a header, all predecessor edges and SSA definitions that
    // feed this block precede it in reverse postorder. Reuse its transfer
    // until an earlier result changes, then recompute the whole suffix.
    // An SSA use can change without changing its predecessor's environment.
    // Always revisit headers (backedges and narrowing) and calls whose
    // shared summary may have grown at another call site.
    for (unsigned n = 0; n < order.size(); ++n) {
      if (!changed && !revisit.test(n))
        continue;
      const BasicBlock *b = order[n];
      bool header = headers.contains(b);
      revisit[n] = header;
      SmallVector<std::pair<const BasicBlock *, Env>, 2> edges;
      SmallPtrSet<const BasicBlock *, 4> seen;
      for (const BasicBlock *p : predecessors(b))
        if (seen.insert(p).second)
          if (Env e; edge(p, b, e))
            edges.emplace_back(p, std::move(e));
      // A block once reached keeps its last state while ascending. Schedule
      // it even with stable predecessors so descent can drop that state.
      auto unreachable = [&] {
        if (!ascending)
          changed |= out.erase(b);
        else if (out.contains(b))
          revisit.set(n);
      };
      if (edges.empty() && b != entry) {
        unreachable();
        continue;
      }
      // Keep what every edge narrowed, joined.
      Env e = b == entry ? initial : Env{};
      if (!edges.empty()) {
        e.globals = edges[0].second.globals;
        for (auto &[p, pe] : drop_begin(edges))
          e.globals = GlobalMap::combine(
              e.globals, pe.globals,
              [](uint32_t, const ConstantRange &a, const ConstantRange &b) {
                return numerical::joinRange(a, b);
              });
        for (auto &[v, r] : edges[0].second.locals) {
          ConstantRange joined = r;
          for (auto &[p, pe] : drop_begin(edges)) {
            auto other = pe.locals.find(v);
            if (other == pe.locals.end()) {
              joined = ConstantRange::getFull(r.getBitWidth());
              break;
            }
            joined = numerical::joinRange(joined, other->second);
          }
          if (!joined.isFullSet())
            e.locals.insert_or_assign(v, joined);
        }
      }
      for (const PHINode &phi : b->phis())
        e.locals.erase(&phi);
      if (header)
        if (auto old = in.find(b); old != in.end()) {
          e.globals = GlobalMap::combine(
              old->second.globals, e.globals,
              [&](uint32_t i, const ConstantRange &was, const ConstantRange &now) {
                return update(globals[i], &was, now, b, ascending);
              });
          for (auto &[v, r] : e.locals)
            if (auto was = old->second.locals.find(v); was != old->second.locals.end())
              r = update(v, &was->second, r, b, ascending);
        }
      if (header)
        in.insert_or_assign(b, e);
      for (const PHINode &phi : b->phis()) {
        if (!phi.getType()->isIntegerTy())
          continue;
        ConstantRange r = ConstantRange::getEmpty(phi.getType()->getIntegerBitWidth());
        for (auto &[p, pe] : edges)
          r = numerical::joinRange(r, get(pe, phi.getIncomingValueForBlock(p)));
        auto old = values.find(&phi);
        changed |= set(&phi, update(&phi, old == values.end() ? nullptr : &old->second, r,
                                    header ? b : nullptr, ascending));
      }
      bool reached = true;
      for (const Instruction &i : make_range(b->getFirstNonPHIIt(), b->end())) {
        if (auto *store = dyn_cast<StoreInst>(&i))
          if (auto idx = program.indexOf(store->getPointerOperand()))
            e.globals.set(*idx, get(e, store->getValueOperand()));
        bool followed = false;
        if (auto *call = dyn_cast<CallBase>(&i)) {
          // This activation computes a fresh result, even if an earlier
          // iteration narrowed the same call instruction on a branch.
          e.locals.erase(&i);
          const Function *callee = ir::calledFunction(*call);
          if (callee && program.stopsAt(*call, *callee)) {
            reached = false;
            break;
          }
          if (callee && !callee->isDeclaration()) {
            revisit.set(n);
            Env seed;
            seed.globals = e.globals;
            for (const Argument &arg : callee->args())
              if (arg.getType()->isIntegerTy()) {
                const Value *actual = ir::calledArgument(*call, arg);
                seed.locals.insert_or_assign(
                    &arg, actual ? get(e, actual)
                                 : ConstantRange::getFull(arg.getType()->getIntegerBitWidth()));
              }
            const FunctionState &summary = program.analyse(*callee, std::move(seed));
            if (!summary.returns) {
              reached = false;
              break;
            }
            const Env &returned = summary.returned;
            e.globals = returned.globals;
            if (i.getType()->isIntegerTy()) {
              auto r = i.getType() == callee->getReturnType()
                  ? returned.locals.find(callee) : returned.locals.end();
              changed |= set(&i, r == returned.locals.end()
                  ? ConstantRange::getFull(i.getType()->getIntegerBitWidth()) : r->second);
            }
            followed = true;
          } else {
            bool builtin = callee && callee->isDeclaration() &&
                (callee->getName().starts_with("__VERIFIER_nondet_") ||
                 callee->getName() == "__VERIFIER_assume" ||
                 callee->getName() == "__VERIFIER_assert");
            if (!builtin && !program.calls.proposePreserved &&
                call->mayWriteToMemory() && !call->onlyAccessesArgMemory()) {
              if (!program.forgotGlobals && !(e.globals == program.fullGlobals))
                program.forgotGlobals = true;
              e.globals = program.fullGlobals;
            }
          }
        }
        // A new load must not reuse a previous iteration's path constraint.
        if (isa<LoadInst>(i))
          e.locals.erase(&i);
        if (i.getType()->isIntegerTy() && !followed)
          changed |= set(&i, transfer(e, i));
        // Past an assume or an assert, its condition holds.
        if (auto *call = dyn_cast<CallInst>(&i); call && call->arg_size() == 1) {
          const Function *callee = ir::calledFunction(*call);
          const Value *c = call->getArgOperand(0);
          if (!callee || !(callee->getName() == "__VERIFIER_assume" ||
                           callee->getName() == "__VERIFIER_assert"))
            continue;
          match(c, m_ZExt(m_Value(c)));
          if (c->getType()->isIntegerTy(1)) {
            reached = assume(e, c, true);
          } else if (c->getType()->isIntegerTy()) {
            ConstantRange nonzero = ConstantRange(APInt::getZero(c->getType()->getIntegerBitWidth()))
                                        .inverse()
                                        .intersectWith(get(e, c));
            reached = !nonzero.isEmptySet();
            if (reached && tracked(c))
              e.locals.insert_or_assign(c, nonzero);
          }
          if (!reached)
            break;
        }
      }
      if (!reached) {
        unreachable();
        continue;
      }
      prune(e, b);
      if (auto it = out.find(b); it == out.end()) {
        out.try_emplace(b, std::move(e));
        changed = true;
      } else if (!(it->second == e)) {
        it->second = std::move(e);
        changed = true;
      }
    }
    return changed;
  }
};

const FunctionState &Program::analyse(const Function &f, Env seed) {
  if (seed.globals.size() != globals.size())
    seed.globals = fullGlobals;
  for (const Argument &arg : f.args())
    if (arg.getType()->isIntegerTy())
      seed.locals.try_emplace(&arg, ConstantRange::getFull(arg.getType()->getIntegerBitWidth()));
  auto &slot = functions[&f];
  if (!slot) {
    slot = std::make_unique<FunctionState>();
    slot->thresholds = thresholds(f);
  }
  FunctionState &state = *slot;
  bool covered = state.initialized &&
                 state.input.globals.allOf(seed.globals,
                     [](const ConstantRange &old, const ConstantRange &now) {
                       return old.contains(now);
                     }) &&
                 all_of(seed.locals, [&](const auto &item) {
                   return state.input.locals.find(item.first)->second.contains(item.second);
                 });
  if (state.ready && covered)
    return state;
  if (!state.initialized) {
    state.initialized = true;
    state.input = std::move(seed);
    changed = true;
  } else if (!covered) {
    // Two joins keep nearby entry constants precise. Subsequent growth uses
    // the same finite threshold widening as headers, so inputs converge.
    bool widening = state.growths == 2;
    if (!widening)
      ++state.growths;
    GlobalMap nextGlobals = GlobalMap::combine(
        state.input.globals, seed.globals,
        [&](uint32_t i, const ConstantRange &old, const ConstantRange &now) {
          ConstantRange joined = numerical::joinRange(old, now);
          return widening ? widen(old, joined, state.thresholds, nullptr, cell(globals[i]))
                          : joined;
        });
    if (!(nextGlobals == state.input.globals)) {
      state.input.globals = std::move(nextGlobals);
      changed = true;
    }
    for (const auto &[v, r] : seed.locals) {
      auto old = state.input.locals.find(v);
      ConstantRange joined = numerical::joinRange(old->second, r);
      ConstantRange next =
          widening ? widen(old->second, joined, state.thresholds, nullptr, cell(v)) : joined;
      changed |= next != old->second;
      old->second = next;
    }
  }
  if (active.contains(&f)) {
    recursive = true;
    return state;
  }
  state.ready = false;
  active.insert(&f);
  Intervals run(f, state.input, *this, state.thresholds);
  active.erase(&f);
  Env returned = run.returns();
  if (recursive) {
    // Summary ranges only ascend. Widening bounds recursive cycles even when
    // calls inside a loop repeatedly grow a callee's input or return values.
    // With no earlier return, keep the full-sized fallback from returns().
    if (!run.canReturn() && state.returns) {
      returned = state.returned;
    } else if (state.returns) {
      returned.globals = GlobalMap::combine(
          state.returned.globals, returned.globals,
          [&](uint32_t i, const ConstantRange &old, const ConstantRange &now) {
            return widen(old, numerical::joinRange(old, now), state.thresholds, nullptr,
                         cell(globals[i]));
          });
      for (auto &[v, r] : returned.locals)
        if (auto old = state.returned.locals.find(v); old != state.returned.locals.end())
          r = widen(old->second, numerical::joinRange(old->second, r), state.thresholds, nullptr,
                    cell(v));
    }
  }
  changed |= state.returned != returned || (!state.returns && run.canReturn());
  state.returned = std::move(returned);
  state.returns |= run.canReturn();
  state.candidates = run.results();
  state.ready = true;
  return state;
}

} // namespace

SmallVector<ConstantRange, 1> literalDomain(const GlobalVariable &cell) {
  return constantDomain(cell);
}

std::vector<Candidate> intervalCandidates(const Function &f, CandidateCallOptions calls,
                                          bool *forgotGlobals) {
  if (forgotGlobals)
    *forgotGlobals = false;
  if (f.isDeclaration())
    return {};
  Program program(*f.getParent(), calls);
  Env seed;
  seed.globals = program.fullGlobals;
  for (uint32_t i = 0; i < program.globals.size(); ++i)
    if (program.globals[i]->hasInitializer())
      if (auto *c = dyn_cast<ConstantInt>(program.globals[i]->getInitializer()))
        seed.globals.set(i, ConstantRange(c->getValue()));
  program.analyse(f, seed);
  // Revisit callers after recursive summaries grow. Each round keeps joined
  // inputs and widened returns, starting unseen recursive returns at bottom.
  while (program.recursive && program.changed) {
    program.changed = false;
    for (auto &[g, state] : program.functions)
      state->ready = false;
    program.analyse(f, seed);
  }
  std::vector<Candidate> out;
  if (forgotGlobals)
    *forgotGlobals = program.forgotGlobals;
  // Module order, not the map's pointer order, keeps the output deterministic.
  for (const Function &g : *f.getParent())
    if (auto it = program.functions.find(&g); it != program.functions.end())
      append_range(out, it->second->candidates);
  return out;
}

} // namespace vereda::analysis
