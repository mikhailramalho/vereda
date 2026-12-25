#include "walker/walker.h"
#include "walker/ranking.h"
#include "ir/load.h"
#include "ir/mutex.h"
#include "ir/threads.h"
#include "ir/callee.h"
#include "util/assert.h"
#include "util/addresses.h"

#include "analysis/andersen.h"
#include "analysis/pointer_bytes.h"
#include "analysis/loops.h"
#include "analysis/race.h"
#include "concurrency/events.h"
#include "analysis/source_invariant.h"
#include "analysis/termination.h"
#include "analysis/writes.h"
#include "ir/debug.h"
#include "ir/recurrent.h"
#include "solver/solver.h"
#include "ir/address_integers.h"
#include "ir/sanitizer.h"
#include "ir/source.h"
#include "util/log.h"
#include <algorithm>
#include <bit>
#include <cerrno>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <limits>
#include <llvm/Support/SaveAndRestore.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/EquivalenceClasses.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Analysis/CaptureTracking.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/PostDominators.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DebugInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Intrinsics.h>
#include <memory>

using namespace llvm;
using vereda::encode::Term;
using vereda::Unsupported;

namespace vereda::walker {

Constant *InputProbe::next(CallBase &call) {
  if (auto *path = std::get_if<Closure>(&policy)) {
    if (path->inputs.empty() || path->inputs.front().first != &call)
      throw Unsupported("input replay left its proposed path");
    auto *value = path->inputs.front().second;
    path->inputs = path->inputs.drop_front();
    return value;
  }
  if (auto *leak = std::get_if<Leak>(&policy)) {
    // Fix only the first occurrence of this site, leaving other calls
    // (including stand-ins for uninitialised memory) symbolic.
    if (leak->last || leak->consumed || leak->input.first != &call)
      return nullptr;
    leak->consumed = true;
    return leak->input.second;
  }
  auto *type = call.getType();
  if (type->isIntegerTy())
    return ConstantInt::get(type, 0);
  if (!type->isFloatingPointTy())
    return nullptr;
  // Count even an uninitialised stand-in that changes control flow before
  // the next floating input. A different proposal could reach that input.
  auto &proposal = std::get<Proposal>(policy);
  proposal.used = true;
  auto *site = proposal.sites ? proposal.sites->lookup(&call) : nullptr;
  auto value = site ? site->getValueAPF() : proposal.value;
  bool losesInfo;
  value.convert(type->getFltSemantics(), APFloat::rmNearestTiesToEven, &losesInfo);
  return ConstantFP::get(call.getContext(), value);
}

namespace {
struct HistoricalObservationRefused {};

// Test an interval on each possible value of a merged cell. Literal
// assignments in the interval then fold to true, leaving only the paths
// carrying an unchecked value. Visit the choice DAG once, bottom up.
Term candidateInRange(encode::Terms &t, Term value, const ConstantRange &range) {
  if (range.isFullSet())
    return t.boolean(true);
  auto test = [&](Term x) {
    return t.ult(t.sub(x, t.bv(range.getLower())),
                 t.bv(range.getUpper() - range.getLower()));
  };
  Term guard, yes, no;
  if (!t.choice(value, guard, yes, no))
    return test(value);
  DenseMap<const void *, Term> results;
  SmallVector<Term, 16> work{value};
  while (!work.empty()) {
    Term x = work.back();
    if (!t.choice(x, guard, yes, no))
      results[x.id()] = test(x);
    else if (!results.contains(yes.id())) {
      work.push_back(yes);
      continue;
    } else if (!results.contains(no.id())) {
      work.push_back(no);
      continue;
    } else
      results[x.id()] = t.ite(guard, results.lookup(yes.id()), results.lookup(no.id()));
    work.pop_back();
  }
  return results.lookup(value.id());
}

Term candidateAllowed(encode::Terms &t, const analysis::Candidate &c, Term sum) {
  if (c.modulus)
    sum = t.urem(sum, t.bv(*c.modulus));
  Term in = t.boolean(false);
  for (const ConstantRange &r : c.allowed)
    in = t.lor(in, candidateInRange(t, sum, r));
  return in;
}

// Whether a linear candidate's sum (terms, allowed, modulus) holds for the
// values input gives. The live step, which checks and then assumes the claim,
// and the screens on recorded visits share it, so that they state the same
// claim. Null where input has no value or one of another width.
Term linearCandidateHolds(encode::Terms &t, const analysis::Candidate &c,
                          function_ref<Term(const Value *)> input) {
  SmallVector<std::pair<Term, APInt>, 4> terms;
  unsigned w = c.allowed[0].getBitWidth();
  APInt constantSum(w, 0);
  const bool wide = c.terms.size() > terms.capacity();
  DenseMap<const void *, unsigned> positions;
  for (const auto &[v, coefficient] : c.terms) {
    Term x = input(v);
    if (!x || coefficient.getBitWidth() != w || (!x.isBV() && !x.isBool()) ||
        (x.width() != w && (!c.zeroExtendTerms || x.width() > w)))
      return {};
    if (x.isBool())
      x = t.ite(x, t.bv(1, w), t.bv(0, w));
    else if (x.width() < w)
      x = t.zext(x, w - x.width());
    if (const APInt *k = t.constant(x)) {
      constantSum += coefficient * (*k);
      continue;
    }
    if (wide) {
      auto [it, inserted] = positions.try_emplace(x.id(), terms.size());
      if (!inserted) {
        terms[it->second].second += coefficient;
        continue;
      }
    } else {
      auto it = llvm::find_if(terms, [&](const auto &p) { return p.first == x; });
      if (it != terms.end()) {
        it->second += coefficient;
        continue;
      }
    }
    terms.emplace_back(x, coefficient);
  }
  llvm::erase_if(terms, [](const auto &p) { return p.second.isZero(); });
  Term in = t.boolean(false);
  if (!c.modulus && c.allowed.size() == 1 && c.allowed[0].isSingleElement()) {
    // Cancel the common update before moving terms to opposite sides of
    // the equality. For any coefficient k, k*x + (-k)*y is k*(x-y)
    // modulo 2^w, even when k is its own negative.
    if (terms.size() <= 4) {
      for (size_t i = 0; i < terms.size(); ++i)
        for (size_t j = i + 1; j < terms.size(); ++j)
          if (terms[i].second == -terms[j].second)
            t.cancelConditional(terms[i].first, terms[j].first);
    } else {
      // Cancellation mutates operands. Preserve the original pair order,
      // including coefficients that are their own modular negatives.
      DenseMap<APInt, SmallVector<unsigned, 2>> partners;
      for (unsigned i = 0; i < terms.size(); ++i)
        partners[terms[i].second].push_back(i);
      for (unsigned i = 0; i < terms.size(); ++i) {
        auto it = partners.find(-terms[i].second);
        if (it == partners.end()) continue;
        const auto &indices = it->second;
        for (auto j = llvm::upper_bound(indices, i); j != indices.end(); ++j)
          t.cancelConditional(terms[i].first, terms[*j].first);
      }
    }
    APInt rhsConst = c.allowed[0].getLower() - constantSum;
    auto isUnit = [](const APInt &k) { return k.isOne() || (-k).isOne(); };
    if (terms.empty()) {
      in = t.boolean(rhsConst.isZero());
    } else if (terms.size() == 1 && isUnit(terms[0].second)) {
      APInt val = terms[0].second.isOne() ? rhsConst : -rhsConst;
      in = t.eq(terms[0].first, t.bv(val));
    } else if (terms.size() == 2 && rhsConst.isZero() && isUnit(terms[0].second) &&
               terms[0].second == -terms[1].second) {
      in = t.eq(terms[0].first, terms[1].first);
    } else {
      // Move negative coefficients to the right in the same bit-vector
      // width. Negation is modular even for the minimum signed coefficient.
      Term left, right;
      if (!rhsConst.isZero())
        right = t.bv(rhsConst);
      for (const auto &[x, coeff] : terms) {
        bool negative = coeff.isNegative();
        APInt magnitude = negative ? -coeff : coeff;
        Term term = magnitude.isOne() ? x : t.mul(t.bv(magnitude), x);
        Term &side = negative ? right : left;
        side = side ? t.add(side, term) : term;
      }
      in = t.eq(left ? left : t.bv(0, w), right ? right : t.bv(0, w));
    }
  } else {
    Term sum;
    for (const auto &[x, coeff] : terms) {
      Term term = coeff.isOne() ? x : t.mul(t.bv(coeff), x);
      sum = sum ? t.add(sum, term) : term;
    }
    if (!constantSum.isZero() || !sum)
      sum = sum ? t.add(sum, t.bv(constantSum)) : t.bv(constantSum);
    in = candidateAllowed(t, c, sum);
  }
  return in;
}

// Per-function CFG facts, computed once.
struct FunctionInfo {
  explicit FunctionInfo(Function &f)
      : ownedDT(f), ownedLI(ownedDT), dt(ownedDT), li(ownedLI) { build(f); }
  FunctionInfo(Function &f, DominatorTree &dt, LoopInfo &li, analysis::Loops &loops)
      : dt(dt), li(li), loops(&loops) { build(f); }

  void build(Function &f) {
    SmallVector<BasicBlock *, 16> rpo;
    for (BasicBlock *bb : ReversePostOrderTraversal<Function *>(&f))
      rpo.push_back(bb);
    DenseMap<const BasicBlock *, unsigned> index;
    index.reserve(rpo.size());
    for (unsigned i = 0; i < rpo.size(); ++i)
      index[rpo[i]] = i;
    // A retreating edge must be a loop back edge, or the CFG is irreducible.
    for (BasicBlock *bb : rpo)
      for (BasicBlock *succ : successors(bb))
        if (index.lookup(succ) <= index.lookup(bb) && !dt.dominates(succ, bb))
          throw Unsupported("irreducible control flow in " + llvm::demangle(f.getName().str()));
    auto add = [&](const Loop *region, BasicBlock *bb) {
      auto &blocks = regionBlocks[region];
      regionIndex[{region, bb}] = blocks.size();
      blocks.push_back(bb);
    };
    for (BasicBlock *bb : rpo) {
      Loop *in = li.getLoopFor(bb);
      add(in, bb);
      if (in && in->getHeader() == bb)
        add(in->getParentLoop(), bb);
    }
    // Preserve the original function order when collecting dominating guards.
    for (BasicBlock &bb : f)
      if (!li.getLoopFor(&bb) && isa<CondBrInst>(bb.getTerminator()))
        entryBranches.push_back(&bb);
    // ESBMC numbers a function's loops in the order of their back edges: an
    // inner loop before the loop around it, siblings in program order.
    // A loop inlined from a callee is numbered among the callee's.
    SmallVector<Loop *, 4> preorder = li.getLoopsInReverseSiblingPreorder();
    DenseMap<const DILocation *, unsigned> loops;
    for (Loop *l : reverse(preorder)) {
      DebugLoc at = l->getStartLoc();
      loopNumber[l] = loops[at ? at->getInlinedAt() : nullptr]++;
    }
  }

  DominatorTree ownedDT;
  LoopInfo ownedLI;
  DominatorTree &dt;
  LoopInfo &li;
  std::unique_ptr<analysis::Loops> ownedLoops;
  analysis::Loops *loops = nullptr;
  SmallVector<BasicBlock *, 8> entryBranches;
  DenseMap<const Loop *, SmallVector<BasicBlock *, 8>> regionBlocks;
  // Where each block sits in its region's list, for region() to resume
  // after it without scanning the list.
  DenseMap<std::pair<const Loop *, const BasicBlock *>, unsigned> regionIndex;
  DenseMap<const Loop *, unsigned> loopNumber; // ESBMC's "loop N", per function
  DenseMap<const Loop *, bool> endlessLoop;
  DenseMap<const Loop *, std::unique_ptr<analysis::HeaderWrites>> headerEffects;
  std::optional<DenseSet<const DILocalVariable *>> pointerHolders;
};

struct ObservationFacts {
  bool intToPtr, indirect, lastPage;
};

} // namespace

struct ModuleCache::Facts {
  explicit Facts(const Module &m) : module(m), tlii(m.getTargetTriple()) {}
  const Module &module;
  // Loops keeps a TargetLibraryInfo referring to this implementation.
  TargetLibraryInfoImpl tlii;
  std::optional<ObservationFacts> observation;
  DenseMap<const Value *, bool> observes;
  DenseMap<const Function *, std::unique_ptr<FunctionInfo>> infos;
  DenseMap<const AllocaInst *, bool> stackCaptures;
  DenseMap<const AllocaInst *, bool> mortals;
  DenseMap<const Value *, bool> exposes;
  DenseMap<const Value *, bool> capturedProvenance;
  std::unique_ptr<analysis::PointsTo> pointsTo;
  // Integers that may hold a heap address: as found where the walk loaded
  // them, and for every load that could read one.
  std::optional<ir::AddressIntegers> addresses, anyAddresses;
};

ModuleCache::ModuleCache() = default;
ModuleCache::~ModuleCache() = default;
void ModuleCache::clear() { entries.clear(); }

ModuleCache::Facts &ModuleCache::get(const Module &m, const Function *entry, const Options &opts,
                                     bool threads) {
  // Points-to and address observations depend on the root. Summary admission
  // depends on which failures count and whether threads run. Endless-loop
  // detection checks initialization, and checked relations can prune paths.
  auto &facts = entries[{entry, opts.property, opts.assertions, threads, opts.uninitCheck,
                         opts.pointerCheck, opts.multiProperty}];
  if (!facts)
    facts = std::make_unique<Facts>(m);
  return *facts;
}

namespace {

// One way into a block: the edge's guard and the values its phis take on it,
// captured when the edge is taken, since a later iteration rebinds them.
struct Arrival {
  Term guard;
  SmallVector<Term, 2> phiValues;
  memory::State mem;
  encode::Encoder::Facts facts;
  SmallVector<Term, 0> phiDefined{};
};

// Under --ub-uninit-check, whether each byte of a value only copied
// (copyOnly) is initialised, carried from the load to the stores it reaches.
using Shadow = std::vector<Term>;

struct Return {
  Term guard, value;
  Shadow shadow; // empty: initialised
  memory::State mem;
  encode::Encoder::Facts facts;
};

// Persistent history makes checkpoint copies constant-size. Diagnostic
// comparisons use the actual earlier expressions, so unequal affine offsets
// fold away without introducing a symbolic choice of saved iteration.
struct RecurrentCandidate {
  Term reached;
  SmallVector<Term, 2> phis;
  SmallVector<Term, 8> memory;
  std::shared_ptr<const RecurrentCandidate> previous;
};

struct RecurrentState {
  // The earlier visits, by which parts of their state are constants and by
  // the values of those. Visits with the same constant parts and other
  // values differ, so a state with a growing counter finds none to compare.
  memory::Trie<std::shared_ptr<const RecurrentCandidate>> visits;
  unsigned lastVisit = UINT_MAX;
  // Pointer-valued reads carry provenance in addition to the raw bytes.
  SmallVector<Term, 2> slots;
  bool planned = false, incomplete = false;
  SmallVector<Term, 8> addresses;
};

struct Frame {
  DenseMap<const Loop *, RecurrentState> recurrent;
  uint32_t traceInvocation = 0; // trace identity only; copied with checkpoints
  Term returnAddress; // opaque integer address, stable within this activation
  SmallVector<Term, 4> locals; // mortal objects allocated by this invocation
  // The variable-length arrays and allocas this invocation made, in walk
  // order, and how many there were at each llvm.stacksave, by its value:
  // the llvm.stackrestore of that value ends the life of the later ones.
  SmallVector<Term, 4> dynamicLocals;
  DenseMap<const void *, size_t> stackSaves;
  SmallVector<std::pair<Term, Term>, 4> leakLocals; // object and live-scope guard
  DenseMap<ir::DebugRootVariable, Term> namedRoots;
  DenseSet<ir::DebugRootVariable> coarseRoots;
  DenseMap<const BasicBlock *, SmallVector<Arrival, 2>> arrivals;
  SmallVector<Return, 2> returns;
  // The iteration being walked of each loop being unrolled.
  DenseMap<const Loop *, unsigned> iteration;
  // Of each loop being unrolled, the guard on which it was entered and the
  // open claims before its latest iteration; loop() starts again at each
  // iteration whose body suspends for a call.
  struct Unrolling {
    Term entered;
    size_t claimsBefore;
    uint64_t cutsAtEntry;
    size_t symbolsAtEntry;
    bool symbolicExit = false, symbolicControl = false;
    bool extending = false, growthSeeded = false;
    Term cycleGuard;
    SmallVector<Term, 2> cyclePhis;
    std::optional<memory::State> cycleMemory;
    size_t cycleSymbols = 0;
    uint64_t cyclePower = 1, cycleSpan = 0;
    bool cycles = false;
    uint64_t storageAtEntry = 0;
    uint64_t instructions = 0, instructionsAtHeader = 0, maxIterationInstructions = 0;
  };
  DenseMap<const Loop *, Unrolling> unrolled;
  bool metered = false, inheritedExtension = false;
  std::optional<std::pair<size_t, Loop *>> callerMeter;
  // Pending test frontier and whether it owns the checkpoint; survives calls.
  DenseMap<const Loop *, std::pair<BasicBlock *, bool>> cutAfterTests;
};

// POSIX argument positions are one-based; an ordinary decimal width does
// not advance the parser here. Saturation only represents an impossible
// argument index beyond LLVM's unsigned argument count.
static std::optional<unsigned> formatPosition(StringRef f, size_t &i) {
  size_t end = i;
  uint64_t n = 0;
  while (end < f.size() && isDigit(f[end])) {
    n = std::min<uint64_t>(UINT_MAX, n * 10 + f[end] - '0');
    ++end;
  }
  if (end == i || end == f.size() || f[end] != '$' || !n)
    return std::nullopt;
  i = end + 1;
  return unsigned(n);
}

// A conversion of a scanf format (C17 7.21.6.2), as glibc reads it: S and
// C are ls and lc, and m (POSIX) has the argument point to a pointer that
// the call sets to a buffer it allocates.
struct Conversion {
  char conv;
  StringRef length;
  uint64_t width = 0;
  std::optional<unsigned> position;
  bool suppressed = false, alloc = false;
};

// The conversions of format f in order. A printf format's flags and
// precision read as unknown conversions, which still finds each %n.
static SmallVector<Conversion, 4> conversions(StringRef f, bool *complete = nullptr) {
  if (complete)
    *complete = true;
  SmallVector<Conversion, 4> out;
  for (size_t i = 0; i < f.size(); ++i) {
    if (f[i] != '%')
      continue;
    if (++i == f.size()) {
      if (complete)
        *complete = false;
      break;
    }
    if (f[i] == '%')
      continue;
    Conversion cv;
    cv.position = formatPosition(f, i);
    cv.suppressed = i < f.size() && f[i] == '*';
    i += cv.suppressed;
    for (; i < f.size() && isDigit(f[i]); ++i)
      cv.width = cv.width * 10 + (f[i] - '0');
    size_t from = i;
    for (; i < f.size() && StringRef("hljztLqm").contains(f[i]); ++i)
      cv.alloc |= f[i] == 'm';
    if (i == f.size()) {
      if (complete)
        *complete = false;
      break;
    }
    cv.length = f.slice(from, i);
    cv.conv = f[i];
    if (cv.conv == 'S' || cv.conv == 'C') {
      cv.conv = toLower(cv.conv);
      cv.length = "l";
    }
    if (cv.conv == '[') { // the set may start with ] or ^]
      size_t first = i + 1;
      if (first < f.size() && f[first] == '^')
        ++first;
      if (first < f.size() && f[first] == ']')
        ++first;
      size_t end = f.find(']', first);
      if (end == StringRef::npos && complete)
        *complete = false;
      i = std::min(end, f.size());
    }
    out.push_back(cv);
  }
  return out;
}

// The constant wide format v (wchar_t is 32 bits on Linux) as a narrow one of
// as many characters, for the same scanner. Only ASCII ones have a meaning in
// a format, so any other reads as \x01, which is plain text too.
static bool wideFormat(const Value *v, std::string &text) {
  ConstantDataArraySlice slice;
  if (!v->getType()->isPointerTy() || !getConstantDataArrayInfo(v, slice, 32))
    return false;
  for (uint64_t i = 0; i < slice.Length; ++i) {
    uint64_t ch = slice.Array ? slice[i] : 0;
    if (!ch)
      return true;
    text += ch < 128 ? char(ch) : '\x01';
  }
  return false;
}

// One-based argument positions after the format. A star precision takes
// its limit from a second argument.
struct PrintString {
  unsigned argument, precisionArgument;
  uint64_t limit;
};

// The number of arguments the printf (C17 7.21.6.1) or scanf (7.21.6.2)
// format f consumes after it: one per conversion, none for %% or glibc's
// %m in printf or an assignment a * suppresses in scanf, and one more for
// each * width or precision in printf. None where a conversion is not one
// of the standard's or glibc's, so that nothing is guessed.
static std::optional<unsigned> formatArguments(StringRef f, bool scanf,
                                               SmallVectorImpl<PrintString> *strings = nullptr) {
  unsigned n = 0, sequential = 0;
  if (scanf) {
    for (const Conversion &cv : conversions(f)) {
      if (!StringRef("diouxXaAeEfFgGcs[pn").contains(cv.conv))
        return std::nullopt;
      if (!cv.suppressed)
        n = std::max(n, cv.position ? *cv.position : ++sequential);
    }
    return n;
  }
  for (size_t i = 0; i < f.size(); ++i) {
    if (f[i] != '%' || (i + 1 < f.size() && f[++i] == '%'))
      continue;
    auto position = formatPosition(f, i);
    unsigned precisionArgument = 0;
    uint64_t limit = UINT64_MAX;
    auto number = [&](bool precision) {
      if (i < f.size() && f[i] == '*') {
        ++i;
        auto at = formatPosition(f, i);
        unsigned arg = at ? *at : ++sequential;
        n = std::max(n, arg);
        if (precision) precisionArgument = arg;
      } else {
        uint64_t value = 0;
        while (i < f.size() && isDigit(f[i]))
          value = std::min<uint64_t>(UINT_MAX, value * 10 + f[i++] - '0');
        if (precision) limit = value;
      }
    };
    while (i < f.size() && StringRef("-+ #0'I").contains(f[i]))
      ++i;
    number(false);
    if (i < f.size() && f[i] == '.') {
      ++i;
      number(true);
    }
    size_t length = i;
    while (i < f.size() && StringRef("hljztLq").contains(f[i]))
      ++i;
    if (i == f.size() || !StringRef("diouxXeEfFgGaAcsCSpnm").contains(f[i]))
      return std::nullopt;
    if (f[i] != 'm') {
      unsigned arg = position ? *position : ++sequential;
      n = std::max(n, arg);
      if (strings) {
        if (f[i] == 'n' || f[i] == 'S' || (f[i] == 's' && length != i))
          return std::nullopt;
        if (f[i] == 's')
          strings->push_back({arg, precisionArgument, limit});
      }
    }
  }
  return n;
}

// Where a call to a variadic function left its arguments, for va_start.
struct VarArgs {
  const Function *callee;
  Term stack; // the first variadic argument on the stack
};

// What enter() restores when a callee returns, including recursive bindings.
struct CallState {
  Term *cacheSlot = nullptr;
  CallBase *call = nullptr;
  memory::State mem;
  encode::Encoder::Facts facts;
  std::optional<encode::Encoder::BindingsMark> bindingsMark;
  SmallVector<std::pair<const Value *, Shadow>, 0> shadows;
  const CallBase *reachError = nullptr;
  const CallBase *site = nullptr;
};

struct Caller {
  Frame frame;
  CallState state;
  Loop *stopLoop = nullptr;
};

// A defined-callee call suspended from walkInstructions/advance so drive()
// can push the caller frame and walk the callee iteratively without C++
// recursion (#730).
struct PendingCall {
  Function *callee = nullptr;
  Term guard;
  memory::State st;
  CallState context;
  SmallVector<Term, 4> locals;
  SmallVector<Term, 4> leakLocals;
  bool extension = false;
  std::optional<std::pair<size_t, Loop *>> meter;
};

// A pointer the counterexample names (witness/counterexample.cpp).
static bool tracedPointer(Type *ty) {
  return ty->isPointerTy() && ty->getPointerAddressSpace() == 0;
}

// Floats a counterexample prints as values: half, float, double, x86 long
// double and fp128 (a bfloat's 16 bits would read as a half's).
static bool printedFloat(Type *ty) {
  return ty->isHalfTy() || ty->isFloatTy() || ty->isDoubleTy() || ty->isX86_FP80Ty() ||
         ty->isFP128Ty();
}

class Walk {
public:
  Walk(const Module &m, const Options &opts, encode::Encoder &enc, memory::Memory &mem,
       checks::Checks &checks, Trace &trace, bool incremental = false,
       const Function *entry = nullptr)
      : opts(opts), enc(enc), mem(mem), t(enc.terms()), s(enc.solver()), checks(checks),
        trace(trace),
        threads((opts.deadlockCheck || ir::needsThreadModel(m)) && !opts.sequentialThreadPrefix),
        statics((entry && opts.moduleCache ? *opts.moduleCache : privateCache)
                    .get(m, entry, opts, threads)),
        incremental(incremental) {
    mutexOnly = !threads && ir::needsMutexLedger(m) && !opts.sequentialThreadPrefix;
    // Function-return checkpoints retain the suspended callers' roots too.
    trackExitRoots = tracksLeaks();
    queriesPointers = ir::queriesPointers(m);
    preparePrefixPolynomials(m);
  }

  // A byte-wise copy can read a pointer slot through an integer lvalue.
  // Limit this to fragments. Substituting ordinary scalar or whole-word
  // loads into the SC constraints can make admission harder. The IR type
  // selects candidates only; the memory state must still prove agreement.
  static bool pointerFragment(const LoadInst &load) {
    Type *ty = load.getType();
    if (!ty->isIntegerTy()) return false;
    const auto &dl = load.getModule()->getDataLayout();
    if (dl.getTypeStoreSize(ty) >= dl.getPointerSize()) return false;
    const Value *root = getUnderlyingObject(load.getPointerOperand());
    if (auto *g = dyn_cast<GlobalVariable>(root)) return g->getValueType()->isPointerTy();
    if (auto *a = dyn_cast<AllocaInst>(root)) return a->getAllocatedType()->isPointerTy();
    return false;
  }

  // Inspect only reachable prefix blocks and direct callees. A spawn ends a prefix path.
  // Continuing callers of a spawning callee is conservative for this
  // optimization's demand test and does not change program exploration.
  static bool prefixPointerLoads(Function &entry) {
    SmallVector<BasicBlock *, 16> work{&entry.getEntryBlock()};
    SmallPtrSet<BasicBlock *, 32> seen;
    while (!work.empty()) {
      BasicBlock *bb = work.pop_back_val();
      if (!seen.insert(bb).second) continue;
      bool spawned = false;
      for (Instruction &i : *bb) {
        if (auto *load = dyn_cast<LoadInst>(&i);
            load && (load->getType()->isPointerTy() || pointerFragment(*load)))
          return true;
        if (auto *call = dyn_cast<CallBase>(&i))
          if (Function *callee = ir::calledFunction(*call)) {
            if (ir::hasLibrarySemantics(*callee) && callee->getName() == "pthread_create") {
              spawned = true;
              break;
            }
            if (!callee->isDeclaration()) work.push_back(&callee->getEntryBlock());
          }
      }
      if (!spawned)
        for (BasicBlock *next : successors(bb)) work.push_back(next);
    }
    return false;
  }

  void entry(Function &f) {
    entryFn = &f;
    if (opts.induction) {
      inductionLoop = nullptr;
      inductionInnerLoops.clear();
      inductionContexts.clear();
      DenseSet<const Function *> active, done;
      inductionCalls(f, active, done, false);
      if (opts.inductionHeader) {
        auto &selected = *const_cast<Function *>(opts.inductionHeader->getParent());
        inductionLoop = info(selected).li.getLoopFor(opts.inductionHeader);
        if (!inductionLoop || inductionLoop->getHeader() != opts.inductionHeader)
          throw Unsupported("invalid induction loop header");
        assumingIteration = true;
        assumedViolations = t.boolean(false);
      }
      if (!inductionLoop || threads ||
          (opts.inductionPath.empty() &&
           !enteredOnce(f, inductionLoop->getHeader()->getParent(), done)))
        throw Unsupported("k-induction needs one unnested loop, entered once");
    }
    for (Argument &arg : f.args())
      enc.bind(&arg, enc.fresh(arg.getType(), "arg_" + arg.getName().str(), true));
    Module &m = *f.getParent();
    mem.reuseFreed = m.getModuleFlag("vereda.address-compares") || analysis::observesPointerBytes(f);
    // A counted relation check that prunes failures needs no order freedom:
    // surviving comparisons stay within one object.
    prunedRelations = opts.pointerCheck && counts(false) && !opts.multiProperty;
    entryFunction = &f;
    const ObservationFacts &facts = observationFacts(m);
    auto used = [&](StringRef name) {
      const Function *fn = m.getFunction(name);
      return fn && !fn->use_empty();
    };
    // Heap objects can go in either the low or the ordinary chain. Keep
    // the upper bounds on both chains from the first global onward. Dropping
    // them makes the solver search more placements across the two ranges.
    const bool usesHeap = used("malloc") || used("calloc");
    mem.lowerHalf = opts.userAddresses && mem.pointerBits() == 64;
    mem.reserveLastPage = usesHeap || facts.indirect || facts.lastPage || mem.lowerHalf;
    // A global only declared is defined outside the program, which knows
    // its address.
    mem.allocateGlobals(m, [this](const GlobalValue *g) {
      // Preserve the established memory model, but do not use its private
      // globals to justify a longer folded extension when a numeric oracle
      // can name a public symbol without an explicit address use.
      if (statics.observation->intToPtr && isa<GlobalVariable>(g) && !g->isDeclaration() &&
          !g->hasLocalLinkage() && !exposed(g))
        opaquePublicAddress = true;
      return g->isDeclaration() || exposed(g);
    }, [this](const GlobalValue *g) { return observed(g); });
    trace.pointerBits = mem.pointerBits();
    for (GlobalVariable &g : m.globals())
      if (const NamedObject *var = namedObject(&g))
        nameObject(mem.global(&g), {var->name, var->type, "", false});
    for (Function &fn : m)
      if (Term p = mem.globalIfAny(&fn))
        nameObject(p, {fn.getName().str(), nullptr, "", true});
    mem.trackGarbage =
        counts(false) || opts.property == Property::ValidMemSafety || queriesPointers;
    memory::State st = mem.initial();
    for (const GlobalVariable &g : m.globals())
      ownObject(st, &g, mem.global(&g), m.getDataLayout());
    mem.initialise(st, m, [this](const Constant *c) { return enc.value(c); });
    if (threads || mutexOnly) {
      if (opts.property != Property::All && opts.property != Property::UnreachCall &&
          opts.property != Property::NoOverflow && opts.property != Property::NoDataRace &&
          opts.property != Property::ValidMemSafety &&
          !(mutexOnly && opts.property == Property::Termination))
        throw Unsupported("unsupported thread property");
      threadMain = &f;
      findSharedLocals(m);
      // Each worker enters with a copy of threadInitial, never its creator's
      // current state. The copies may use the same object number only when
      // no pointer to one can be observed by a different thread.
      if (threads)
        for (const GlobalVariable &g : m.globals()) {
          if (!g.isThreadLocal() || g.use_empty()) continue;
          if (!g.hasInitializer() || g.isExternallyInitialized())
            throw Unsupported("undefined thread-local storage");
          if (exposed(&g)) {
            exposedTLS.push_back({&g, mem.global(&g)});
            tlsCopies.push_back({0, mem.global(&g), &g});
          } else
            threadLocalGlobals.push_back(mem.object(mem.global(&g)));
        }
      for (StringRef marker : {"__VERIFIER_atomic_begin", "__VERIFIER_atomic_end"})
        if (Function *fn = m.getFunction(marker); fn && !fn->use_empty())
          atomicRegions = true;
      if (opts.deadlockCheck && atomicRegions)
        throw Unsupported("deadlock checking inside atomic regions");
      if (atomicRegions)
        for (Function &fn : m)
          if (!fn.isDeclaration()) atomicBalanced &= balancedAtomicFunction(fn);
    }
    mainArguments(f, st);
    // Runtime argument objects are initial memory too. Prefix forwarding
    // and the SC ledger must observe the same initialized bytes.
    if (threads || mutexOnly) {
      forwardPrefix = threads && prefixPointerLoads(f);
      if (forwardPrefix) mem.beginSCForwarding(st);
      threadInitial = st;
    }
    errnoObject = m.getNamedGlobal("__vereda_errno");
    for (GlobalVariable &g : m.globals())
      if (g.isDeclaration() && !g.isConstant() && !g.getName().starts_with("__vereda_"))
        externs.push_back(&g);
    auto clearAddressDeferral = llvm::scope_exit([&] { mem.deferAddress = {}; });
    if (threads && usesHeap)
      mem.deferAddress = [&](Term address) {
        Term pointer = t.symbol("sc_address_" + std::to_string(threadAddresses.size()), mem.pointerSort());
        threadAddresses.push_back({address, pointer, trace.clock ? trace.clock : t.bv(0, 64)});
        // Decoding can also happen inside a local operation. A foreign
        // allocation may intervene between this lookup and the next event.
        pendingLocal = false;
        return pointer;
      };
    // The addresses of globals and arguments exist before any loop runs.
    // Growth starts here, or a program with many globals extends no loop.
    chargedSymbols = t.symbolCount();
    function(f, t.boolean(true), st);
    if (threads || mutexOnly)
      finishThreads();
  }

  // Local steps commute with foreign actions. Give a run of them the
  // clock of its next observation, even if that observation is disabled.
  // Calls can synchronize, assume, change heap lifetime or exit. Address
  // decoding can observe which allocations have already happened.
  bool threadObservation(Instruction &i) {
    if (isa<LoadInst, StoreInst>(i)) {
      Value *address = isa<LoadInst>(i) ? cast<LoadInst>(i).getPointerOperand()
                                        : cast<StoreInst>(i).getPointerOperand();
      Term p = enc.bound(address);
      return !p || !privateAddress(p);
    }
    return isa<CallBase, AtomicRMWInst, AtomicCmpXchgInst, IntToPtrInst>(i) ||
           (isa<ReturnInst>(i) && stack.size() == 1);
  }

  void threadInstruction(Instruction &i, Term &guard) {
    if (isa<FenceInst>(i))
      throw Unsupported("LLVM fences in threaded programs");
    auto sc = [](AtomicOrdering order, SyncScope::ID scope) {
      if (order != AtomicOrdering::SequentiallyConsistent || scope != SyncScope::System)
        throw Unsupported("non-seq_cst atomic in threaded program");
    };
    if (auto *a = dyn_cast<AtomicRMWInst>(&i)) sc(a->getOrdering(), a->getSyncScopeID());
    if (auto *a = dyn_cast<AtomicCmpXchgInst>(&i)) {
      sc(a->getSuccessOrdering(), a->getSyncScopeID());
      sc(a->getFailureOrdering(), a->getSyncScopeID());
    }
    if (auto *a = dyn_cast<LoadInst>(&i); a && a->isAtomic()) sc(a->getOrdering(), a->getSyncScopeID());
    if (auto *a = dyn_cast<StoreInst>(&i); a && a->isAtomic()) sc(a->getOrdering(), a->getSyncScopeID());
    // newLocal gives each execution its own storage. Dynamic private
    // arrays use the same checked extent as in a sequential frame.
    if (auto *a = dyn_cast<AllocaInst>(&i);
        a && (!a->getAllocatedType()->isSized() ||
              (!a->isStaticAlloca() && sharedSites.contains(a))))
      throw Unsupported("unsupported shared or unsized stack allocation in threaded program");
    bool first = events.events.empty() || events.events.back().thread != trace.thread;
    bool reuse = !first && pendingLocal;
    if (!reuse)
      trace.clock = enc.fresh(Type::getInt64Ty(i.getContext()), "sc_clock");
    bool observation = threadObservation(i);
    pendingLocal = !observation;
    if (const Value *source = ir::addressOperand(&i);
        source && !numericArguments.contains(source)) {
      // Recovering a joined integer does not publish a pointer. Its
      // numeric address may coincide with an automatic object's storage.
      Term pointer = enc.value(source);
      Term check = guard;
      for (const auto &join : llvm::reverse(lifecycle)) {
        if (!join.observed || events.events[join.event].thread != trace.thread) continue;
        // A private out-parameter read immediately following its join has
        // exact result provenance, even when byte-array reads obscure term
        // identity. Require one block and no intervening memory writer;
        // otherwise retain the symbolic publication audit.
        auto *load = dyn_cast<LoadInst>(source);
        if (load && load->getParent() == join.call->getParent() &&
            load->getPointerOperand()->stripPointerCasts() ==
                join.call->getArgOperand(1)->stripPointerCasts() &&
            join.call->comesBefore(load)) {
          bool untouched = true;
          for (auto it = std::next(join.call->getIterator()); it != load->getIterator(); ++it)
            if (it->mayWriteToMemory()) { untouched = false; break; }
          if (untouched) {
            check = t.boolean(false);
            break;
          }
        }
        check = t.land(check, t.lnot(t.land(join.guard, t.eq(pointer, join.result))));
      }
      threadPointers.emplace_back(check, pointer, trace.clock);
    }
    threadAttempt = guard;
    // A prefix may leave a worker unstarted or cut before a new clock or an
    // observation. Branch arrivals propagate the cut, so later paths cannot
    // resume. A marker sharing its predecessor's guard made admission proofs
    // several times slower.
    if (!reuse || observation)
      guard = t.land(guard, enc.fresh(Type::getInt1Ty(i.getContext()), "sc_continue"));
    if (reuse && !observation) {
      // Alternative paths can reach different locals. Keep one marker
      // for their union so even a prefix stopping before the observation
      // respects create, process exit and open atomic regions.
      auto &marker = events.events[currentEvent];
      marker.guard = t.lor(marker.guard, guard);
      if (atomicRegions && !atomicBalanced)
        events.events[atomicGate].guard = marker.guard;
      return;
    }
    currentEvent = events.events.size();
    events.events.push_back({concurrency::Event::Local, trace.thread,
                             currentEvent, guard, trace.clock, {}, {}, 0, trace.size()});
    if (!atomicRegions || atomicBalanced) return;
    if (!atomicObject)
      atomicObject = t.symbol("sc_atomic_lock", s.mkBVSort(64));
    atomicGate = syncRead(atomicObject, t.bv(0, 64), guard, trace.clock);
    bool threadExit = isa<ReturnInst>(i) && stack.size() == 1;
    if (auto *call = dyn_cast<CallBase>(&i))
      if (const Function *callee = ir::calledFunction(*call);
          callee && ir::hasLibrarySemantics(*callee) && callee->getName() == "pthread_exit")
        threadExit = true;
    if (threadExit) {
      Term owner = events.events[atomicGate].value;
      threadRequire(guard, t.lor(t.eq(owner, t.bv(0, 64)),
                                t.eq(t.extract(owner, 63, 32), t.bv(trace.thread + 1, 32))));
      atomicInvalid.push_back(t.land(guard, t.lnot(t.eq(owner, t.bv(0, 64)))));
    } else {
      events.events[atomicGate].kind = concurrency::Event::AtomicGate;
    }
  }

  // Each balanced helper preserves its caller's nesting depth. Starting
  // main and each worker at zero then proves all ends and returns valid,
  // independently of scheduling and without a separate UNSAT query.
  bool balancedAtomicFunction(Function &f) {
    DenseMap<const BasicBlock *, unsigned> depths;
    SmallVector<const BasicBlock *, 16> pending{&f.getEntryBlock()};
    depths[&f.getEntryBlock()] = 0;
    while (!pending.empty()) {
      const BasicBlock *bb = pending.pop_back_val();
      unsigned depth = depths.lookup(bb);
      for (const Instruction &i : *bb) {
        atomicDepth[&i] = depth;
        auto *call = dyn_cast<CallBase>(&i);
        const Function *callee = call ? ir::calledFunction(*call) : nullptr;
        if (!callee) continue;
        if (callee->getName() == "__VERIFIER_atomic_begin") {
          if (depth == UINT_MAX) return false;
          ++depth;
        }
        if (callee->getName() == "__VERIFIER_atomic_end") {
          if (!depth) return false;
          --depth;
        }
      }
      if (isa<ReturnInst>(bb->getTerminator()) && depth) return false;
      for (const BasicBlock *next : successors(bb)) {
        auto [it, inserted] = depths.try_emplace(next, depth);
        if (inserted) pending.push_back(next);
        else if (it->second != depth) return false;
      }
    }
    return true;
  }

  static bool mutexType(Type *ty) { return ir::namedSyncType(ty, "pthread_mutex_t"); }

  // pthread_once_t, or C11's once_flag, a structure around the same int.
  static bool onceType(Type *ty) {
    return ty->isIntegerTy(32) || ir::namedSyncType(ty, "__once_flag");
  }

  static bool syncStorageType(Type *ty) {
    return ir::namedSyncType(ty, "pthread_mutex_t") ||
           ir::namedSyncType(ty, "pthread_mutexattr_t") ||
           ir::namedSyncType(ty, "pthread_attr_t") ||
           ir::namedSyncType(ty, "pthread_cond_t") ||
           ir::namedSyncType(ty, "pthread_barrier_t") || ir::namedSyncType(ty, "sem_t");
  }


  // llvm-link can merge the isomorphic barrier and semaphore unions in
  // either direction. Check the declaration even when the surviving IR
  // name matches, since a cast can also target the wrong family.
  bool syncObjectType(Type *type, StringRef family, const GlobalVariable *global,
                      const AllocaInst *local) {
    if (family != "sem_t" && family != "pthread_barrier_t")
      return ir::namedSyncType(type, family);
    if (!ir::namedSyncType(type, "sem_t") && !ir::namedSyncType(type, "pthread_barrier_t"))
      return false;
    const DIType *declared = nullptr;
    if (global) {
      SmallVector<DIGlobalVariableExpression *, 1> vars;
      global->getDebugInfo(vars);
      if (!vars.empty()) {
        if (vars.size() != 1 || vars.front()->getExpression()->getNumElements())
          return false;
        declared = vars.front()->getVariable()->getType();
      }
    } else if (const auto *var = ir::declaredVariable(*local))
      declared = var->getType();
    return declared ? ir::syncTypedef(declared, family, mem.layout().getTypeAllocSizeInBits(type))
                    : ir::namedSyncType(type, family);
  }

  bool threadProves(Term guard, Term condition) {
    condition = enc.assuming(condition);
    return t.isTrue(condition) ||
           encode::checked(s, s.checkSatAssuming({t.queryTerm(guard), t.queryTerm(t.lnot(condition))})) ==
               camada::CheckResult::UNSAT;
  }

  void threadRequire(Term guard, Term condition) {
    t.addConstraint(t.lor(t.lnot(guard), condition));
  }

  // Synthetic synchronization state has a separate object namespace. A
  // transition reads and writes at one clock, just like a language RMW.
  size_t syncRead(Term object, Term initial, Term guard, Term clock) {
    if (none_of(events.initial, [&](const auto &e) { return e.object == object; }))
      events.initial.push_back({object, initial, initial.width()});
    Term old = enc.fresh(IntegerType::get(threadMain->getContext(), initial.width()), "sc_owner");
    size_t index = events.events.size();
    events.events.push_back({concurrency::Event::Read, trace.thread, index,
                             guard, clock, object, old, initial.width(), trace.size()});
    return index;
  }

  Term atomicTransition(CallBase &call, bool begin, Term guard) {
    if (atomicBalanced) {
      uint64_t depth = atomicDepth.lookup(&call);
      for (const Caller &caller : callStack)
        depth += atomicDepth.lookup(caller.state.call);
      // A balanced nested marker changes no lock ownership. Keep its
      // instruction and prefix continuation, including all failing prefixes.
      if (begin ? depth > 0 : depth > 1) return guard;
      events.events[currentEvent].kind = begin ? concurrency::Event::AtomicBegin
                                               : concurrency::Event::AtomicEnd;
      return guard;
    }
    auto &e = events.events[atomicGate];
    Term old = e.value, owner = t.extract(old, 63, 32);
    Term mine = t.bv(trace.thread + 1, 32), zero = t.eq(old, t.bv(0, 64));
    Term valid = begin ? t.lor(zero, t.eq(owner, mine)) : t.eq(owner, mine);
    if (!begin) atomicInvalid.push_back(t.land(guard, t.lnot(valid)));
    e.kind = concurrency::Event::RMW;
    e.readValue = old;
    if (begin) {
      // An occurrence token stores the previous lock state. Nested regions
      // push and pop these tokens, avoiding symbolic counter arithmetic.
      e.value = t.concat(mine, t.bv(atomicGate + 1, 32));
      atomicStarts.push_back(atomicGate);
    } else {
      Term restored = t.bv(0, 64);
      for (size_t index : atomicStarts) {
        const auto &start = events.events[index];
        if (start.thread == trace.thread)
          restored = t.ite(t.eq(old, t.concat(mine, t.bv(index + 1, 32))),
                           start.readValue, restored);
      }
      e.value = restored;
    }
    e.value = t.ite(valid, e.value, old);
    return t.land(guard, valid);
  }

  struct SyncObject {
    Term object, identity;
    std::string family;
    Term count;
    uint64_t bytes;
    Term field{};
  };

  SyncObject *synchronizationObject(CallBase &c, Term p, StringRef family, bool init,
                                    Term guard, memory::State &st) {
    bool once = family == "once", cond = family == "pthread_cond_t";
    if (cond) p = heapSyncPointer(p, guard, true);
    const APInt *object = t.constant(mem.object(p)), *offset = t.constant(mem.offset(p));
    if (!object || !offset || (!cond && !offset->isZero()))
      throw Unsupported("synchronization needs resolved whole-object storage");
    const GlobalVariable *global = nullptr;
    for (const GlobalVariable &g : c.getModule()->globals())
      if (mem.globalIfAny(&g) == p) global = &g;
    const AllocaInst *local = nullptr;
    if (!global)
      for (const Function &f : *c.getModule())
        for (const Instruction &i : instructions(f))
          if (auto *a = dyn_cast<AllocaInst>(&i); a && enc.bound(a) == p) local = a;
    auto found = llvm::find_if(syncObjects, [&](const auto &o) {
      return o.field ? o.field == p : o.object == mem.object(p);
    });
    if (cond && init && found == syncObjects.end()) {
      uint64_t bytes = heapSyncExtent(c, p);
      for (const auto &g : c.getModule()->globals()) {
        Term base = mem.globalIfAny(&g);
        if (base && mem.object(base) == mem.object(p) && g.hasInitializer() &&
            !g.isConstant() && !g.isThreadLocal() && !g.isExternallyInitialized() &&
            (!ir::namedSyncType(g.getValueType(), family) || ir::c11SyncType(g.getValueType())))
          bytes = syncExtent(g.getValueType(), offset->getZExtValue(), family);
      }
      for (auto [address, size] : stackConditions)
        if (address == p) bytes = size;
      if (bytes) {
        Term identity = t.symbol("sc_posix_" + std::to_string(syncObjects.size()), s.mkBVSort(64));
        syncObjects.push_back({mem.object(p), identity, family.str(), {}, bytes, p});
        found = std::prev(syncObjects.end());
      }
    }
    if (found == syncObjects.end()) {
      if (!offset->isZero())
        throw Unsupported("uninitialized synchronization field");
      Type *type = global ? global->getValueType() : local ? local->getAllocatedType() : nullptr;
      if (!type || (global && ir::c11SyncType(type)) ||
          (once ? !onceType(type) : !syncObjectType(type, family, global, local)) ||
          (global && (!global->hasInitializer() || !global->getInitializer()->isNullValue() ||
                      global->isConstant() || global->isThreadLocal() || global->isExternallyInitialized())) ||
          (!global && (!privateAddress(p) || (!init && !once))))
        throw Unsupported("synchronization storage outside initialized scalar domain");
      uint64_t bytes = mem.layout().getTypeAllocSize(type).getFixedValue();
      if (!threadProves(guard, mem.readable(st, p, bytes)))
        throw Unsupported("synchronization storage is not live");
      if (once && local && !threadProves(guard, t.eq(mem.load(st, p, Type::getInt32Ty(c.getContext())), t.bv(0, 32))))
        throw Unsupported("once control needs PTHREAD_ONCE_INIT");
      for (const auto &event : events.events)
        if (event.object == p)
          throw Unsupported("raw synchronization storage access before first operation");
      Term identity = t.symbol("sc_posix_" + std::to_string(syncObjects.size()), s.mkBVSort(64));
      syncObjects.push_back({mem.object(p), identity, family.str(), {}, bytes});
      found = std::prev(syncObjects.end());
    }
    if (found->family != family)
      throw Unsupported("overlapping synchronization object types");
    if (found->field)
      fieldUses.push_back({p, guard, trace.clock});
    else if (!threadProves(guard, mem.readable(st, p, found->bytes)))
      throw Unsupported("synchronization storage is no longer live");
    return &*found;
  }

  // Attribute state belongs to the creator's object, not to the worker.
  // Keep lifetime in SC state so conditional init/destroy cannot be forgotten.
  Term threadAttribute(CallBase &c, StringRef name, Term guard, memory::State &st) {
    if (!is_contained<StringRef>({"pthread_create", "pthread_attr_init", "pthread_attr_destroy",
          "pthread_attr_setdetachstate", "pthread_attr_setscope", "pthread_attr_setinheritsched",
          "pthread_attr_getstacksize", "pthread_attr_setstacksize"}, name))
      throw Unsupported("unsupported thread attribute operation");
    bool snapshot = name == "pthread_create";
    bool init = name == "pthread_attr_init";
    bool destroy = name == "pthread_attr_destroy";
    bool get = name == "pthread_attr_getstacksize";
    if (!c.getType()->isIntegerTy(32) ||
        c.arg_size() != (snapshot ? 4u : init || destroy ? 1u : 2u) ||
        !c.getArgOperand(snapshot ? 1 : 0)->getType()->isPointerTy() ||
        (!snapshot && !init && !destroy &&
         (get ? !c.getArgOperand(1)->getType()->isPointerTy()
              : !c.getArgOperand(1)->getType()->isIntegerTy(
                    name == "pthread_attr_setstacksize" ? mem.pointerBits() : 32))))
      throw Unsupported("invalid thread attribute signature");
    Term p = enc.value(c.getArgOperand(snapshot ? 1 : 0));
    if (!defaultThreadStackSize)
      defaultThreadStackSize = t.symbol("sc_default_stack_size", s.mkBVSort(mem.pointerBits()));
    auto access = [&](Term identity, Term active) {
      if (t.isFalse(active)) return;
      size_t index = syncRead(identity, t.bv(0, 64), active, trace.clock);
      auto &e = events.events[index];
      synchronizationInvalid.push_back(t.land(active,
          t.lnot(t.eq(e.value, t.bv(init ? 0 : 1, 64)))));
      if (init || destroy) {
        e.kind = concurrency::Event::RMW;
        e.readValue = e.value;
        e.value = t.bv(init ? 1 : 0, 64);
      }
    };
    if (init) {
      access(synchronizationObject(c, p, "pthread_attr_t", true, guard, st)->identity, guard);
    } else {
      // A shared pointer load is resolved only once SC reads are constrained.
      // Only the selected whole object participates in this operation.
      Term known = snapshot ? mem.equal(p, mem.null()) : t.boolean(false);
      for (const auto &attr : syncObjects) {
        if (attr.family != "pthread_attr_t") continue;
        Term match = t.land(t.eq(mem.object(p), attr.object),
                            t.eq(mem.offset(p), t.bv(0, mem.pointerBits())));
        if (t.isFalse(match)) continue;
        known = t.lor(known, t.land(match, mem.readable(st, p, attr.bytes)));
        access(attr.identity, t.land(guard, match));
      }
      synchronizationInvalid.push_back(t.land(guard, t.lnot(known)));
    }
    if (snapshot) return guard;
    if (get) {
      auto *ty = IntegerType::get(c.getContext(), mem.pointerBits());
      Term output = enc.value(c.getArgOperand(1));
      if (!privateAddress(output)) throw Unsupported("thread attribute output needs private storage");
      for (const auto &object : syncObjects)
        if (!threadProves(guard, t.lnot(t.eq(mem.object(output), object.object))))
          throw Unsupported("thread attribute output overlaps opaque storage");
      for (Term handle : threadHandles)
        if (!threadProves(guard, t.lnot(t.eq(mem.object(output), mem.object(handle)))))
          throw Unsupported("thread attribute output overlaps a pthread handle");
      accessChecks(c, guard, output, ty, st);
      Term size = defaultThreadStackSize;
      t.addConstraint(t.ule(t.bv(16384, mem.pointerBits()), size));
      mem.store(st, output, size, ty);
    } else if (!init && !destroy) {
      Term value = enc.value(c.getArgOperand(1));
      Term expected = name == "pthread_attr_setstacksize"
          ? defaultThreadStackSize
          : t.bv(0, value.width());
      if (!threadProves(guard, t.eq(value, expected)))
        throw Unsupported("nondefault or unproven thread attribute value");
    }
    enc.bind(&c, t.bv(0, 32));
    return guard;
  }

  // Linux mutex types are NORMAL (0), RECURSIVE (1) and ERRORCHECK (2).
  // A fourth state represents storage before init or after destroy.
  Term mutexAttribute(CallBase &c, StringRef name, Term guard, memory::State &st) {
    bool init = name == "pthread_mutexattr_init";
    bool set = name == "pthread_mutexattr_settype";
    bool get = name == "pthread_mutexattr_gettype";
    bool snapshot = name == "pthread_mutex_init";
    unsigned arg = snapshot ? 1 : 0;
    if (!c.getType()->isIntegerTy(32) || c.arg_size() != (snapshot && c.arg_size() == 4 ? 4u : set || get || snapshot ? 2u : 1u) ||
        !c.getArgOperand(arg)->getType()->isPointerTy() ||
        (set && !c.getArgOperand(1)->getType()->isIntegerTy(32)) ||
        (get && !c.getArgOperand(1)->getType()->isPointerTy()))
      throw Unsupported("invalid mutex attribute signature");
    Term p = enc.value(c.getArgOperand(arg));
    auto *attr = synchronizationObject(c, p, "pthread_mutexattr_t", init, guard, st);
    Term dead = t.bv(3, 64);
    size_t index = syncRead(attr->identity, dead, guard, trace.clock);
    auto &e = events.events[index];
    Term old = e.value;
    Term valid = t.eq(old, dead);
    if (!init) valid = t.lnot(valid);
    synchronizationInvalid.push_back(t.land(guard, t.lnot(valid)));
    if (snapshot) return t.extract(old, 1, 0);
    if (get) {
      Term output = enc.value(c.getArgOperand(1));
      auto *type = Type::getInt32Ty(c.getContext());
      sequentialMutexAccess(output, 4, guard);
      if (mutexOnly || privateAddress(output)) {
        accessChecks(c, guard, output, type, st);
        mem.store(st, output, t.extract(old, 31, 0), type);
      } else
        threadAccess(c, output, type, t.extract(old, 31, 0), true, guard, st);
      enc.bind(&c, t.bv(0, 32));
      return guard;
    }
    e.kind = concurrency::Event::RMW;
    e.readValue = old;
    e.value = init ? t.bv(0, 64) : dead;
    if (set) {
      Term kind = enc.value(c.getArgOperand(1));
      if (!threadProves(guard, t.ule(kind, t.bv(2, 32))))
        throw Unsupported("unsupported mutex type");
      e.value = t.zext(kind, 32);
    }
    enc.bind(&c, t.bv(0, 32));
    return guard;
  }


  // Resolve just the selected subobject, even for a large array. A byte
  // offset into padding or the middle of a mutex cannot name a lock.
  uint64_t syncExtent(Type *ty, uint64_t offset, StringRef family) {
    const auto &layout = mem.layout();
    while (offset < layout.getTypeAllocSize(ty).getFixedValue()) {
      if (ir::namedSyncType(ty, family))
        return offset ? 0 : layout.getTypeAllocSize(ty).getFixedValue();
      if (auto *array = dyn_cast<ArrayType>(ty)) {
        ty = array->getElementType();
        offset %= layout.getTypeAllocSize(ty).getFixedValue();
      } else if (auto *record = dyn_cast<StructType>(ty); record && !record->isPacked()) {
        const auto *fields = layout.getStructLayout(record);
        unsigned i = fields->getElementContainingOffset(offset);
        offset -= fields->getElementOffset(i);
        ty = record->getElementType(i);
      } else break;
    }
    return 0;
  }

  // A checked allocation may still be an ite between null and the
  // allocation. Require proof of the exact address now or in the SC audit.
  Term heapSyncPointer(Term p, Term guard, bool published) {
    if (threadHeap.empty() || (t.constant(mem.object(p)) && t.constant(mem.offset(p))))
      return p;
    auto offset = single(mem.offset(p), guard, true);
    if (offset)
      for (const auto &heap : threadHeap) {
        Term candidate = mem.advance(heap.pointer, t.bv(*offset, mem.pointerBits()));
        if (threadProves(guard, t.eq(p, candidate))) return candidate;
      }
    // A pointer loaded from shared memory has no fixed value until all
    // read-from constraints are available. Use a recorded pointer store as
    // a candidate only, and audit the actual address under the call guard.
    // This also covers a constant field displacement from the loaded base.
    if (published && threads) {
      auto it = pointerLoads.find(mem.object(p).id());
      if (it != pointerLoads.end()) {
        auto [loaded, stored] = it->second;
        Term ok, yes, no;
        if (t.choice(stored, ok, yes, no) && no == mem.null())
          stored = yes;
        Term candidate = t.substitute(p, loaded, stored);
        if (t.constant(mem.offset(candidate)) &&
            any_of(threadHeap, [&](const auto &h) {
              return mem.object(h.pointer) == mem.object(candidate);
            })) {
          synchronizationInvalid.push_back(t.land(guard, t.lnot(t.eq(p, candidate))));
          return candidate;
        }
      }
    }
    return p;
  }

  uint64_t heapSyncExtent(CallBase &call, Term p) {
    if (none_of(threadHeap, [&](const auto &h) { return mem.object(h.pointer) == mem.object(p); }))
      return 0;
    if (ir::calledFunction(call)->getName() == "__vereda_mutex_init" && call.arg_size() == 4) {
      auto *bytes = dyn_cast<ConstantInt>(call.getArgOperand(2));
      auto *alignment = dyn_cast<ConstantInt>(call.getArgOperand(3));
      if (bytes && alignment && alignment->getValue().isPowerOf2() &&
          t.isTrue(mem.aligned(p, alignment->getLimitedValue())))
        return bytes->getLimitedValue();
    }
    auto *extent = call.getMetadata("vereda.pthread-init-size");
    auto *align = call.getMetadata("vereda.pthread-init-align");
    if (!extent || !align || extent->getNumOperands() != 1 || align->getNumOperands() != 1)
      return 0;
    auto *bytes = mdconst::dyn_extract<ConstantInt>(extent->getOperand(0));
    auto *alignment = mdconst::dyn_extract<ConstantInt>(align->getOperand(0));
    if (!bytes || !alignment || !alignment->getValue().isPowerOf2() ||
        !t.isTrue(mem.aligned(p, alignment->getLimitedValue())))
      return 0;
    return bytes->getLimitedValue();
  }

  Term mutexCall(CallBase &c, StringRef name, Term guard, memory::State &st) {
    if (c.arg_empty() || !c.getArgOperand(0)->getType()->isPointerTy())
      throw Unsupported("invalid mutex signature");
    // Later operations already split over all registered mutex addresses.
    Term pointer = heapSyncPointer(enc.value(c.getArgOperand(0)), guard,
                                   name == "pthread_mutex_init");
    if (t.constant(mem.object(pointer)) && t.constant(mem.offset(pointer)))
      return resolvedMutexCall(c, name, pointer, guard, st);
    // Finite symbolic identities are split by pointer equality. Pointer
    // fields loaded through SC memory acquire their domain only when the
    // read-from constraints are complete. Audit the original call guard
    // then, including executions outside every candidate branch.
    SmallVector<Term, 4> candidates;
    Term domain = t.boolean(false);
    for (const GlobalVariable &g : c.getModule()->globals())
      if (ir::defaultMutex(g)) {
        Term p = mem.global(&g);
        candidates.push_back(p);
        domain = t.lor(domain, mem.equal(pointer, p));
      }
    // A finite heap array has an address domain independent of how many
    // initializers this unwind has visited. SC checks initialization for
    // each selected element, including elements outside that prefix.
    for (const auto &heap : threadHeap) {
      if (none_of(mutexRanges, [&](auto range) {
            return mem.object(range.first) == mem.object(heap.pointer);
          })) continue;
      auto *size = t.constant(mem.size(mem.object(heap.pointer)));
      uint64_t bytes = heapSyncExtent(c, heap.pointer);
      if (!size || !bytes || size->getLimitedValue() % bytes) continue;
      uint64_t count = size->getLimitedValue() / bytes;
      auto known = [&](const Term &x) { return enc.known(enc.facts, x); };
      auto offsets = t.range(enc.assuming(mem.offset(pointer)), known);
      uint64_t first = offsets ? offsets->lo / bytes : 0;
      uint64_t last = offsets ? std::min(count, offsets->hi / bytes + 1) : count;
      for (uint64_t i = first; i < last; ++i) {
        Term p = mem.advance(heap.pointer, t.bv(i * bytes, mem.pointerBits()));
        if (threadProves(guard, t.lnot(mem.equal(pointer, p)))) continue;
        if (none_of(mutexRanges, [&](auto range) { return range.first == p; }))
          mutexRanges.emplace_back(p, bytes);
      }
    }
    // Explicit initialization exposes additional addresses. SC still
    // checks that the selected lock was initialized on this execution.
    for (auto [p, bytes] : mutexRanges) {
      Term selected = mem.equal(pointer, p);
      if (t.isFalse(selected) || threadProves(guard, t.lnot(selected))) continue;
      candidates.push_back(p);
      domain = t.lor(domain, selected);
    }
    if (candidates.empty())
      throw Unsupported("mutex identity outside known mutex domain");
    synchronizationInvalid.push_back(t.land(guard, t.lnot(domain)));
    // Keep an out-of-domain execution alive so a later join or access
    // cannot hide it before the admission audit rejects it.
    Term continued = t.land(guard, t.lnot(domain)), result;
    for (Term p : candidates) {
      Term selected = mem.equal(pointer, p);
      continued = t.lor(continued, resolvedMutexCall(c, name, p, t.land(guard, selected), st));
      Term value = enc.value(&c);
      result = result ? t.ite(selected, value, result) : value;
    }
    enc.bind(&c, result);
    return continued;
  }

  Term resolvedMutexCall(CallBase &c, StringRef name, Term p, Term guard, memory::State &st) {
    bool init = name == "pthread_mutex_init";
    if (!c.getType()->isIntegerTy(32) || c.arg_size() != (init && ir::calledFunction(c)->getName() == "__vereda_mutex_init" ? 4u : init ? 2u : 1u) ||
        !c.getArgOperand(0)->getType()->isPointerTy() ||
        (init && !c.getArgOperand(1)->getType()->isPointerTy()))
      throw Unsupported("invalid mutex signature");
    Term initialType = t.bv(0, 2);
    if (init && !t.isTrue(mem.equal(enc.value(c.getArgOperand(1)), mem.null())))
      initialType = mutexAttribute(c, name, guard, st);
    const APInt *object = t.constant(mem.object(p)), *offset = t.constant(mem.offset(p));
    bool field = any_of(mutexRanges, [&](auto range) { return range.first == p; });
    if (!object || !offset)
      throw Unsupported("mutex identity needs a resolved mutex object");
    const GlobalVariable *global = nullptr;
    for (const GlobalVariable &g : c.getModule()->globals()) {
      Term base = mem.globalIfAny(&g);
      if (!base || mem.object(base) != mem.object(p)) continue;
      if (base == p && ir::defaultMutex(g)) {
        global = &g;
      } else if (!field && g.hasInitializer() && !g.isConstant() &&
                 !g.isThreadLocal() && !g.isExternallyInitialized() && !ir::globalMutex(g)) {
        if (uint64_t bytes = syncExtent(g.getValueType(), offset->getZExtValue(), "pthread_mutex_t")) {
          mutexRanges.emplace_back(p, bytes);
          field = true;
        }
      }
      if (!global && !field)
        throw Unsupported("mutex needs a default static initializer or a mutex subobject");
      break;
    }
    if (init && !field && !global)
      if (uint64_t bytes = heapSyncExtent(c, p)) {
        mutexRanges.emplace_back(p, bytes);
        field = true;
      }
    if (!field && !offset->isZero())
      throw Unsupported("mutex identity needs a resolved mutex object");
    auto *local = dyn_cast<AllocaInst>(getUnderlyingObject(c.getArgOperand(0)));
    if (field) {
      fieldUses.push_back({p, guard, trace.clock});
    } else if (!global && (!local || !mutexType(local->getAllocatedType()) || !privateAddress(p) || !init)) {
      // Later operations on a dynamically initialized private mutex are
      // recognized by object identity even through helper arguments.
      if (none_of(mutexObjects, [&](auto pair) { return pair.first == p; }))
        throw Unsupported("mutex needs initialized live storage");
    }
    uint64_t bytes = global ? mem.layout().getTypeAllocSize(global->getValueType()).getFixedValue()
                            : local && !field ? mem.layout().getTypeAllocSize(local->getAllocatedType()).getFixedValue() : 0;
    // Private fields use the current byte-state lifetime. Shared fields
    // are audited against SC clocks after all threads have been walked.
    if (field && (mutexOnly || privateAddress(p)))
      for (auto range : mutexRanges)
        if (range.first == p) bytes = range.second;
    if (bytes && !threadProves(guard, mem.readable(st, p, bytes)))
      throw Unsupported("mutex storage is not live");
    auto found = llvm::find_if(mutexObjects, [&](auto pair) { return pair.first == p; });
    Term identity;
    if (found == mutexObjects.end()) {
      identity = t.symbol("sc_mutex_" + std::to_string(mutexObjects.size()), s.mkBVSort(64));
      mutexObjects.emplace_back(p, identity);
    } else identity = found->second;
    auto certificate = llvm::find_if(mutexCertificates, [&](const auto &cert) {
      return cert.thread == trace.thread && cert.identity == identity;
    });
    if (certificate == mutexCertificates.end()) {
      mutexCertificates.push_back({trace.thread, identity, t.boolean(false), t.boolean(false)});
      certificate = std::prev(mutexCertificates.end());
    }
    size_t index = syncRead(identity, t.bv(global ? 0 : uint64_t(-1), 64), guard, trace.clock);
    auto &e = events.events[index];
    // Keep the original owner-only encoding for programs without typed
    // mutexes. Otherwise store type, recursion depth and owner in one RMW.
    bool typed = c.getModule()->getFunction("pthread_mutexattr_settype");
    Term old = e.value, zero = t.bv(0, 64), mine = t.bv(trace.thread + 1, 64);
    Term free = t.eq(old, zero), self = t.eq(old, mine);
    Term recursive = t.boolean(false), checked = t.boolean(false);
    Term acquire = mine, release = zero;
    if (typed) {
      Term kind = t.extract(old, 63, 62), depth = t.extract(old, 61, 30);
      Term owner = t.extract(old, 29, 0), me = t.bv(trace.thread + 1, 30);
      free = t.eq(owner, t.bv(0, 30));
      self = t.eq(owner, me);
      recursive = t.eq(kind, t.bv(1, 2));
      checked = t.eq(kind, t.bv(2, 2));
      acquire = t.concat(kind, t.concat(t.add(depth, t.bv(1, 32)), me));
      release = t.ite(t.eq(depth, t.bv(1, 32)), t.concat(kind, t.bv(0, 62)),
                      t.sub(old, t.bv(1ULL << 30, 64)));
    }
    Term available = t.lor(free, t.land(self, recursive));
    Term denied = t.land(t.lnot(self), t.lor(recursive, checked));
    Term deadlock = t.land(self, checked);
    Term valid = t.boolean(true);
    if (!init && !global && !threadProves(guard, certificate->initialized))
      valid = t.lnot(t.eq(old, t.bv(uint64_t(-1), 64)));
    bool destroy = name == "pthread_mutex_destroy";
    if (destroy) valid = free;
    bool unlock = name == "pthread_mutex_unlock";
    bool owns = unlock && !typed && threadProves(guard, certificate->held);
    // The condition wait wrapper assumes a successful release. Reject
    // non-owner waits instead of silently swallowing their EPERM.
    if (unlock && c.getFunction()->getName() == "pthread_cond_wait")
      denied = t.boolean(false);
    // An ownership certificate also proves initialization. A certified
    // release is a pure write, with no old owner to constrain.
    if (unlock) valid = owns ? t.boolean(true) : t.lor(self, denied);
    if (!init) synchronizationInvalid.push_back(t.land(guard, t.lnot(valid)));
    e.kind = concurrency::Event::RMW;
    e.readValue = old;
    if (destroy) {
      // Keep destruction observable even when the mutex is busy. The
      // admission check rejects that execution and any later use.
      e.kind = concurrency::Event::Read;
      mutexDestructions.push_back(index);
    } else if (init || owns) {
      // Initialization is checked to be first. A local prefix certificate
      // proves ownership at a matching unlock, so neither needs a read.
      e.kind = concurrency::Event::Write;
      e.value = t.concat(initialType, t.bv(0, 62));
    } else if (unlock) {
      e.value = typed ? t.ite(self, release, old) : zero;
    } else if (name == "pthread_mutex_lock") {
      // A blocked acquisition cannot continue.
      Term acquired = t.land(guard, t.land(valid, available));
      if (field || typed || mutexOnly) {
        // A blocked prefix must still read the initialization state and
        // type, which decide whether the call blocks or returns an error.
        e.value = t.ite(available, acquire, old);
      } else {
        e.guard = acquired;
        e.value = t.bv(trace.thread + 1, 64);
      }
      if (opts.deadlockCheck)
        lockWaits.push_back({trace.thread, identity, t.land(guard, t.lnot(t.lor(acquired, deadlock))), &c});
    } else {
      e.value = t.ite(available, acquire, old);
    }
    mutexUses.push_back({index, init});
    if (name == "pthread_mutex_lock") acquisitions.insert(index);
    if (owns) releases.insert(index);
    mutexAttempts.push_back({identity, guard, trace.clock});
    Term result = t.bv(0, 32);
    if (name == "pthread_mutex_trylock")
      result = t.ite(available, result, t.bv(16, 32)); // Linux EBUSY
    if (name == "pthread_mutex_lock") {
      if (mutexOnly && opts.property == Property::Termination) {
        static const char blockedMutex = 0;
        claim(checks::Property::NonTermination, ir::location(c),
              "single thread blocked in pthread_mutex_lock", "", 0,
              t.land(guard, t.land(valid, t.lnot(t.lor(available, deadlock)))),
              {&c, &blockedMutex});
      }
      result = t.ite(deadlock, t.bv(35, 32), result); // Linux EDEADLK
      valid = t.land(valid, t.lor(available, deadlock));
    }
    if (unlock) result = t.ite(denied, t.bv(1, 32), result); // Linux EPERM
    enc.bind(&c, result);
    if (init) certificate->initialized = t.lor(certificate->initialized, guard);
    else if (unlock) {
      Term retained = typed ? t.land(self, t.ugt(t.extract(old, 61, 30), t.bv(1, 32))) : t.boolean(false);
      certificate->held = t.ite(guard, retained, certificate->held);
    } else if (!destroy)
      certificate->held = t.lor(certificate->held, t.land(guard, t.land(valid, available)));
    return t.land(guard, valid);
  }

  // A read-write lock state is 0 when free, the reader count while read
  // locked, and 2^32 plus the owner while write locked. A thread may hold
  // one lock of either kind, so a local certificate decides each unlock.
  // POSIX leaves unspecified whether a reader waits for a blocked writer;
  // readers here wait only for a holder.
  Term rwlockCall(CallBase &c, StringRef name, Term guard) {
    if (opts.deadlockCheck)
      throw Unsupported("deadlock checking supports mutexes and joins only");
    if (!is_contained<StringRef>({"pthread_rwlock_rdlock", "pthread_rwlock_wrlock",
                                  "pthread_rwlock_unlock"}, name) ||
        c.arg_size() != 1 || !c.getArgOperand(0)->getType()->isPointerTy() ||
        !c.getType()->isIntegerTy(32))
      throw Unsupported("unsupported rwlock operation " + name.str());
    Term p = enc.value(c.getArgOperand(0));
    const GlobalVariable *global = nullptr;
    for (const GlobalVariable &g : c.getModule()->globals())
      if (mem.globalIfAny(&g) == p) global = &g;
    if (!global || !global->hasInitializer() || !global->getInitializer()->isNullValue() ||
        global->isConstant() || global->isThreadLocal() || global->isExternallyInitialized() ||
        !ir::globalMutex(*global, "pthread_rwlock_t"))
      throw Unsupported("rwlock needs a default static initializer");
    auto found = llvm::find_if(syncObjects, [&](const auto &o) { return o.object == mem.object(p); });
    if (found == syncObjects.end()) {
      for (const auto &event : events.events)
        if (event.object == p)
          throw Unsupported("raw synchronization storage access before first operation");
      Term identity = t.symbol("sc_posix_" + std::to_string(syncObjects.size()), s.mkBVSort(64));
      syncObjects.push_back({mem.object(p), identity, "pthread_rwlock_t", {},
          mem.layout().getTypeAllocSize(global->getValueType()).getFixedValue()});
      found = std::prev(syncObjects.end());
    }
    if (found->family != "pthread_rwlock_t")
      throw Unsupported("overlapping synchronization object types");
    Term identity = found->identity;
    auto cert = llvm::find_if(rwlockCertificates, [&](const auto &r) {
      return r.thread == trace.thread && r.identity == identity;
    });
    if (cert == rwlockCertificates.end()) {
      rwlockCertificates.push_back({trace.thread, identity, t.boolean(false), t.boolean(false)});
      cert = std::prev(rwlockCertificates.end());
    }
    enc.bind(&c, t.bv(0, 32));
    size_t index = syncRead(identity, t.bv(0, 64), guard, trace.clock);
    auto &e = events.events[index];
    Term old = e.value;
    e.kind = concurrency::Event::RMW;
    e.readValue = old;
    if (name == "pthread_rwlock_unlock") {
      bool write = threadProves(guard, cert->write);
      if (!write && !threadProves(guard, cert->read))
        throw Unsupported("rwlock unlock needs a locally held lock");
      // The owner's write lock excludes every other transition.
      if (write) e.kind = concurrency::Event::Write;
      e.value = write ? t.bv(0, 64) : t.sub(old, t.bv(1, 64));
      Term &held = write ? cert->write : cert->read;
      held = t.land(held, t.lnot(guard));
      return guard;
    }
    // Relocking is undefined for a writer and unsupported for a reader.
    synchronizationInvalid.push_back(t.land(guard, t.lor(cert->read, cert->write)));
    bool write = name == "pthread_rwlock_wrlock";
    Term writer = t.bv(uint64_t(1) << 32, 64);
    // Only successful acquisitions are events, as for mutexes.
    e.guard = t.land(guard, write ? t.eq(old, t.bv(0, 64)) : t.ult(old, writer));
    e.value = write ? t.add(writer, t.bv(trace.thread, 64)) : t.add(old, t.bv(1, 64));
    Term &held = write ? cert->write : cert->read;
    held = t.lor(held, e.guard);
    return e.guard;
  }

  // An SC load can select a condition field in a published record. Keep
  // the per-object events concrete, as for mutexes, but give the whole
  // wait one ticket across the release and reacquisition of its mutex.
  Term conditionUse(CallBase &c, StringRef name, Term pointer, Term guard, memory::State &st) {
    pointer = heapSyncPointer(pointer, guard, true);
    bool resume = name == "__vereda_sync_cond_resume";
    Term covered = t.boolean(false), continued = t.boolean(false);
    auto visit = [&](Term address, Term active) {
      auto *object = synchronizationObject(c, address, "pthread_cond_t", false, active, st);
      if (resume) return;
      Term initial = t.bv(object->field ? uint64_t(-1) : 0, 64);
      size_t index = syncRead(object->identity, initial, active, trace.clock);
      auto &e = events.events[index];
      Term valid = t.eq(e.value, t.bv(0, 64));
      synchronizationInvalid.push_back(t.land(active, t.lnot(valid)));
      continued = t.lor(continued, t.land(active, valid));
      if (name == "pthread_cond_destroy") {
        e.kind = concurrency::Event::RMW;
        e.readValue = e.value;
        e.value = t.bv(uint64_t(-1), 64);
        condDestructions.emplace_back(index, address);
      }
      syncUses.push_back({index, false});
    };
    if (t.constant(mem.object(pointer)) && t.constant(mem.offset(pointer))) {
      visit(pointer, guard);
    } else {
      // Check the full call guard once the SC read sources are known.
      // A missing target must remain reachable for the admission audit.
      for (const auto &object : syncObjects) {
        if (object.family != "pthread_cond_t" || !object.field) continue;
        Term selected = mem.equal(pointer, object.field);
        if (t.isFalse(selected)) continue;
        covered = t.lor(covered, selected);
        visit(object.field, t.land(guard, selected));
      }
      Term outside = t.land(guard, t.lnot(covered));
      synchronizationInvalid.push_back(outside);
      continued = t.lor(continued, outside);
    }
    if (resume) {
      const APInt *ticket = t.constant(enc.value(c.getArgOperand(1)));
      if (!ticket || ticket->getLimitedValue() >= condWaits.size())
        throw Unsupported("invalid condition wait occurrence");
      auto &wait = condWaits[ticket->getLimitedValue()];
      if (wait.thread != trace.thread)
        throw Unsupported("invalid condition wait completion");
      synchronizationInvalid.push_back(t.land(guard, t.lnot(mem.equal(wait.pointer, pointer))));
      wait.end = trace.clock;
      wait.completed = guard;
      enc.bind(&c, t.bv(0, 32));
      return guard;
    }
    Term result = t.bv(0, 32);
    if (name == "__vereda_sync_cond_check") {
      bool timed = any_of(callStack, [](const Caller &caller) {
        auto *f = ir::calledFunction(*caller.state.call);
        return f && f->getName() == "pthread_cond_timedwait";
      });
      if (mutexOnly && opts.property == Property::Termination && !timed) {
        static const char blockedCondition = 0;
        claim(checks::Property::NonTermination, ir::location(c),
              "single thread may remain blocked in pthread_cond_wait", "", 0,
              continued, {&c, &blockedCondition});
      }
      // Only the innermost cycle can repeat this wait on a spurious
      // return. Once its predicate succeeds, enclosing loops make a
      // separate transition and need their own ordinary coverage check.
      auto containingLoop = [&](const Instruction *site) {
        auto &fi = info(*const_cast<Function *>(site->getFunction()));
        return fi.li.getLoopFor(site->getParent());
      };
      Loop *cycle = containingLoop(&c);
      for (const Caller &caller : reverse(callStack)) {
        if (cycle)
          break;
        cycle = containingLoop(caller.state.call);
      }
      if (cycle) {
        Function &f = *cycle->getHeader()->getParent();
        if (!isa<SCEVConstant>(loopsFor(info(f), f).scev().getConstantMaxBackedgeTakenCount(cycle)))
          conditionWaitLoops.insert(cycle);
      }
      Term mutex = enc.value(c.getArgOperand(1));
      result = t.bv(condWaits.size(), 32);
      condWaits.push_back({pointer, mutex, guard, trace.clock, {}, t.boolean(false), trace.thread});
    }
    // Spurious wakeups permit the same finite prefixes as a notification.
    enc.bind(&c, result);
    return continued;
  }

  // Opaque POSIX objects use the same SC state namespace as mutexes.
  // Invalid uses are admission obligations, never assumptions of validity.
  Term otherSyncCall(CallBase &c, StringRef name, Term guard, memory::State &st) {
    if (opts.deadlockCheck)
      throw Unsupported("deadlock checking supports mutexes and joins only");
    if (c.arg_empty() || !c.getArgOperand(0)->getType()->isPointerTy() ||
        !c.getType()->isIntegerTy(32))
      throw Unsupported("invalid synchronization signature");
    if (name == "__vereda_sync_cond_timeout") {
      Term p = enc.value(c.getArgOperand(0));
      Type *storage = nullptr;
      bool readable = privateAddress(p);
      for (const GlobalVariable &g : c.getModule()->globals())
        if (mem.globalIfAny(&g) == p && g.isConstant()) {
          storage = g.getValueType(); readable = true;
        }
      if (!storage)
        for (const Function &f : *c.getModule())
          for (const Instruction &i : instructions(f))
            if (auto *a = dyn_cast<AllocaInst>(&i); a && enc.bound(a) == p)
              storage = a->getAllocatedType();
      auto *type = dyn_cast_or_null<StructType>(storage);
      if (!readable || !type || !ir::namedSyncType(type, "timespec") ||
          type->getNumElements() != 2 || !type->getElementType(1)->isIntegerTy() ||
          !threadProves(guard, mem.readable(st, p, mem.layout().getTypeAllocSize(type).getFixedValue())))
        throw Unsupported("condition deadline needs live private or immutable timespec storage");
      uint64_t offset = mem.layout().getStructLayout(type)->getElementOffset(1);
      Term ns = mem.load(st, mem.advance(p, t.bv(offset, mem.pointerBits())), type->getElementType(1));
      if (!threadProves(guard, t.ult(ns, t.bv(1000000000, ns.width()))))
        throw Unsupported("condition deadline needs valid nanoseconds");
      enc.bind(&c, t.bv(0, 32));
      return guard;
    }
    bool sem = name.starts_with("sem_");
    bool cond = name.contains("cond");
    bool once = name.contains("once");
    bool barrier = name.contains("barrier");
    bool init = name.ends_with("_init");
    bool resume = name == "__vereda_sync_barrier_resume";
    bool condStart = name == "__vereda_sync_cond_check";
    bool condResume = name == "__vereda_sync_cond_resume";
    if (!sem && !cond && !once && !barrier)
      throw Unsupported("unsupported synchronization operation");
    if (!is_contained<StringRef>({"sem_init", "sem_wait", "sem_trywait", "sem_post",
        "pthread_cond_init", "pthread_cond_signal", "pthread_cond_broadcast", "pthread_cond_destroy",
        "__vereda_sync_cond_check", "__vereda_sync_cond_resume", "__vereda_sync_once_enter", "__vereda_sync_once_done",
        "__vereda_sync_barrier_init", "__vereda_sync_barrier_arrive",
        "__vereda_sync_barrier_resume", "__vereda_sync_barrier_destroy"}, name))
      throw Unsupported("unsupported synchronization operation " + name.str());
    unsigned args = init ? (cond ? 2 : 3) : (resume || condStart || condResume) ? 2 : 1;
    if (c.arg_size() != args ||
        (condStart && !c.getArgOperand(1)->getType()->isPointerTy()) ||
        (init && !sem && !threadProves(guard, mem.equal(enc.value(c.getArgOperand(1)), mem.null()))) ||
        (init && sem && !threadProves(guard, t.eq(enc.value(c.getArgOperand(1)), t.bv(0, 32)))))
      throw Unsupported("synchronization attributes or signature");
    Term pointer = enc.value(c.getArgOperand(0));
    if (cond && !init)
      return conditionUse(c, name, pointer, guard, st);
    StringRef family = sem ? "sem_t" : cond ? "pthread_cond_t" : once ? "once" : "pthread_barrier_t";
    // Preserve the existing checked-allocation resolution before deciding
    // whether this call needs whole-object candidate selection.
    if (cond) pointer = heapSyncPointer(pointer, guard, true);
    if (t.constant(mem.object(pointer)) && t.constant(mem.offset(pointer)))
      return resolvedOtherSyncCall(c, name, pointer, family, guard, st);

    // Discover whole objects without guessing an integer storage role from
    // its initializer. LLVM erases pthread_once_t to i32; retain that role
    // from its source typedef when discovering previously unused controls.
    SmallVector<Term, 4> candidates;
    auto add = [&](Term p) {
      if (p && !is_contained(candidates, p)) candidates.push_back(p);
    };
    for (const auto &object : syncObjects)
      if (object.family == family && !object.field)
        add(mem.ptr(object.object, t.bv(0, mem.pointerBits())));
    auto eligible = [&](Value *value, Type *type) {
      if (!once) return ir::namedSyncType(type, family);
      if (!onceType(type)) return false;
      const auto *named = namedObject(value);
      const DIType *debug = named ? named->type : nullptr;
      while (debug) {
        if (debug->getName() == "pthread_once_t" || debug->getName() == "once_flag") return true;
        auto *derived = dyn_cast<DIDerivedType>(debug);
        if (!derived) break;
        debug = derived->getBaseType();
      }
      return false;
    };
    for (GlobalVariable &g : c.getModule()->globals())
      if (eligible(&g, g.getValueType()) && g.hasInitializer() &&
          g.getInitializer()->isNullValue() && !g.isConstant() &&
          !g.isThreadLocal() && !g.isExternallyInitialized())
        add(mem.global(&g));
    for (const Function &f : *c.getModule())
      for (const Instruction &i : instructions(f))
        if (auto *a = dyn_cast<AllocaInst>(&i); a && enc.bound(a) &&
            eligible(const_cast<AllocaInst *>(a), a->getAllocatedType()))
          add(enc.bound(a));
    Term domain = t.boolean(false), continued, result;
    for (Term p : candidates) domain = t.lor(domain, mem.equal(pointer, p));
    Term outside = t.land(guard, t.lnot(domain));
    synchronizationInvalid.push_back(outside);
    continued = outside;
    for (Term p : candidates) {
      Term selected = mem.equal(pointer, p), active = t.land(guard, selected);
      if (t.isFalse(active)) continue;
      continued = t.lor(continued,
          resolvedOtherSyncCall(c, name, p, family, active, st));
      Term value = enc.value(&c);
      result = result ? t.ite(selected, value, result) : value;
    }
    enc.bind(&c, result ? result : t.bv(0, 32));
    return continued;
  }

  Term resolvedOtherSyncCall(CallBase &c, StringRef name, Term pointer,
                            StringRef family, Term guard, memory::State &st) {
    bool once = family == "once", cond = family == "pthread_cond_t";
    bool sem = family == "sem_t", barrier = family == "pthread_barrier_t";
    bool init = name.ends_with("_init");
    bool resume = name == "__vereda_sync_barrier_resume";
    auto *found = synchronizationObject(c, pointer, family, init, guard, st);
    Term identity = found->identity;
    if (barrier && init) {
      Term count = enc.value(c.getArgOperand(2));
      if (count.width() != 32 || !threadProves(guard, t.sgt(count, t.bv(0, 32))))
        throw Unsupported("barrier needs a positive count");
      if (found->count && found->count != count)
        throw Unsupported("barrier count changes");
      found->count = count;
    }
    if (barrier && !found->count)
      throw Unsupported("barrier needs initialization before construction of waits");
    if (resume) {
      Term ticket = enc.value(c.getArgOperand(1));
      Term complete = enc.fresh(Type::getInt1Ty(c.getContext()), "sc_barrier_complete");
      Term choice = enc.fresh(Type::getInt32Ty(c.getContext()), "sc_barrier_serial");
      barrierResumes.push_back({identity, ticket, t.land(guard, complete), trace.clock, choice, found->count});
      threadRequire(t.land(guard, complete), t.ult(choice, found->count));
      Term serial = t.eq(t.urem(ticket, found->count), choice);
      enc.bind(&c, t.ite(serial, t.bv(uint32_t(-1), 32), t.bv(0, 32)));
      return t.land(guard, complete);
    }
    size_t index = syncRead(identity, t.bv(((cond && !found->field) || once) ? 0 : uint64_t(-1), 64), guard, trace.clock);
    auto &e = events.events[index];
    Term old = e.value, valid = t.boolean(true), result = t.bv(0, 32);
    if (init) {
      e.kind = concurrency::Event::Write;
      e.value = sem ? t.zext(enc.value(c.getArgOperand(2)), 32) : t.bv(0, 64);
      if (sem) valid = t.ule(e.value, t.bv(INT32_MAX, 64));
    } else if (once) {
      e.kind = concurrency::Event::RMW;
      e.readValue = old;
      if (name.ends_with("_enter")) {
        valid = t.lnot(t.eq(old, t.bv(1, 64)));
        e.guard = t.land(guard, valid);
        e.value = t.ite(t.eq(old, t.bv(0, 64)), t.bv(1, 64), old);
        result = t.ite(t.eq(old, t.bv(0, 64)), t.bv(1, 32), t.bv(0, 32));
      } else {
        e.value = t.bv(2, 64);
      }
    } else {
      valid = t.lnot(t.eq(old, t.bv(uint64_t(-1), 64)));
      synchronizationInvalid.push_back(t.land(guard, t.lnot(valid)));
      e.kind = concurrency::Event::RMW;
      e.readValue = old;
      if (name == "__vereda_sync_barrier_destroy") {
        // No thread may be blocked: every arrival so far completed its
        // group. Marking the state uninitialized rejects any later wait
        // or destruction; a later init conflicts with the earlier uses.
        valid = t.land(valid, t.eq(t.urem(t.extract(old, 31, 0), found->count), t.bv(0, 32)));
        synchronizationInvalid.push_back(t.land(guard, t.lnot(valid)));
        e.value = t.bv(uint64_t(-1), 64);
      } else if (barrier) {
        synchronizationInvalid.push_back(t.land(guard, t.ule(t.bv(UINT32_MAX, 64), old)));
        e.value = t.add(old, t.bv(1, 64));
        result = t.extract(old, 31, 0);
        barrierArrivals.push_back(index);
      } else if (name == "sem_post") {
        synchronizationInvalid.push_back(t.land(guard, t.eq(old, t.bv(INT32_MAX, 64))));
        e.value = t.add(old, t.bv(1, 64));
      } else {
        Term available = t.ult(t.bv(0, 64), old);
        e.value = t.ite(available, t.sub(old, t.bv(1, 64)), old);
        if (name == "sem_wait") {
          valid = t.land(valid, available);
          // Observe even a blocked attempt for initialization admission.
          // Only the successful decrement is an indivisible transition.
          auto completing = e;
          completing.guard = t.land(guard, valid);
          e.kind = concurrency::Event::Read;
          e.value = old;
          events.events.push_back(completing);
        } else result = t.ite(available, t.bv(0, 32), t.bv(uint32_t(-1), 32));
      }
    }
    if (init) synchronizationInvalid.push_back(t.land(guard, t.lnot(valid)));
    syncUses.push_back({index, init});
    enc.bind(&c, result);
    return t.land(guard, valid);
  }

  struct ThreadStack {
    Term pointer, guard, clock;
    unsigned owner;
    SmallVector<std::pair<Term, Term>, 2> ends;
    Term rooted = {};
  };
  DenseSet<const AllocaInst *> sharedSites;
  std::vector<ThreadStack> sharedStack;
  // A concrete access can skip other concrete objects. Keep the complete
  // original order whenever either side may denote more than one object.
  struct ObjectIndex {
    DenseMap<const void *, SmallVector<size_t, 1>> byId;
    SmallVector<size_t> all;
    bool symbolic = false;
    void add(Term id, bool concrete) {
      symbolic |= !concrete;
      size_t i = all.size();
      all.push_back(i);
      byId[id.id()].push_back(i);
    }
    ArrayRef<size_t> candidates(const void *id) const {
      if (!id || symbolic) return all;
      auto it = byId.find(id);
      if (it == byId.end()) return {};
      return it->second;
    }
  };
  ObjectIndex stackIndex;
  std::vector<std::pair<Term, uint64_t>> mutexRanges, stackConditions;

  // Walk publication sources before any initializer is encoded.
  // Missing a source is conservative. Each actual publication still has to
  // name an admitted object, including after a pointer load or indirect call.
  void findSharedLocals(llvm::Module &m) {
    SmallVector<const Value *, 16> work;
    // Globals are publication roots even when a callback receives null.
    // This only selects allocation sites: dynamic object offsets and lifetime
    // guards are still checked by the threaded memory admission machinery.
    for (GlobalVariable &global : m.globals()) {
      work.push_back(&global);
      if (global.hasInitializer() && global.getInitializer()->getType()->isPointerTy())
        work.push_back(global.getInitializer());
    }
    DenseMap<const Value *, SmallVector<const Value *, 4>> storedPointers;
    for (Function &fn : m)
      for (Instruction &i : instructions(fn))
        if (auto *store = dyn_cast<StoreInst>(&i);
            store && store->getValueOperand()->getType()->isPointerTy())
          storedPointers[getUnderlyingObject(store->getPointerOperand())].push_back(
              store->getValueOperand());
    for (Function &fn : m)
      for (Instruction &i : instructions(fn))
        if (auto *call = dyn_cast<CallBase>(&i); call && call->arg_size() == 4 &&
            ir::calledFunction(*call) == m.getFunction("pthread_create"))
          work.push_back(call->getArgOperand(3));
    SmallPtrSet<const Value *, 32> seen;
    while (!work.empty()) {
      const Value *v = work.pop_back_val();
      // A null worker argument has no use list in LLVM 23.
      if (!v->hasUseList() || !seen.insert(v).second) continue;
      // All fields may publish pointers. Keeping this closure at object
      // granularity overapproximates aliases without discarding the offsets
      // on the pointers that will actually be encoded.
      const Value *root = getUnderlyingObject(v);
      for (const Value *source : storedPointers.lookup(root)) work.push_back(source);
      if (root != v) work.push_back(root);
      if (auto *load = dyn_cast<LoadInst>(v)) {
        // Publishing a loaded pointer publishes its pointee, not the cell
        // containing it. Follow values stored in that cell without marking
        // its address shared (notably a private pthread_join result slot).
        for (const Value *source :
             storedPointers.lookup(getUnderlyingObject(load->getPointerOperand())))
          work.push_back(source);
      }
      for (const User *user : v->users()) {
        if (isa<GetElementPtrInst, BitCastInst, FreezeInst>(user)) work.push_back(user);
        if (auto *call = dyn_cast<CallBase>(user))
          if (const Function *f = ir::calledFunction(*call); f && !f->isDeclaration())
            for (unsigned n = 0; n < call->arg_size() && n < f->arg_size(); ++n)
              if (call->getArgOperand(n) == v) work.push_back(f->getArg(n));
      }
      if (auto *a = dyn_cast<AllocaInst>(v))
        sharedSites.insert(a);
      else if (auto *arg = dyn_cast<Argument>(v)) {
        for (const User *user : arg->getParent()->users())
          if (auto *call = dyn_cast<CallBase>(user);
              call && ir::calledFunction(*call) == arg->getParent() &&
              arg->getArgNo() < call->arg_size())
            work.push_back(call->getArgOperand(arg->getArgNo()));
      } else if (isa<PHINode, SelectInst, GetElementPtrInst, BitCastInst, FreezeInst>(v)) {
        for (const Value *operand : cast<Instruction>(v)->operands())
          if (operand->getType()->isPointerTy()) work.push_back(operand);
      }
    }
  }

  // The LLVM layout fixes each opaque synchronization extent independently of the
  // pointer used to reach it. Keep the rest of a record in byte memory.
  void collectSyncFields(Type *ty, Term p) {
    if (mutexType(ty)) {
      mutexRanges.emplace_back(p, mem.layout().getTypeAllocSize(ty).getFixedValue());
    } else if (ir::namedSyncType(ty, "pthread_cond_t")) {
      stackConditions.emplace_back(p, mem.layout().getTypeAllocSize(ty).getFixedValue());
    } else if (auto *record = dyn_cast<StructType>(ty)) {
      auto *layout = mem.layout().getStructLayout(record);
      for (unsigned i = 0; i < record->getNumElements(); ++i)
        collectSyncFields(record->getElementType(i),
            mem.advance(p, t.bv(layout->getElementOffset(i), mem.pointerBits())));
    }
  }

  Term stackLive(const ThreadStack &local, Term clock) {
    Term live = t.land(local.guard, t.ult(local.clock, clock));
    for (auto [guard, end] : local.ends)
      live = t.land(live, t.lor(t.lnot(guard), t.ult(clock, end)));
    return live;
  }

  void endStack(Term p, Term guard) {
    auto it = stackIndex.byId.find(mem.object(p).id());
    if (it == stackIndex.byId.end()) return;
    for (size_t i : it->second)
      if (sharedStack[i].pointer == p)
        sharedStack[i].ends.emplace_back(guard, trace.clock);
  }

  void threadAccessCheck(Instruction &i, Term p, uint64_t n, bool write, Term guard) {
    Term invalid;
    if (opts.property == Property::ValidMemSafety) {
      invalid = enc.fresh(Type::getInt1Ty(i.getContext()), "sc_invalid_access");
      assertion(i, t.land(guard, invalid), "dereference failure: invalid shared access", "",
                &threadMemoryAdmission, checks::Property::InvalidPointer);
    }
    threadMemoryAdmission.push_back({p, guard, trace.clock, n, write, invalid});
    auto &access = threadMemoryAdmission.back();
    access.inst = &i;
    if (opts.dataRaceCheck) {
      access.event = currentEvent;
      if (i.isAtomic() || atomicBalanced) {
        access.atomic = t.boolean(i.isAtomic() || atomicDepth.lookup(&i) ||
            any_of(callStack, [&](const Caller &c) { return atomicDepth.lookup(c.state.call); }));
      } else {
        // Split or path-dependent regions use the verifier lock. Observe
        // its owner here instead of only checking permission to execute.
        auto &gate = events.events[atomicGate];
        gate.kind = concurrency::Event::Read;
        access.atomic = t.eq(t.extract(gate.value, 63, 32), t.bv(trace.thread + 1, 32));
        threadRequire(gate.guard, t.lor(access.atomic, t.eq(gate.value, t.bv(0, 64))));
      }
      // Use only locally proved ownership. Conditional acquisitions still
      // participate in the full SC check if this filter cannot settle them.
      for (const auto &cert : mutexCertificates)
        if (cert.thread == trace.thread && !t.isFalse(cert.held) && threadProves(guard, cert.held))
          access.locks.push_back(cert.identity);
    }
  }

  // Identify stack objects whose only writers are the entry thread's
  // initializers. Follow the address through ordinary helpers and through
  // pthread_create, but do not allow a store or an escape through a callee.
  bool publishedConstant(const AllocaInst &a) {
    if (a.getFunction() != threadMain || !a.isStaticAlloca() ||
        statics.observation->intToPtr)
      return false;
    SmallVector<const Value *, 16> work{&a};
    SmallPtrSet<const Value *, 16> seen;
    SmallVector<const StoreInst *, 8> stores;
    SmallVector<const CallBase *, 4> creates;
    while (!work.empty()) {
      auto *v = work.pop_back_val();
      if (!seen.insert(v).second) continue;
      for (const Use &use : v->uses()) {
        const User *u = use.getUser();
        if (isa<LoadInst>(u)) continue;
        if (isa<GetElementPtrInst, BitCastInst>(u)) {
          work.push_back(u);
          continue;
        }
        if (auto *store = dyn_cast<StoreInst>(u)) {
          if (use.getOperandNo() != StoreInst::getPointerOperandIndex() ||
              getUnderlyingObject(store->getPointerOperand()) != &a)
            return false;
          stores.push_back(store);
          continue;
        }
        auto *call = dyn_cast<CallBase>(u);
        auto *fn = call ? ir::calledFunction(*call) : nullptr;
        if (call && marksOnly(call)) continue;
        if (!fn || !call->isArgOperand(&use)) return false;
        unsigned index = call->getArgOperandNo(&use);
        if (fn->isDeclaration() && fn->getName() == "pthread_create") {
          if (index != 3 || call->getFunction() != threadMain) return false;
          creates.push_back(call);
          fn = dyn_cast<Function>(call->getArgOperand(2)->stripPointerCasts());
          index = 0;
        }
        if (!fn || fn->isDeclaration() || index >= fn->arg_size() ||
            !fn->getArg(index)->getType()->isPointerTy())
          return false;
        work.push_back(fn->getArg(index));
      }
    }
    if (creates.empty() || stores.empty()) return false;
    for (auto *create : creates)
      for (auto *store : stores)
        if (isPotentiallyReachable(create, store)) return false;
    return true;
  }

  DenseSet<const void *> publishedObjects;
  DenseMap<const void *, size_t> publishedBytes;

  Term threadAccess(Instruction &i, Term p, Type *ty, Term value, bool write,
                    Term guard, memory::State &st) {
    if (!ty->isIntegerTy() && !ty->isFloatingPointTy() && !ty->isPointerTy())
      throw Unsupported("unsupported shared memory value");
    uint64_t n = mem.layout().getTypeStoreSize(ty).getFixedValue();
    threadAccessCheck(i, p, n, write, guard);
    if (write && ty->isPointerTy()) {
      threadPointers.emplace_back(guard, value, trace.clock);
      // Conflicting stores to this slot give no unique heap candidate.
      if (!threadHeap.empty()) {
        auto [it, inserted] = pointerStores.try_emplace(p.id(), value);
        if (!inserted && it->second != value) it->second = {};
      }
    }
    // Before the first spawn, only marked objects have matching shadow and
    // ledger bytes. Unrecorded writes invalidate their marks in memory::State.
    // Keep all events for foreign reads and lifetime checks.
    bool prefix = forwardPrefix && !prefixMemoryInvalid && workers.empty() && trace.thread == 0;
    if (prefix && !write) {
      auto *load = dyn_cast<LoadInst>(&i);
      prefix = (ty->isPointerTy() || (load && pointerFragment(*load))) && mem.scForwarding(st, p);
    }
    bool fragment = prefix && !write && !ty->isPointerTy();
    memory::State temporary = st;
    if (write) mem.store(temporary, p, value, ty);
    auto bytes = (write || prefix) ? mem.eventBytes(temporary, p, n)
                                  : std::vector<memory::State::Cell>(n);
    Term copiedTag = write && isa<StoreInst>(i) ? copiedProvenance.lookup(i.getOperand(0)) : Term{};
    if (copiedTag) bytes.front().prov = copiedTag;
    if (write && prefix && !copiedTag) {
      // The store's invalidation can be discharged only for this exact ledger
      // write. A copied provenance override differs from temporary's bytes.
      temporary.scForwardable = st.scForwardable;
    }
    // Remember the last ledger write per byte before any spawn. A symbolic
    // offset could overwrite any such byte. Keep an ordinary SC read unless
    // every byte, including its provenance, has a definitely executed writer.
    // A worker cannot execute without its create, even after a guard merge.
    bool fixed = !publishedObjects.empty() && publishedObjects.contains(mem.object(p).id());
    if (fixed && (!t.constant(mem.offset(p)) || (write && !workers.empty()))) {
      if (write) publishedObjects.erase(mem.object(p).id());
      fixed = false;
    }
    bool forwarded = fixed && !write && !workers.empty() && isa<LoadInst>(i);
    Term previousStore;
    if (forwarded)
      for (uint64_t b = 0; b < n; ++b) {
        Term addr = mem.advance(p, t.bv(b, mem.pointerBits()));
        auto found = publishedBytes.find(addr.id());
        if (found == publishedBytes.end()) {
          forwarded = false;
          break;
        }
        const auto &store = events.events[found->second];
        if (store.guard != previousStore &&
            !(trace.thread && t.entails(workers[trace.thread - 1].guard, store.guard)) &&
            !t.entails(guard, store.guard) && !threadProves(guard, store.guard)) {
          forwarded = false;
          break;
        }
        previousStore = store.guard;
        bytes[b] = {t.extract(store.value, 7, 0),
                    t.extract(store.value, store.value.width() - 1, 8)};
      }
    threadMemoryEvents.clear();
    const Value *site = nullptr;
    if (!eventRegionsUnknown) {
      const Value *address = getLoadStorePointerOperand(&i);
      if (auto *rmw = dyn_cast<AtomicRMWInst>(&i)) address = rmw->getPointerOperand();
      if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&i)) address = cx->getPointerOperand();
      const auto *pt = address ? getPointsTo() : nullptr;
      analysis::PointsTo::Result targets;
      if (pt && pt->valid()) targets = pt->targets(address);
      if (targets.complete && !targets.objects.empty()) {
        site = targets.objects.front();
        for (const Value *object : targets.objects) eventRegions.unionSets(site, object);
      } else {
        eventRegionsUnknown = true;
      }
    }
    for (uint64_t b = 0; b < n; ++b) {
      // Keep the ledger's byte symbols for fragments. Equating them here
      // lets admission use the known data and provenance without expanding
      // each byte inside the read-from choices. The load uses the shadow.
      Term v = write || forwarded || (prefix && !fragment)
          ? t.concat(bytes[b].prov, bytes[b].data)
          : enc.fresh(IntegerType::get(i.getContext(), mem.object(p).width() + 8), "sc_byte");
      if (fragment)
        threadRequire(guard, t.eq(v, t.concat(bytes[b].prov, bytes[b].data)));
      size_t index = events.events.size();
      concurrency::Event e{write ? concurrency::Event::Write : concurrency::Event::Read,
                           trace.thread, index, guard, trace.clock,
                           mem.advance(p, t.bv(b, mem.pointerBits())), v, v.width(), trace.size()};
      e.memory = true;
      if (fixed && write && workers.empty()) publishedBytes[e.object.id()] = index;
      if (site) eventSites.emplace_back(events.events.size(), site);
      events.events.push_back(e);
      threadMemoryEvents.push_back(index);
      if (!write) bytes[b] = {t.extract(v, 7, 0), t.extract(v, v.width() - 1, 8)};
    }
    if (write) {
      if (prefix) st = std::move(temporary);
      return value;
    }
    if (prefix) return mem.load(st, p, ty);
    mem.eventBytes(temporary, p, std::move(bytes));
    Term decoded = mem.load(temporary, p, ty);
    if (forwarded) return decoded;
    if (ty->isPointerTy()) {
      // Name the decoded object/offset pointer once. Later address calculations
      // need not repeatedly expand the byte provenance/address decoder.
      Term pointer = t.symbol("sc_pointer_" + std::to_string(currentEvent), mem.pointerSort());
      threadRequire(guard, t.eq(pointer, decoded));
      if (Term candidate = pointerStores.lookup(p.id()))
        pointerLoads[mem.object(pointer).id()] = {pointer, candidate};
      return pointer;
    }
    return decoded;
  }

  Term threadAtomicRead(Instruction &i, Term p, Type *ty, Term guard, memory::State &st) {
    // RMW updates are recorded in the event ledger, not the byte shadow.
    // Stop forwarding before observing the first such operation.
    prefixMemoryInvalid = true;
    return enc.fromBits(threadAccess(i, p, ty, {}, false, guard, st), ty);
  }

  void threadAtomicWrite(Type *ty, Term old, Term value, Term written = {}) {
    threadMemoryAdmission.back().write = true;
    threadMemoryAdmission.back().written = written;
    if (ty->isPointerTy())
      threadPointers.emplace_back(events.events[threadMemoryEvents.front()].guard, value, trace.clock);
    // The read and every byte written by an RMW retain one instruction clock.
    memory::State temporary = threadInitial;
    Term p = events.events[threadMemoryEvents.front()].object;
    mem.store(temporary, p, enc.toBits(value, ty), ty);
    auto bytes = mem.eventBytes(temporary, p, threadMemoryEvents.size());
    for (size_t b = 0; b < bytes.size(); ++b) {
      auto &e = events.events[threadMemoryEvents[b]];
      e.kind = concurrency::Event::RMW;
      e.readValue = e.value;
      Term bits = t.concat(bytes[b].prov, bytes[b].data);
      e.value = written ? t.ite(written, bits, e.readValue) : bits;
    }
    (void)old;
  }

  bool mutexStorage(Value *pointer, Term p) {
    Value *base = getUnderlyingObject(pointer);
    if (auto *g = dyn_cast<GlobalVariable>(base); g && (syncStorageType(g->getValueType()) || ir::globalMutex(*g)))
      return true;
    if (auto *a = dyn_cast<AllocaInst>(base); a && syncStorageType(a->getAllocatedType())) return true;
    if (any_of(syncObjects, [&](const auto &o) { return !o.field && o.object == mem.object(p); })) return true;
    if (auto *g = dyn_cast<GlobalVariable>(base))
      for (const Function &fn : *g->getParent())
        for (const Instruction &i : instructions(fn))
          if (auto *call = dyn_cast<CallBase>(&i); call && call->arg_size())
            if (auto *target = ir::calledFunction(*call); target &&
                (target->getName() == "pthread_once" || target->getName().starts_with("sem_")) &&
                getUnderlyingObject(call->getArgOperand(0)) == base) return true;
    // Mutex subobjects are checked by byte range after SC resolution.
    return any_of(mutexObjects, [&](auto pair) {
      return mem.object(pair.first) == mem.object(p) &&
          none_of(mutexRanges, [&](auto range) { return range.first == pair.first; });
    });
  }

  void sequentialMutexAccess(Term p, uint64_t bytes, Term guard) {
    if (!mutexOnly) return;
    if (abstractSynchronization)
      for (Term object : abstractSyncObjects)
        if (!threadProves(guard, t.lnot(t.eq(mem.object(p), object))))
          throw Unsupported("raw synchronization storage after header havoc");
    for (const auto &object : syncObjects) {
      Term overlap = t.eq(mem.object(p), object.object);
      if (object.field) {
        Term start = mem.offset(object.field), offset = mem.offset(p);
        overlap = t.land(overlap,
            t.land(t.ult(offset, t.add(start, t.bv(object.bytes, mem.pointerBits()))),
                   t.ult(start, t.add(offset, t.bv(bytes, mem.pointerBits())))));
      }
      if (!threadProves(guard, t.lnot(overlap)))
        throw Unsupported("raw synchronization storage access");
    }
    for (auto [mutex, identity] : mutexObjects)
      for (auto [base, extent] : mutexRanges) {
        if (base != mutex) continue;
        Term offset = mem.offset(p), start = mem.offset(base);
        Term overlap = t.land(t.eq(mem.object(p), mem.object(base)),
            t.land(t.ult(offset, t.add(start, t.bv(extent, mem.pointerBits()))),
                   t.ult(start, t.add(offset, t.bv(bytes, mem.pointerBits())))));
        if (!threadProves(guard, t.lnot(overlap)))
          throw Unsupported("raw mutex storage access");
      }
  }

  bool privateAddress(Term p) {
    if (!threadLocalGlobals.empty() && is_contained(threadLocalGlobals, mem.object(p)))
      return true;
    for (auto [owner, object] : threadLocals)
      if (owner == trace.thread && object == mem.object(p))
        return true;
    return false;
  }

  bool prefixOpaque(Term p, uint64_t bytes = 0) {
    return opts.sequentialThreadPrefix && any_of(prefixOpaqueObjects, [&](const auto &range) {
      if (t.isFalse(t.eq(mem.object(p), mem.object(range.first)))) return false;
      if (bytes) {
        const APInt *left = t.constant(mem.offset(p));
        const APInt *right = t.constant(mem.offset(range.first));
        if (left && right) {
          uint64_t l = left->getLimitedValue(), r = right->getLimitedValue();
          return l <= r ? r - l < bytes : l - r < range.second;
        }
      }
      return true;
    });
  }

  bool threadUninitialized(const Value *value) {
    const auto *instruction = dyn_cast<Instruction>(value);
    return isa<UndefValue, PoisonValue>(value) ||
           (instruction && instruction->getMetadata("vereda.uninitialised"));
  }

  // A join may write a result slot that the program never reads. Only
  // discard its value when all aliases stay in private, write-only storage.
  bool unusedThreadResult(Value *address) {
    if (!isa<AllocaInst>(getUnderlyingObject(address))) return false;
    SmallVector<const Value *, 8> pending{getUnderlyingObject(address)};
    SmallPtrSet<const Value *, 16> seen;
    while (!pending.empty()) {
      const Value *value = pending.pop_back_val();
      if (!seen.insert(value).second) continue;
      for (const User *user : value->users()) {
        if (isa<BitCastInst, GetElementPtrInst>(user)) {
          pending.push_back(user);
          continue;
        }
        if (const auto *store = dyn_cast<StoreInst>(user);
            store && store->getPointerOperand() == value && store->getValueOperand() != value)
          continue;
        if (const auto *load = dyn_cast<LoadInst>(user); load && load->use_empty()) continue;
        if (const auto *call = dyn_cast<CallBase>(user)) {
          const Function *f = ir::calledFunction(*call);
          if (f && (f->getIntrinsicID() == Intrinsic::lifetime_start ||
                    f->getIntrinsicID() == Intrinsic::lifetime_end)) continue;
          if (f && f->getName() == "pthread_join" && call->arg_size() == 2 &&
              call->getArgOperand(1) == value && call->getArgOperand(0) != value) continue;
        }
        return false;
      }
    }
    return true;
  }

  // Preserve missing-result provenance through SSA copies and private reads.
  // A cleanup phi can carry a missing result on an edge that never
  // returns it. Capture definedness on the same edges as the SSA values,
  // and use it only while the phi keeps the value it was recorded with.
  DenseMap<const PHINode *, std::pair<Term, Term>> threadPhiDefined;
  void recordPhiDefined(const PHINode &phi, Term defined) {
    if (defined) threadPhiDefined[&phi] = {enc.bound(&phi), defined};
  }
  Term threadResultDefined(const Value *value) {
    Term defined = t.boolean(true);
    SmallVector<const Value *, 8> pending{value};
    SmallPtrSet<const Value *, 16> seen;
    while (!pending.empty()) {
      const Value *v = pending.pop_back_val();
      if (!seen.insert(v).second) continue;
      if (threadUninitialized(v)) return t.boolean(false);
      if (const auto *phi = dyn_cast<PHINode>(v))
        if (auto it = threadPhiDefined.find(phi);
            it != threadPhiDefined.end() && it->second.first == enc.bound(phi)) {
          defined = t.land(defined, it->second.second);
          continue;
        }
      if (const auto *call = dyn_cast<CallBase>(v)) {
        const Function *f = ir::calledFunction(*call);
        if (f && f->getName().starts_with("__VERIFIER_nondet_uninitialised."))
          return t.boolean(false);
      } else if (const auto *load = dyn_cast<LoadInst>(v)) {
        if (auto it = readIndices.find(load); it != readIndices.end())
          for (size_t i : it->second)
            defined = t.land(defined, threadReadAdmission[i].initialized);
      } else if (const auto *i = dyn_cast<Instruction>(v)) {
        for (const Value *operand : i->operands()) pending.push_back(operand);
      }
    }
    return defined;
  }

  // Key identities are process-wide. Only the guarded value is reset when
  // the walker advances to the next thread.
  struct SpecificKey {
    Term id, value, created;
    size_t creation;
    SmallVector<std::pair<Function *, Term>, 1> destructors;
  };
  struct KeyUse {
    Term id, generation, live;
    size_t event, known;
    bool erase;
    Term written, update, cleanup;
    size_t dispatched = 0;
  };
  std::vector<SpecificKey> keys;
  std::vector<KeyUse> keyUses;
  size_t threadKeyBegin = 0;
  std::vector<std::pair<Term, Term>> specificBlocks;
  bool destroyingKeys = false, specificWritten = false;

  // Creation and deletion across threads must be ordered by the schedule,
  // even if the SC encoder otherwise permits tied instruction clocks.
  void resolveKeys() {
    SmallVector<const KeyUse *, 4> deletes;
    for (auto &use : keyUses)
      if (use.erase) deletes.push_back(&use);
    auto ordered = [&](size_t a, size_t b) {
      auto &x = events.events[a], &y = events.events[b];
      if (x.thread != y.thread)
        threadRequire(t.land(x.guard, y.guard), t.lnot(t.eq(x.clock, y.clock)));
    };
    auto alive = [&](const SpecificKey &key, size_t event) {
      ordered(key.creation, event);
      Term start = events.events[key.creation].clock, end = events.events[event].clock;
      Term active = t.land(key.created, t.ult(start, end));
      for (auto *del : deletes) {
        if (del->event == event) continue;
        const auto &removed = events.events[del->event];
        Term between = t.land(t.ult(start, removed.clock), t.ult(removed.clock, end));
        Term same = t.land(removed.guard, t.eq(key.id, del->id));
        active = t.land(active, t.lnot(t.land(same, between)));
      }
      return active;
    };

    // With one allocator and no deletions the table is a dense prefix.
    // Otherwise the lowest free index is unoccupied and equals the
    // number of live slots below it. Slot 1024 denotes exhaustion.
    // The prefix also covers deletions in workers spawned after setup.
    size_t denseEnd = events.events.size();
    if (!keys.empty()) {
      unsigned owner = events.events[keys.front().creation].thread;
      for (auto &key : keys)
        if (events.events[key.creation].thread != owner) denseEnd = 0;
      for (auto *del : deletes) {
        size_t event = del->event;
        unsigned thread = events.events[event].thread;
        while (thread && thread != owner) {
          event = workers[thread - 1].create;
          thread = workers[thread - 1].parent;
        }
        denseEnd = thread == owner ? std::min(denseEnd, event) : 0;
      }
    }
    Term count = t.bv(0, 32);
    for (auto &key : keys) {
      auto &at = events.events[key.creation];
      if (key.creation < denseEnd) {
        threadRequire(at.guard, t.eq(key.id, count));
        count = t.ite(key.created, t.add(count, t.bv(1, 32)), count);
        continue;
      }
      Term below = t.bv(0, 32);
      threadRequire(at.guard, t.ule(key.id, t.bv(1024, 32)));
      for (auto &other : keys) {
        if (&other == &key) continue;
        Term active = alive(other, key.creation);
        threadRequire(t.land(at.guard, active), t.lnot(t.eq(key.id, other.id)));
        Term lower = t.land(active, t.ult(other.id, key.id));
        below = t.add(below, t.ite(lower, t.bv(1, 32), t.bv(0, 32)));
      }
      threadRequire(at.guard, t.eq(key.id, below));
    }
    for (auto &use : keyUses) {
      const auto &at = events.events[use.event];
      for (auto *del : deletes) ordered(use.event, del->event);
      Term live = t.boolean(false);
      // A creator walked later may have run first, for example when
      // main joins a worker that published a key.
      size_t count = std::min(use.known, keys.size());
      for (size_t i = 0; i < count; ++i) {
        Term match = t.land(t.eq(use.id, keys[i].id), alive(keys[i], use.event));
        Term same = t.eq(use.generation, t.bv(i, 32));
        // The cleanup scan cannot silently omit a callback
        // registered after its snapshot, even by another destructor.
        if (use.cleanup && i >= use.dispatched)
          for (auto [fn, selected] : keys[i].destructors)
            synchronizationInvalid.push_back(t.land(use.cleanup, t.land(match, selected)));
        if (!use.live) threadRequire(t.land(at.guard, match), same);
        live = t.lor(live, t.land(match, same));
      }
      if (use.live)
        threadRequire(at.guard, t.eq(use.live, live));
      else
        synchronizationInvalid.push_back(t.land(at.guard, t.lnot(live)));
    }
  }

  Term keyCall(CallBase &c, StringRef name, Term guard, memory::State &st) {
    bool create = name == "pthread_key_create", set = name == "pthread_setspecific";
    bool get = name == "pthread_getspecific";
    auto *type = Type::getInt32Ty(c.getContext());
    if (c.arg_size() != (create || set ? 2u : 1u) ||
        !(get ? c.getType()->isPointerTy() : c.getType() == type) ||
        !(create ? c.getArgOperand(0)->getType()->isPointerTy()
                 : c.getArgOperand(0)->getType() == type) ||
        ((create || set) && !c.getArgOperand(1)->getType()->isPointerTy()))
      throw Unsupported("invalid pthread key signature");
    Term arg = enc.value(c.getArgOperand(0));
    Term result = get ? mem.null() : t.bv(0, 32);
    // glibc embeds slots 0..31 in the thread descriptor. A non-null
    // write to an absent second-level block can fail with ENOMEM. Blocks
    // persist across key deletion and are private to the calling thread.
    Term id, success = t.boolean(true);
    if (create) {
      id = enc.fresh(type, "sc_key");
      success = t.ult(id, t.bv(1024, 32));
      result = t.ite(success, result, t.bv(11, 32)); // EAGAIN
    } else if (set) {
      Term block = t.extract(arg, 31, 5);
      Term present = t.ult(arg, t.bv(32, 32));
      for (auto [other, allocated] : specificBlocks)
        present = t.lor(present, t.land(allocated, t.eq(block, other)));
      Term nonnull = t.lnot(mem.equal(enc.value(c.getArgOperand(1)), mem.null()));
      Term need = t.land(nonnull, t.lnot(present));
      success = t.lor(t.lnot(need), enc.fresh(Type::getInt1Ty(c.getContext()), "sc_key_alloc"));
      specificBlocks.emplace_back(block, t.land(guard, t.land(need, success)));
      result = t.ite(success, result, t.bv(12, 32)); // ENOMEM
    }
    Term update = t.land(guard, success);
    if (create) {
      // Capture the target at creation. The SC solver may only resolve a
      // shared function pointer after the worker and cleanup are encoded.
      keys.push_back({id, mem.null(), update, currentEvent, {}});
      auto &callbacks = keys.back().destructors;
      auto *callback = c.getArgOperand(1)->stripPointerCasts();
      if (!isa<ConstantPointerNull>(callback)) {
        Term target = enc.value(c.getArgOperand(1));
        Term known = mem.equal(target, mem.null());
        auto add = [&](Function &fn, Term match) {
          if (t.isFalse(match) || fn.isDeclaration() || fn.isVarArg() ||
              fn.getCallingConv() != CallingConv::C || !fn.getReturnType()->isVoidTy() ||
              fn.arg_size() != 1 || !fn.getArg(0)->getType()->isPointerTy())
            return;
          callbacks.emplace_back(&fn, match);
          known = t.lor(known, match);
        };
        if (auto *fn = dyn_cast<Function>(callback))
          add(*fn, t.boolean(true));
        else
          for (Function &fn : *c.getModule())
            if (Term address = mem.globalIfAny(&fn))
              add(fn, t.eq(target, address));
        synchronizationInvalid.push_back(t.land(update, t.lnot(known)));
      }
      accessChecks(c, update, arg, type, st);
      if (privateAddress(arg)) {
        memory::State written = st;
        mem.store(written, arg, id, type);
        st = mem.merge({{success, &written}, {t.lnot(success), &st}});
      } else {
        threadAccess(c, arg, type, id, true, update, st);
      }
    } else {
      Term generation = enc.fresh(type, "sc_key_generation");
      // Only a worker already spawned but still to be walked can create
      // a key before this event. Keep the exact prefix otherwise.
      size_t known = trace.thread < workers.size() ? SIZE_MAX : keys.size();
      // For a generation not encountered yet, replay this thread's
      // successful writes in program order. The per-key state below
      // takes precedence for known generations and includes clearing
      // the association before a destructor call.
      if (get && known == SIZE_MAX)
        for (size_t i = threadKeyBegin; i < keyUses.size(); ++i) {
          const auto &use = keyUses[i];
          if (use.update && use.known == SIZE_MAX)
            result = t.ite(t.land(use.update, t.eq(generation, use.generation)),
                           use.written, result);
        }
      keyUses.push_back({arg, generation, {}, currentEvent, known, !get && !set});
      if (set && (destroyingKeys || known == SIZE_MAX)) {
        auto &use = keyUses.back();
        use.written = enc.value(c.getArgOperand(1));
        use.update = update;
        // Clearing the association later must not hide a pending callback.
        use.cleanup = t.land(update, t.lnot(mem.equal(use.written, mem.null())));
      }
      for (size_t i = 0; i < keys.size(); ++i) {
        auto &key = keys[i];
        Term same = t.eq(generation, t.bv(i, 32));
        if (get) result = t.ite(same, key.value, result);
        if (set) key.value = t.ite(t.land(update, same), enc.value(c.getArgOperand(1)), key.value);
      }
      specificWritten |= set;
    }
    enc.bind(&c, result);
    return guard;
  }

  // Key destructors still execute in the exiting thread. Merge its private
  // state across returns and pthread_exit, then carry it between callbacks.
  void rememberThreadExit(Term guard, const memory::State &st) {
    if (threadLocalGlobals.empty() || !specificWritten) return;
    if (threadExitState)
      *threadExitState = mem.ite(guard, st, *threadExitState);
    else
      threadExitState = st;
  }

  Term destroyKeys(Term guard) {
    // A destructor can publish a new key for later threads. Use indices
    // across table growth and check omitted associations in resolveKeys.
    size_t dispatched = keys.size();
    Term exiting = guard;
    SmallVector<size_t, 4> callbacks;
    for (size_t i = 0; i < keys.size(); ++i)
      if (!keys[i].destructors.empty()) callbacks.push_back(i);
    destroyingKeys = true;
    // glibc scans slots in ascending key order, including slots reused
    // after deletion. A key's id is resolved by the schedule, so count
    // callbacks below it symbolically. Break ties by generation: only the
    // live generation of a given slot can have a callback at its turn.
    auto position = [&](Term id, size_t generation) {
      Term rank = t.bv(0, 32);
      for (size_t other : callbacks) {
        if (other == generation) continue;
        Term before = other < generation ? t.ule(keys[other].id, id) : t.ult(keys[other].id, id);
        rank = t.add(rank, t.ite(before, t.bv(1, 32), t.bv(0, 32)));
      }
      return rank;
    };
    SmallVector<Term, 4> ranks;
    for (size_t i : callbacks) ranks.push_back(position(keys[i].id, i));
    auto &ctx = threadMain->getContext();
    // Linux stops after PTHREAD_DESTRUCTOR_ITERATIONS passes.
    for (unsigned pass = 0; pass < 4 && specificWritten && !t.isFalse(guard); ++pass) {
      specificWritten = false;
      // Clear plain slots between callbacks. For a creator still to be
      // walked, the key argument already gives the numeric slot.
      auto clearPlain = [&](size_t slot) {
        auto clear = [&](Term id, Term &value) {
          if (value == mem.null()) return;
          Term here = t.eq(position(id, SIZE_MAX), t.bv(slot, 32));
          value = t.ite(here, mem.null(), value);
        };
        for (size_t i = 0; i < keys.size(); ++i)
          if (keys[i].destructors.empty()) clear(keys[i].id, keys[i].value);
        for (size_t i = threadKeyBegin; i < keyUses.size(); ++i) {
          auto &use = keyUses[i];
          if (use.update && use.known == SIZE_MAX) clear(use.id, use.written);
        }
      };
      for (size_t slot = 0; slot < callbacks.size(); ++slot) {
        clearPlain(slot);
        for (size_t i = 0; i < callbacks.size(); ++i) {
          size_t generation = callbacks[i];
          Term value = keys[generation].value;
          Term visit = t.land(guard, t.land(t.eq(ranks[i], t.bv(slot, 32)),
                                           t.lnot(mem.equal(value, mem.null()))));
          if (t.isFalse(visit)) continue;
          Term live = enc.fresh(Type::getInt1Ty(ctx), "sc_key_live");
          size_t index = events.events.size();
          keyUses.push_back({keys[generation].id, t.bv(generation, 32), live,
                             index, keys.size(), false});
          events.events.push_back({concurrency::Event::Local, trace.thread, index,
              visit, enc.fresh(Type::getInt64Ty(ctx), "sc_key_clock")});
          // A dynamic destructor may resolve to null. Its key still has
          // a turn in this scan, independent of the chosen target.
          Term active = t.land(visit, live);
          keys[generation].value = t.ite(active, mem.null(), value);
          auto targets = keys[generation].destructors;
          for (auto [fn, match] : targets) {
            Term invoke = t.land(active, match);
            if (t.isFalse(invoke)) continue;
            auto mark = enc.markBindings();
            enc.facts = {};
            enc.bind(fn->getArg(0), value);
            Frame result = function(*fn, invoke, threadExitState ? *threadExitState : threadInitial);
            enc.restoreBindings(mark);
            guard = t.land(guard, t.lnot(invoke));
            for (auto &arrival : result.returns) {
              guard = t.lor(guard, arrival.guard);
              if (threadExitState)
                *threadExitState = mem.ite(arrival.guard, arrival.mem, *threadExitState);
            }
          }
        }
      }
      if (specificWritten && !callbacks.empty()) clearPlain(callbacks.size());
    }
    for (size_t i = threadKeyBegin; i < keyUses.size(); ++i) {
      auto &use = keyUses[i];
      if (!use.update) continue;
      use.dispatched = dispatched;
      use.cleanup = t.land(exiting, use.cleanup);
    }
    threadKeyBegin = keyUses.size();
    threadExitState.reset();
    specificBlocks.clear();
    destroyingKeys = specificWritten = false;
    for (auto &key : keys) key.value = mem.null();
    return guard;
  }

  Term threadCall(CallBase &c, StringRef name, Term guard, memory::State &st) {
    if (is_contained<StringRef>({"pthread_key_create", "pthread_key_delete",
                                 "pthread_getspecific", "pthread_setspecific"}, name))
      return keyCall(c, name, guard, st);
    if (name == "pthread_exit" && destroyingKeys)
      throw Unsupported("pthread_exit during key destruction");
    if (name == "pthread_exit")
      for (const Caller &caller : callStack)
        if (const Function *f = ir::calledFunction(*caller.state.call);
            f && f->getName() == "pthread_once")
          throw Unsupported("pthread_exit from a once initializer requires control reset");
    if (is_contained<StringRef>({"pthread_mutexattr_init", "pthread_mutexattr_settype", "pthread_mutexattr_gettype",
                                 "pthread_mutexattr_destroy"}, name))
      return mutexAttribute(c, name, guard, st);
    if (is_contained<StringRef>({"pthread_mutex_init", "pthread_mutex_lock",
                                 "pthread_mutex_unlock", "pthread_mutex_trylock", "pthread_mutex_destroy"}, name))
      return mutexCall(c, name, guard, st);
    if (name.starts_with("pthread_rwlock_"))
      return rwlockCall(c, name, guard);
    if (name.starts_with("pthread_attr_"))
      return threadAttribute(c, name, guard, st);
    if (name == "pthread_create") {
      if (c.arg_size() != 4 || !c.getArgOperand(3)->getType()->isPointerTy())
        throw Unsupported("invalid pthread_create signature");
      if (!t.isTrue(mem.equal(enc.value(c.getArgOperand(1)), mem.null())))
        threadAttribute(c, name, guard, st);
      Term handle = enc.value(c.getArgOperand(0));
      // Prove storage before building the schedule whenever possible.
      // A shared load can supply a private array index, so retry unresolved
      // bounds after SC has constrained the read. Shared bounds and lifetime
      // are checked by threadAccess below.
      unsigned bytes = mem.pointerBits() / 8;
      Term aligned = t.eq(t.bvand(mem.offset(handle), t.bv(bytes - 1, mem.pointerBits())),
                          t.bv(0, mem.pointerBits()));
      if (!threadProves(guard, aligned))
        handleInvalid.push_back(t.land(guard, t.lnot(aligned)));
      Term attempted = guard;
      auto *type = IntegerType::get(c.getContext(), mem.pointerBits());
      bool checked = false;
      if (privateAddress(handle)) {
        Term readable = mem.readable(st, handle, bytes);
        if (!threadProves(guard, readable)) {
          // A private out-of-bounds handle write is itself a potential
          // valid-deref violation. Check it before spawning and keep the
          // admission obligation on all remaining paths.
          if (opts.property == Property::ValidMemSafety && accessChecked()) {
            Term bad = accessChecks(c, guard, handle, type, st);
            guard = t.land(guard, t.lnot(bad));
            checked = true;
          }
          handleInvalid.push_back(t.land(guard, t.lnot(readable)));
        }
      }
      threadHandleGuards.emplace_back(handle, guard);
      if (!is_contained(threadHandles, handle))
        threadHandles.push_back(handle);
      // Split on the same address-taken functions as indirect calls. The
      // alternatives share one create clock, but each has its own guarded
      // execution, handle and result. An unmatched target must stay unknown.
      Term id = t.bv(0, mem.pointerBits()), known = t.boolean(false);
      Term spawned = t.boolean(false);
      auto start = [&](Function &worker, Term match) {
        // An old-style C worker with no parameters ignores the argument.
        if (worker.isDeclaration() || worker.isVarArg() ||
            worker.getCallingConv() != CallingConv::C ||
            !worker.getReturnType()->isPointerTy() ||
            !(worker.arg_empty() || (worker.arg_size() == 1 &&
                                      worker.getArg(0)->getType()->isPointerTy())) ||
            is_contained<StringRef>({"__VERIFIER_atomic_begin", "__VERIFIER_atomic_end"},
                                    worker.getName()))
          return;
        // Validate the target even if the handle check stopped the spawn.
        known = t.lor(known, match);
        Term active = t.land(guard, match);
        if (t.isFalse(active)) return;
        unsigned depth = 0;
        for (unsigned parent = trace.thread; parent; parent = workers[parent-1].parent)
          depth += workers[parent-1].function == &worker;
        if (depth && (!opts.unwind || depth >= opts.unwind)) {
          unwound(Unwound::Recursion, 0, ir::location(c), active, &c);
          return;
        }
        spawned = t.lor(spawned, active);
        id = t.ite(match, t.bv(workers.size() + 1, mem.pointerBits()), id);
        workers.push_back({&worker, enc.value(c.getArgOperand(3)), active, currentEvent, trace.thread});
        for (const auto &cert : mutexCertificates)
          if (cert.thread == trace.thread && !t.isFalse(cert.initialized))
            workers.back().initialized.emplace_back(cert.identity, cert.initialized);
      };
      if (auto *worker = dyn_cast<Function>(c.getArgOperand(2)->stripPointerCasts()))
        start(*worker, t.boolean(true));
      else {
        Term target = enc.value(c.getArgOperand(2));
        for (Function &fn : *c.getModule())
          if (Term address = mem.globalIfAny(&fn))
            start(fn, t.eq(target, address));
      }
      synchronizationInvalid.push_back(t.land(attempted, t.lnot(known)));
      guard = spawned;
      events.events[currentEvent].guard = guard;
      events.events[currentEvent].kind = concurrency::Event::Create;
      if (!checked)
        accessChecks(c, guard, handle, type, st);
      if (privateAddress(handle))
        mem.store(st, handle, id, type);
      else {
        // The handle write is an ordinary shared observation as well as a
        // spawn. It uses the create clock and guard.
        handleCreates.push_back({handle, guard, trace.clock});
        threadAccess(c, handle, type, id, true, guard, st);
      }
      enc.bind(&c, t.bv(0, c.getType()->getIntegerBitWidth()));
      return guard;
    }
    if (name == "pthread_self") {
      if (!c.arg_empty() || !c.getType()->isIntegerTy(mem.pointerBits()))
        throw Unsupported("invalid pthread_self signature");
      // The number its create stored. No create stores main's.
      enc.bind(&c, t.bv(trace.thread ? trace.thread : uint64_t(-1), mem.pointerBits()));
      if (!is_contained(selfHandles, &c)) selfHandles.push_back(&c);
      return guard;
    }
    if (name == "pthread_detach") {
      if (c.arg_size() != 1 || !c.getArgOperand(0)->getType()->isIntegerTy(mem.pointerBits()))
        throw Unsupported("invalid pthread_detach signature");
      lifecycle.push_back({enc.value(c.getArgOperand(0)), {}, guard, threadAttempt,
                           currentEvent, &c, false, true});
      enc.bind(&c, t.bv(0, c.getType()->getIntegerBitWidth()));
      return guard;
    }
    if (name == "pthread_join") {
      if (c.arg_size() != 2)
        throw Unsupported("invalid pthread_join signature");
      Term value = enc.value(c.getArgOperand(0));
      Term address = enc.value(c.getArgOperand(1));
      bool hasResult = !t.isTrue(mem.equal(address, mem.null()));
      bool observed = hasResult && !unusedThreadResult(c.getArgOperand(1));
      Term result = t.symbol("sc_result_" + std::to_string(currentEvent), mem.pointerSort());
      // The workers are walked later, so the result can name any object yet.
      mem.deferPointerAddress(result, "sc_result_address_" + std::to_string(currentEvent));
      lifecycle.push_back({value, result, guard, threadAttempt, currentEvent, &c, observed});
      events.events[currentEvent].kind = concurrency::Event::Join;
      if (hasResult) {
        if (!privateAddress(address))
          throw Unsupported("join result needs private scalar storage");
        accessChecks(c, guard, address, c.getArgOperand(1)->getType(), st);
        mem.store(st, address, enc.toBits(result, c.getArgOperand(1)->getType()),
                  c.getArgOperand(1)->getType());
      }
      enc.bind(&c, t.bv(0, c.getType()->getIntegerBitWidth()));
      return guard;
    }
    if (name == "pthread_exit") {
      if (atomicRegions && atomicBalanced) {
        uint64_t depth = atomicDepth.lookup(&c);
        for (const Caller &caller : callStack)
          depth += atomicDepth.lookup(caller.state.call);
        if (depth > 0)
          atomicInvalid.push_back(guard);
      }
      for (auto &local : sharedStack)
        if (local.owner == trace.thread)
          local.ends.emplace_back(guard, trace.clock);
      Term result = enc.value(c.getArgOperand(0));
      if (trace.thread)
        undefinedThreadResult = t.lor(undefinedThreadResult,
            t.land(guard, t.lnot(threadResultDefined(c.getArgOperand(0)))));
      rememberThreadExit(guard, st);
      threadReturns.push_back({guard, result, currentEvent});
      return t.boolean(false);
    }
    throw Unsupported("unsupported threaded call " + name.str());
  }

  void auditHandle(const Value *value, SmallPtrSetImpl<const Value *> &seen) {
    if (!seen.insert(value).second) return;
    for (const User *user : value->users()) {
      if (const auto *call = dyn_cast<CallBase>(user)) {
        const Function *f = ir::calledFunction(*call);
        if (f && (f->getName() == "pthread_join" || f->getName() == "pthread_detach") &&
            call->getArgOperand(0) == value)
          continue;
        if (f && !f->isDeclaration()) {
          for (unsigned index = 0; index < call->arg_size() && index < f->arg_size(); ++index)
            if (call->getArgOperand(index) == value) auditHandle(f->getArg(index), seen);
          continue;
        }
      }
      if (const auto *ret = dyn_cast<ReturnInst>(user)) {
        for (const User *caller : ret->getFunction()->users())
          if (const auto *call = dyn_cast<CallBase>(caller)) auditHandle(call, seen);
        continue;
      }
      if (isa<PHINode, SelectInst, FreezeInst>(user)) {
        auditHandle(user, seen);
        continue;
      }
      if (const auto *store = dyn_cast<StoreInst>(user);
          store && store->getValueOperand() == value) {
        for (auto [written, address] : threadStores)
          if (written == store) {
            // Copies can outlive the create path at the destination cell.
            // Keep their byte protection conservative even for private stores.
            threadHandleGuards.emplace_back(address, t.boolean(true));
            if (!is_contained(threadHandles, address)) threadHandles.push_back(address);
          }
        // The fixed point visits loads of the copied cell. Other fields of
        // the same struct or table can still contain ordinary numeric data.
        continue;
      }
      // Two handles may be compared; checkHandleComparisons looks at both.
      if (const auto *cmp = dyn_cast<ICmpInst>(user); cmp && cmp->isEquality()) {
        handleComparisons.insert(cmp);
        continue;
      }
      throw Unsupported("pthread handle observed numerically");
    }
  }

  // Private bytes written whole, without loads and stores to audit. A fill
  // with a nonzero byte has no source.
  struct ThreadCopy { Term to, from; uint64_t bytes; };

  // The cell that a whole copy pairs with this handle cell: the one written if
  // the cell is read, the one read if it is written. Null if the copy leaves
  // the cell alone.
  Term copiedCell(const ThreadCopy &copy, Term cell, bool read) {
    Term here = read ? copy.from : copy.to, there = read ? copy.to : copy.from;
    if (!here || mem.object(here) != mem.object(cell)) return {};
    const APInt *start = t.constant(mem.offset(here)), *at = t.constant(mem.offset(cell));
    if (!start || !at || (there && !t.constant(mem.offset(there))))
      throw Unsupported("pthread handle copied at an unknown offset");
    uint64_t s = start->getLimitedValue(), a = at->getLimitedValue();
    if (a >= s + copy.bytes || s >= a + mem.pointerBits() / 8) return {};
    if (!there) throw Unsupported("pthread handle overwritten numerically");
    return mem.advance(there, t.sub(mem.offset(cell), mem.offset(here)));
  }

  // Handles are numbered by create, so two of them are equal only if they name
  // the same thread. The other operand must be a handle as well, since the
  // program cannot know these numbers. The C library may also give a new thread
  // the handle of one that has ended and been joined or detached.
  void checkHandleComparisons(const SmallPtrSetImpl<const Value *> &handles) {
    if (handleComparisons.empty()) return;
    for (const ICmpInst *cmp : handleComparisons)
      if (!handles.contains(cmp->getOperand(0)) || !handles.contains(cmp->getOperand(1)))
        throw Unsupported("pthread handle compared with a number");
    for (const auto &op : lifecycle)
      for (size_t i = 0; i < workers.size(); ++i) {
        // The thread's own handle is not free before its create, nor is any
        // handle freed by a later call of the thread that creates.
        bool own = t.isTrue(t.eq(op.handle, t.bv(i + 1, op.handle.width())));
        bool later = events.events[op.event].thread == workers[i].parent &&
                     op.event > workers[i].create;
        if (!own && !later)
          throw Unsupported("compared pthread handles may be reused");
      }
  }

  void processExit(Term guard, const memory::State &st, bool normal = true) {
    processExits.push_back({currentEvent, normal});
    if (!normal || !tracksLeaks() || threadLocalGlobals.empty()) return;
    // The terminating thread's TLS is still live. Its private writes never
    // enter the SC ledger, so record its final pointer slots on this path.
    // An ordinary worker return or pthread_exit ends that thread's TLS.
    memory::State snapshot = st;
    auto *ty = PointerType::get(threadMain->getContext(), 0);
    for (const GlobalVariable &g : threadMain->getParent()->globals()) {
      if (!g.isThreadLocal() || !g.hasInitializer() || g.isConstant() || g.use_empty() ||
          any_of(exposedTLS, [&](auto entry) { return entry.first == &g; })) continue;
      for (Term slot : mem.rootSlots(mem.global(&g), g.getValueType()))
        threadExitRoots.emplace_back(guard, mem.load(snapshot, slot, ty));
    }
  }

  // Keep ledger order when combining exact matches with symbolic entries.
  // A symbolic query still visits every entry.
  struct ObjectBuckets {
    DenseMap<const void *, SmallVector<size_t, 2>> concrete;
    SmallVector<size_t, 2> unknown;
    size_t count = 0;

    void append(encode::Terms &terms, Term object) {
      (terms.constant(object) ? concrete[object.id()] : unknown).push_back(count++);
    }

    void visit(encode::Terms &terms, Term object, function_ref<void(size_t)> include) const {
      if (concrete.empty() || !terms.constant(object)) {
        for (size_t i = 0; i < count; ++i) include(i);
        return;
      }
      auto next = unknown.begin();
      if (auto it = concrete.find(object.id()); it != concrete.end())
        for (size_t i : it->second) {
          while (next != unknown.end() && *next < i) include(*next++);
          include(i);
        }
      while (next != unknown.end()) include(*next++);
    }
  };

  // At process termination all enabled writes and frees are final. In
  // particular the last worker may finish after main called pthread_exit.
  void threadLeaks(const ObjectBuckets &frees) {
    using Event = concurrency::Event;
    auto finished = [&](unsigned except) {
      Term done = except ? mainExited : t.boolean(true);
      for (unsigned i = 0; i < workers.size(); ++i)
        if (i + 1 != except)
          done = t.land(done, t.implies(workers[i].guard, events.events[workers[i].end].guard));
      return done;
    };
    Term complete = t.land(mainExited, finished(0)), ended = complete;
    for (const auto &entry : processExits) {
      if (!entry.normal) continue;
      const auto &exit = events.events[entry.event];
      ended = t.lor(ended, exit.guard);
      complete = t.lor(complete, t.land(exit.guard, finished(exit.thread)));
    }

    memory::Memory::LeakGraph graph;
    auto add = [&](auto &entry, Term condition) {
      if (t.isFalse(condition)) return;
      entry.singleGuard = t.boolean(true);
      entry.predicate = entry.predicate ? t.lor(entry.predicate, condition) : condition;
    };
    auto id = [&](Term p) { return t.constant(mem.object(p))->getZExtValue(); };
    ObjectBuckets heaps;
    for (const auto &heap : threadHeap) {
      heaps.append(t, mem.object(heap.pointer));
      Term live = heap.guard;
      frees.visit(t, mem.object(heap.pointer), [&](size_t i) {
        const auto &f = threadFrees[i];
        live = t.land(live, t.lnot(t.land(f.guard, t.eq(heap.pointer, f.pointer))));
      });
      add(graph.live[id(heap.pointer)], live);
      if (mem.isLibraryHeld(id(heap.pointer)))
        add(graph.rooted[id(heap.pointer)], live);
      else
        add(graph.lost[id(heap.pointer)], live);
    }
    auto root = [&](Term guard, Term p) {
      heaps.visit(t, mem.object(p), [&](size_t i) {
        Term target = threadHeap[i].pointer;
        add(graph.rooted[id(target)], t.land(guard, t.eq(mem.object(target), mem.object(p))));
      });
    };
    for (auto [guard, p] : threadExitRoots)
      root(guard, p);

    // Conflicting writes have distinct SC clocks. Mask a byte only where a
    // later enabled write aliases that byte, including a conditional RMW.
    struct FinalByte { Term address, value, guard; };
    std::vector<const Event *> writes;
    for (const auto &e : events.events)
      if (e.memory && (e.kind == Event::Write || e.kind == Event::RMW))
        writes.push_back(&e);
    // The address is an object/offset pair. A constant address can alias
    // its own bucket, a symbolic offset on the same object, or any write
    // with a symbolic owner. Keep the original event order in every list.
    struct ObjectWrites {
      SmallVector<size_t, 4> all, symbolic;
    };
    DenseMap<const void *, ObjectWrites> byObject;
    DenseMap<const void *, SmallVector<size_t, 1>> exact;
    SmallVector<size_t, 4> unknown;
    for (size_t i = 0; i < writes.size(); ++i) {
      Term address = writes[i]->object, owner = mem.object(address);
      if (!t.constant(owner)) {
        unknown.push_back(i);
        continue;
      }
      auto &bucket = byObject[owner.id()];
      bucket.all.push_back(i);
      if (t.constant(address))
        exact[address.id()].push_back(i);
      else
        bucket.symbolic.push_back(i);
    }
    auto candidates = [&](Term address, auto visit) {
      Term owner = mem.object(address);
      if (!t.constant(owner)) {
        for (size_t i = 0; i < writes.size(); ++i)
          visit(i);
        return;
      }
      ArrayRef<size_t> lists[3] = {{}, {}, unknown};
      if (auto it = byObject.find(owner.id()); it != byObject.end()) {
        if (t.constant(address)) {
          if (auto at = exact.find(address.id()); at != exact.end())
            lists[0] = at->second;
          lists[1] = it->second.symbolic;
        } else
          lists[0] = it->second.all;
      }
      // These lists are disjoint. Merge them to keep the same masking
      // order and the same nested byte choices as a full scan.
      for (;;) {
        ArrayRef<size_t> *next = nullptr;
        for (auto &list : lists)
          if (!list.empty() && (!next || list.front() < next->front()))
            next = &list;
        if (!next)
          return;
        visit(next->front());
        *next = next->drop_front();
      }
    };

    std::vector<FinalByte> bytes;
    bytes.reserve(writes.size());
    for (const Event *w : writes) {
      Term last = w->guard;
      candidates(w->object, [&](size_t i) {
        const Event *other = writes[i];
        if (other->clock == w->clock) return;
        Term alias = t.eq(w->object, other->object);
        if (t.isFalse(alias)) return;
        Term later = t.land(other->guard, t.ult(w->clock, other->clock));
        last = t.land(last, t.lnot(t.land(alias, later)));
      });
      bytes.push_back({w->object, w->value, last});
    }
    // A pointer store is a single SC instruction. All its bytes share
    // provenance and are either intact or replaced, unless another store
    // overlaps only part of the representation. Do not infer reachability
    // from surviving fragments, or a leak from their absence.
    Term partial = t.boolean(false);
    for (size_t begin = 0, end; begin < bytes.size(); begin = end) {
      end = begin + 1;
      while (end < bytes.size() && writes[end]->clock == writes[begin]->clock)
        ++end;
      Term value = bytes[begin].value;
      Term prov = t.extract(value, value.width() - 1, 8);
      // A concrete non-heap provenance (including integer bytes) cannot
      // contribute an edge or a partial heap pointer.
      if (t.constant(prov) && heaps.unknown.empty() && !heaps.concrete.contains(prov.id()))
        continue;
      Term any = bytes[begin].guard, all = any;
      for (size_t i = begin + 1; i < end; ++i) {
        any = t.lor(any, bytes[i].guard);
        all = t.land(all, bytes[i].guard);
      }
      heaps.visit(t, prov, [&](size_t j) {
        Term target = threadHeap[j].pointer;
        Term points = t.eq(prov, mem.object(target));
        if (t.isFalse(points)) return;
        partial = t.lor(partial, t.land(points, t.land(any, t.lnot(all))));
        Term owner = mem.object(bytes[begin].address);
        heaps.visit(t, owner, [&](size_t k) {
          if (j == k) return;
          Term source = threadHeap[k].pointer;
          Term edge = t.land(all, t.land(points, t.eq(owner, mem.object(source))));
          if (!t.isFalse(edge))
            add(graph.from[id(target)][id(source)], edge);
        });
      });
    }
    // Decode the final bytes of globals and suspended shared stack slots.
    // A foreign write may have replaced the pointer in the owner's frame.
    auto *ty = PointerType::get(threadMain->getContext(), 0);
    auto sharedRoots = [&](Term base, Type *type, Term live) {
      Term owner = mem.object(base);
      auto touches = [&](Term at) { return !t.isFalse(t.eq(owner, mem.object(at))); };
      if (t.constant(owner)) {
        if (!byObject.contains(owner.id()) &&
            none_of(unknown, [&](size_t i) { return touches(bytes[i].address); }))
          return;
      } else if (none_of(bytes, [&](const FinalByte &b) { return touches(b.address); }))
        return;
      for (Term slot : mem.rootSlots(base, type)) {
        memory::State snapshot = threadInitial;
        auto cells = mem.eventBytes(snapshot, slot, mem.pointerBits() / 8);
        Term changed = t.boolean(false);
        for (unsigned i = 0; i < cells.size(); ++i) {
          Term at = mem.advance(slot, t.bv(i, mem.pointerBits()));
          candidates(at, [&](size_t j) {
            const auto &b = bytes[j];
            Term hit = t.land(b.guard, t.eq(at, b.address));
            if (t.isFalse(hit)) return;
            changed = t.lor(changed, hit);
            cells[i].data = t.ite(hit, t.extract(b.value, 7, 0), cells[i].data);
            cells[i].prov = t.ite(hit, t.extract(b.value, b.value.width() - 1, 8), cells[i].prov);
          });
        }
        if (t.isFalse(changed)) continue;
        mem.eventBytes(snapshot, slot, std::move(cells));
        root(t.land(live, changed), mem.load(snapshot, slot, ty));
      }
    };
    for (const GlobalVariable &g : threadMain->getParent()->globals())
      if (g.hasInitializer() && !g.isConstant() && !g.isThreadLocal())
        sharedRoots(mem.global(&g), g.getValueType(), t.boolean(true));
    for (auto [owner, pointer, global] : tlsCopies) {
      Term live = t.boolean(false);
      for (const auto &entry : processExits)
        if (entry.normal && events.events[entry.event].thread == owner)
          live = t.lor(live, events.events[entry.event].guard);
      sharedRoots(pointer, global->getValueType(), live);
    }
    for (const auto &local : sharedStack)
      if (local.rooted) sharedRoots(local.pointer, nullptr, local.rooted);
    Term lost = mem.untracked(graph);
    Term known = t.land(complete, t.lnot(partial));
    auto loc = ir::location(*threadMain->getEntryBlock().begin());
    claim(checks::Property::MemoryLeak, loc, "dereference failure: forgotten memory", "", 0,
          t.land(known, lost), {threadMain, &leakCheck});
    // Suspended frames supply only proven roots. If some allocation is
    // still untracked, an unrecovered root could invalidate a leak report.
    claim(checks::Property::Unwinding, loc, "threaded memtrack requires intact pointers", "", 0,
          t.land(ended, partial), {threadMain, &threadPointers});
    claim(checks::Property::Unwinding, loc, "threaded memtrack requires suspended roots", "", 0,
          t.land(t.land(ended, t.lnot(complete)), lost), {threadMain, &threadHeap});
  }

  void resolveThreadMemory(const ObjectBuckets &frees) {
    mem.deferAddress = {};
    auto known = std::move(mem.known);
    auto decide = std::move(mem.decideCondition);
    mem.known = {};
    mem.decideCondition = {};
    Term context = mem.getContext();
    mem.setContext(t.boolean(true));
    auto restore = llvm::scope_exit([&] {
      mem.known = std::move(known);
      mem.decideCondition = std::move(decide);
      mem.setContext(context);
      mem.addressExists = {};
    });
    // Construction order is not allocation order. Decode against the complete
    // object set, without the last constructed thread's path facts.
    for (const auto &conversion : threadAddresses) {
      mem.addressExists = [&](uint64_t id, Term exists) {
        for (const auto &heap : threadHeap) {
          if (mem.object(heap.pointer) != t.bv(id, mem.object(heap.pointer).width())) continue;
          Term visible = t.land(exists, t.ult(heap.clock, conversion.clock));
          if (!heap.reused || threadFrees.empty()) return visible;
          // Decode to the newest matching generation in schedule order.
          // A smaller replacement does not cover the old block's tail.
          for (const auto &next : threadHeap) {
            if (&next == &heap) continue;
            Term between = t.land(t.ult(heap.clock, next.clock),
                                  t.ult(next.clock, conversion.clock));
            Term offset = t.sub(conversion.address, mem.address(next.pointer));
            Term covers = t.ule(offset, mem.size(mem.object(next.pointer)));
            visible = t.land(visible, t.lnot(t.land(next.guard, t.land(between, covers))));
          }
          return visible;
        }
        return exists;
      };
      t.addConstraint(t.eq(conversion.pointer, mem.convertAddress(conversion.address)));
    }
    mem.addressExists = {};
    // Main is constructed before worker allocations. Resolve initial byte
    // sources only now, after every allocation's zero/garbage state is known.
    for (auto &event : events.events)
      if (event.memory && (event.kind == concurrency::Event::Read ||
                           event.kind == concurrency::Event::RMW)) {
        auto byte = mem.eventBytes(threadInitial, event.object, 1).front();
        event.initialValue = t.concat(byte.prov, byte.data);
      }
    if (tracksLeaks() && !threadHeap.empty())
      threadLeaks(frees);
  }

  // A prefix can stop anywhere. Only a genuine wait in the final state
  // disables a live thread. In particular a failed acquisition's SC read
  // is unconstrained, so consult the owners after *all* successful events.
  void checkDeadlock() {
    Term savedClock = trace.clock;
    unsigned savedThread = trace.thread;
    auto restore = llvm::scope_exit([&] {
      trace.clock = savedClock;
      trace.thread = savedThread;
    });
    std::vector<Term> blocked(workers.size() + 1, t.boolean(false));
    // These are observations of the final state, after every event clock.
    trace.clock = t.bv(UINT64_MAX, 64);
    auto record = [&](unsigned thread, Term guard, const CallBase &call) {
      blocked[thread] = t.lor(blocked[thread], guard);
      trace.thread = thread;
      trace.add(Step::Blocked, guard, ir::location(call), ir::calledFunction(call)->getName());
    };
    for (const auto &wait : lockWaits) {
      Term held = t.boolean(false);
      for (const auto &owner : mutexCertificates)
        if (owner.identity == wait.identity)
          held = t.lor(held, owner.held);
      record(wait.thread, t.land(wait.guard, held), *wait.call);
    }
    for (const auto &join : lifecycle) {
      if (join.detach) continue;
      unsigned thread = events.events[join.event].thread;
      Term pending = t.boolean(false);
      for (unsigned i = 0; i < workers.size(); ++i) {
        if (thread == i + 1) continue;
        Term selected = t.eq(join.handle, t.bv(i + 1, join.handle.width()));
        if (t.isFalse(selected)) continue;
        Term live = t.land(workers[i].guard, t.lnot(events.events[workers[i].end].guard));
        pending = t.lor(pending, t.land(selected, live));
      }
      Term waiting = t.land(join.attempt, t.land(t.lnot(join.guard), pending));
      record(thread, waiting, *join.call);
      // Concurrent joins of a single target are outside the admitted dialect.
      for (const auto &other : lifecycle)
        if (other.event != join.event)
          synchronizationInvalid.push_back(t.land(waiting, t.land(other.attempt,
              t.eq(join.handle, other.handle))));
    }

    Term stopped = t.lor(mainExited, blocked[0]), any = blocked[0];
    for (unsigned i = 0; i < workers.size(); ++i) {
      const auto &worker = workers[i];
      Term inactive = t.lor(t.lnot(worker.guard), events.events[worker.end].guard);
      stopped = t.land(stopped, t.lor(inactive, blocked[i + 1]));
      any = t.lor(any, blocked[i + 1]);
    }
    for (const auto &entry : processExits)
      stopped = t.land(stopped, t.lnot(events.events[entry.event].guard));
    trace.thread = 0;
    ir::SourceLoc loc{"<unknown>", 0, 0, threadMain->getName().str()};
    if (auto *scope = threadMain->getSubprogram()) {
      loc.file = ir::fileName(scope->getFile(), scope);
      loc.line = scope->getLine();
    }
    claim(checks::Property::Deadlock, loc,
          "deadlock: every live thread is blocked", "", 0, t.land(stopped, any),
          {threadMain, &lockWaits});
  }

  // An access can start just after its previous distinct clock (or its
  // creator), and finishes at its SC clock. Overlapping these intervals
  // models a shadow flag held across the access. Both guards must hold in
  // the same schedule. A join or lock handoff between the two necessarily
  // places the later interval after the earlier access has finished.
  void checkDataRaces() {
    const auto &accesses = threadMemoryAdmission;
    const auto &log = events.events;
    if (accesses.size() < 2 || llvm::all_of(accesses, [&](const auto &access) {
          return log[access.event].thread == log[accesses.front().event].thread;
        }))
      return;

    // Accesses are appended in event order. Every marker and byte of
    // one operation has the same preceding distinct clock.
    struct AccessInfo { Term object, offset, startClock; bool aligned; };
    uint64_t widest = 1;
    std::vector<AccessInfo> info;
    info.reserve(accesses.size());
    size_t next = 0;
    Term start;
    for (const auto &access : accesses) {
      assert(next <= access.event + 1);
      while (next <= access.event) {
        const auto &event = log[next];
        if (!next || log[next - 1].thread != event.thread)
          start = event.thread ? log[workers[event.thread - 1].create].clock : t.bv(0, 64);
        else if (log[next - 1].clock != event.clock)
          start = log[next - 1].clock;
        ++next;
      }
      Term offset = mem.offset(access.pointer);
      bool aligned = std::has_single_bit(access.bytes) &&
                     (access.bytes == 1 || t.knownBits(offset).countMinTrailingZeros() >= unsigned(std::countr_zero(access.bytes)));
      info.push_back({mem.object(access.pointer), offset, start, aligned});
      widest = std::max(widest, access.bytes);
    }

    // An access fits in at most two adjacent cells if the cell size is
    // the next power of two at least as large as the widest access. Align
    // the endpoints modulo the pointer width so wrapping is adjacent too.
    // Object and offset are independent: even a symbolic object can have
    // a fixed offset. Keep unknowns in each index as unconditional matches.
    unsigned shift = std::bit_width(widest - 1);
    uint64_t mask = shift >= 64 ? 0 : (UINT64_MAX << shift);
    mask &= UINT64_MAX >> (64 - mem.pointerBits());
    auto cells = [&](size_t i) -> std::optional<std::pair<uint64_t, uint64_t>> {
      const auto *offset = t.constant(info[i].offset);
      if (!offset || !accesses[i].bytes)
        return std::nullopt;
      uint64_t x = offset->getZExtValue();
      return std::pair{x & mask, (x + accesses[i].bytes - 1) & mask};
    };
    using Bucket = SmallVector<size_t, 4>;
    using Index = DenseMap<uint64_t, Bucket>;
    Index objects, offsets;
    Bucket unknownObject, unknownOffset;
    auto lookup = [](const Index &index, uint64_t key) -> ArrayRef<size_t> {
      auto it = index.find(key);
      return it == index.end() ? ArrayRef<size_t>() : ArrayRef<size_t>(it->second);
    };

    // Only index completed thread runs. Pick the smaller candidate list,
    // merging in ledger order to retain the first race and property IDs.
    size_t first = 0;
    for (size_t i = 0; i < accesses.size(); ++i) {
      const auto &a = accesses[i];
      unsigned later = log[a.event].thread;
      if (later != log[accesses[first].event].thread)
        for (; first < i; ++first) {
          if (const auto *id = t.constant(info[first].object))
            objects[id->getZExtValue()].push_back(first);
          else
            unknownObject.push_back(first);
          if (auto span = cells(first)) {
            offsets[span->first].push_back(first);
            if (span->first != span->second)
              offsets[span->second].push_back(first);
          } else {
            unknownOffset.push_back(first);
          }
        }

      if (!first)
        continue;
      ArrayRef<size_t> left, right, unknown;
      size_t count = first;
      if (const auto *id = t.constant(info[i].object)) {
        left = lookup(objects, id->getZExtValue());
        unknown = unknownObject;
        count = left.size() + unknown.size();
      }
      if (auto span = cells(i); span && count > unknownOffset.size()) {
        auto lo = lookup(offsets, span->first);
        ArrayRef<size_t> hi;
        if (span->first != span->second)
          hi = lookup(offsets, span->second);
        size_t total = lo.size() + hi.size() + unknownOffset.size();
        if (total < count) {
          left = lo;
          right = hi;
          unknown = unknownOffset;
          count = total;
        }
      }
      // A pair spanning both cells occurs in both ordered lists.
      auto front = [first](ArrayRef<size_t> list) { return list.empty() ? first : list.front(); };
      for (size_t k = 0; k < count;) {
        size_t j = k;
        if (count == first) {
          ++k;
        } else {
          j = std::min({front(left), front(right), front(unknown)});
          for (auto *list : {&left, &right, &unknown})
            if (front(*list) == j) {
              *list = list->drop_front();
              ++k;
            }
        }
        const auto &b = accesses[j];
        unsigned earlier = log[b.event].thread;
        if (later == earlier || (!a.write && !b.write)) continue;
        Term bothAtomic = t.land(a.atomic, b.atomic);
        if (t.isTrue(bothAtomic)) continue;
        // Workers follow their creators in collection order. Every ancestor
        // access up to and including the create precedes the whole subtree.
        unsigned child = later;
        while (child && workers[child - 1].parent != earlier)
          child = workers[child - 1].parent;
        if (child && b.event <= workers[child - 1].create) continue;
        if (any_of(a.locks, [&](Term lock) { return is_contained(b.locks, lock); }))
          continue;
        Term alias = t.eq(info[i].object, info[j].object);
        if (t.isFalse(alias)) continue;
        Term x = info[i].offset, y = info[j].offset;
        unsigned w = x.width();
        Term overlap;
        // Equal-size aligned intervals are identical or disjoint, including
        // at the modular boundary of the offset domain.
        if (a.bytes == b.bytes && info[i].aligned && info[j].aligned) {
          overlap = t.eq(x, y);
        } else if (a.bytes > 0 && b.bytes > 0 && a.bytes <= UINT64_MAX - b.bytes &&
                   (w >= 64 || a.bytes + b.bytes - 1 < (uint64_t(1) << w))) {
          overlap = t.ult(t.add(t.sub(x, y), t.bv(a.bytes - 1, w)),
                          t.bv(a.bytes + b.bytes - 1, w));
        } else {
          overlap = t.lor(t.ult(t.sub(x, y), t.bv(b.bytes, w)),
                          t.ult(t.sub(y, x), t.bv(a.bytes, w)));
        }
        if (t.isFalse(overlap)) continue;
        Term conflict = t.land(t.land(a.guard, b.guard), t.land(alias, overlap));
        // A failed compare-exchange only reads.
        auto writes = [&](const auto &access) {
          return access.written ? access.written : t.boolean(access.write);
        };
        conflict = t.land(conflict, t.land(t.lnot(bothAtomic), t.lor(writes(a), writes(b))));
        conflict = t.land(conflict, t.land(t.ult(info[i].startClock, b.clock),
                                           t.ult(info[j].startClock, a.clock)));
        auto other = ir::location(*b.inst);
        unsigned slot = claim(
            checks::Property::DataRace, ir::location(*a.inst),
            "data race with " + other.function + " at " + other.file + ":" +
                std::to_string(other.line),
            "", 0, conflict, {a.inst, b.inst});
        trace.racePeers.try_emplace(slot, std::move(other));
      }
    }
  }

  // Move each enabled prefix left to its successful acquisition. No
  // foreign successful acquire can intervene before release. Failed
  // blocking calls have no state transition and deadlock observes final
  // owners. Trylock, destruction and unchecked releases can observe or
  // change ownership, so they invalidate this argument. Key creation,
  // deletion and use order each other outside the byte audit.
  void collapseMutexSections() {
    if (acquisitions.empty() || releases.empty() || opts.dataRaceCheck || atomicRegions ||
        !syncObjects.empty() || !threadHeap.empty() || !threadFrees.empty() || !keyUses.empty() ||
        !keys.empty())
      return;
    const auto &log = events.events;
    size_t spawn = log.size();
    for (const auto &worker : workers) spawn = std::min(spawn, worker.create);
    for (auto [i, init] : mutexUses)
      if (!acquisitions.contains(i) && !releases.contains(i) && !(init && i < spawn))
        return;

    // Only uninterrupted pairs in the collected ledger. A conditional
    // acquire may be bypassed, so prove every interior guard implies
    // acquisition. Never require a release (or any continuation).
    std::vector<concurrency::Events::Section> sections;
    std::vector<Term> owner(log.size());
    Term bad = t.boolean(false);
    for (size_t n = 1; n < mutexUses.size(); ++n) {
      size_t a = mutexUses[n - 1].first, b = mutexUses[n].first;
      if (!acquisitions.contains(a) || !releases.contains(b) ||
          log[a].thread != log[b].thread || log[a].object != log[b].object)
        continue;
      size_t first = a;
      while (first && log[first - 1].clock == log[a].clock) --first;
      // The call's marker, and one for local steps before it, share its clock.
      if (any_of(make_range(log.begin() + first, log.begin() + a),
                 [](const auto &e) { return e.kind != concurrency::Event::Local; }) ||
          (b + 1 < log.size() && log[b + 1].clock == log[b].clock) ||
          any_of(processExits, [&](const ProcessExit &e) { return first <= e.event && e.event <= b; }))
        continue;
      bool local = true;
      for (size_t i = a + 1; i < b; ++i)
        local &= log[i].memory || log[i].kind == concurrency::Event::Local;
      if (!local) continue;
      sections.push_back({first, b});
      Term active = t.boolean(false);
      for (size_t i = a + 1; i <= b; ++i) {
        active = t.lor(active, log[i].guard);
        owner[i] = log[a].object;
      }
      bad = t.lor(bad, t.land(active, t.lnot(log[a].guard)));
    }
    if (sections.empty()) return;

    // Audit every possibly conflicting byte, including symbolic aliases
    // and pointer provenance. A foreign access after joining this worker
    // or before any spawn already lies outside the section.
    // A symbolic address only obscures its own complete region. If a
    // region is unknown, conservatively group all symbolic conflicts.
    DenseSet<const void *> symbolic;
    bool unknown = false;
    for (size_t i = spawn; i < log.size(); ++i) {
      const auto &e = log[i];
      if (!e.memory) continue;
      unknown |= !e.region;
      if (!t.constant(e.object)) symbolic.insert(e.region);
    }
    DenseMap<const void *, SmallVector<size_t, 4>> cells, regions;
    auto bucket = [&](const concurrency::Event &e) -> SmallVector<size_t, 4> & {
      if (symbolic.empty() || (!unknown && !symbolic.contains(e.region)))
        return cells[e.object.id()];
      return regions[unknown ? nullptr : e.region];
    };
    for (size_t i = spawn; i < log.size(); ++i)
      if (log[i].memory)
        bucket(log[i]).push_back(i);
    DenseMap<unsigned, SmallVector<const LifecycleCall *, 4>> joins;
    for (const auto &join : lifecycle)
      if (!join.detach)
        joins[log[join.event].thread].push_back(&join);
    for (size_t i = spawn; i < log.size(); ++i) {
      const auto &a = log[i];
      if (!a.memory || !owner[i]) continue;
      for (size_t j : bucket(a)) {
        const auto &b = log[j];
        if (a.thread == b.thread || owner[i] == owner[j] ||
            (a.kind == concurrency::Event::Read && b.kind == concurrency::Event::Read))
          continue;
        Term alias = t.eq(a.object, b.object);
        if (t.isFalse(alias)) continue;
        Term conflict = t.land(alias, t.land(a.guard, b.guard));
        if (t.isFalse(conflict)) continue;
        if (a.thread)
          for (const auto *join : joins[b.thread]) {
            if (join->event >= j) continue;
            conflict = t.land(conflict, t.lnot(t.land(join->guard,
                t.eq(join->handle, t.bv(a.thread, join->handle.width())))));
            if (t.isFalse(conflict)) break;
          }
        bad = t.lor(bad, conflict);
      }
    }
    if (t.isFalse(bad) || encode::checked(s, s.checkSatAssuming({t.queryTerm(bad)})) ==
                              camada::CheckResult::UNSAT)
      events.sections = std::move(sections);
  }

  void finishThreads() {
    // Workers are collected after their creators. Nested creates extend this
    // queue; identities are occurrences, not functions or handle addresses.
    mainExited = t.boolean(false);
    for (const auto &r : threadReturns)
      mainExited = t.lor(mainExited, r.guard);
    threadReturns.clear();
    mainExited = destroyKeys(mainExited);
    if (!exposedTLS.empty()) {
      Term clock = enc.fresh(Type::getInt64Ty(threadMain->getContext()), "sc_main_tls_end");
      size_t end = events.events.size();
      for (size_t i = 0; i < end; ++i)
        if (!events.events[i].thread) events.edges.push_back({i, end});
      events.events.push_back({concurrency::Event::End, 0, end, mainExited, clock});
    }
    for (unsigned index = 0; index < workers.size(); ++index) {
      auto worker = workers[index];
      trace.thread = index + 1;
      // An initialization before the create happens before every worker
      // event. No later write stores the uninitialized value, so it holds.
      for (auto [identity, initialized] : worker.initialized)
        mutexCertificates.push_back({trace.thread, identity, t.boolean(false), initialized});
      enc.facts = {};
      auto mark = enc.markBindings();
      if (!worker.function->arg_empty()) {
        auto *arg = worker.function->getArg(0);
        // An integer sent through void * can numerically coincide with a
        // private object. Audit all callers and uses once per worker before
        // walking any conversion. Later memory accesses still need admission.
        if (auditedArguments.insert(arg).second)
          analysis::collectNumericPointers(*threadMain, arg, numericArguments);
        enc.bind(arg, worker.argument);
      }
      size_t start = events.events.size();
      threadPhiDefined.clear();
      undefinedThreadResult = t.boolean(false);
      // Initial bytes belong to each instance; published pointers retain this identity
      // after the declaration is rebound for the next worker.
      for (auto [global, original] : exposedTLS) {
        const auto &dl = mem.layout();
        uint64_t size = dl.getTypeAllocSize(global->getValueType()).getFixedValue();
        mem.observing = observed(global);
        Term pointer = mem.allocate(t.bv(size, mem.pointerBits()),
            global->getPointerAlignment(dl).value(), worker.guard, true,
            memory::Memory::Kind::Static);
        mem.copy(threadInitial, pointer, original, size);
        mem.bindGlobal(global, pointer);
        tlsCopies.push_back({trace.thread, pointer, global});
      }
      Frame result = function(*worker.function, worker.guard, threadInitial);
      workers[index].defined = t.lnot(undefinedThreadResult);
      if (start == events.events.size())
        throw Unsupported("empty worker event structure");
      events.edges.push_back({worker.create, start});
      for (auto &arrival : result.returns) {
        rememberThreadExit(arrival.guard, arrival.mem);
        threadReturns.push_back({arrival.guard, arrival.value, events.events.size()});
      }
      Term returned = t.boolean(false);
      Term value = t.symbol("sc_return_" + std::to_string(index), mem.pointerSort());
      for (auto &r : threadReturns) {
        returned = t.lor(returned, r.guard);
        t.addConstraint(t.lor(t.lnot(r.guard), t.eq(value, r.value)));
      }
      workers[index].returns = std::exchange(threadReturns, {});
      returned = destroyKeys(returned);
      size_t end = events.events.size();
      Term clock = enc.fresh(Type::getInt64Ty(worker.function->getContext()), "sc_end");
      events.events.push_back({concurrency::Event::End, trace.thread, end, returned, clock});
      workers[index].end = end;
      workers[index].result = value;
      enc.restoreBindings(mark);
      for (auto [global, original] : exposedTLS) mem.bindGlobal(global, original);
    }
    ObjectBuckets frees;
    for (const auto &f : threadFrees)
      frees.append(t, mem.object(f.pointer));
    resolveThreadMemory(frees);
    SmallPtrSet<const Value *, 32> seen;
    for (const CallBase *self : selfHandles) auditHandle(self, seen);
    bool changed;
    do {
      changed = false;
      for (auto [load, address] : threadLoads)
        if (!seen.contains(load) && any_of(threadHandles, [&](Term handle) {
              if (mem.object(handle) != mem.object(address)) return false;
              const APInt *left = t.constant(mem.offset(handle));
              const APInt *right = t.constant(mem.offset(address));
              if (!left || !right) return true;
              uint64_t h = left->getLimitedValue(), a = right->getLimitedValue();
              return h <= a ? a - h < mem.pointerBits() / 8
                            : h - a < mem.layout().getTypeStoreSize(load->getType());
            })) {
          auditHandle(load, seen);
          changed = true;
        }
      for (const ThreadCopy &copy : threadCopies)
        for (size_t i = 0; i < threadHandles.size(); ++i)
          if (Term cell = copiedCell(copy, threadHandles[i], true);
              cell && !is_contained(threadHandles, cell)) {
            threadHandles.push_back(cell);
            changed = true;
          }
    } while (changed);
    for (Term handle : threadHandles) {
      bool storage = any_of(threadLocals, [&](auto local) { return local.second == mem.object(handle); });
      for (const GlobalVariable &g : threadMain->getParent()->globals())
        storage |= mem.object(handle) == mem.object(mem.global(&g));
      if (storage) continue;
      // A heap cell can initially contain arbitrary bytes. Require an
      // earlier create at this cell on every path that reads it. No other
      // write may manufacture an opaque identity, even via an alias.
      for (const auto &access : threadMemoryAdmission) {
        if (access.pointer != handle) continue;
        Term initialized = t.boolean(false);
        for (const auto &create : handleCreates) {
          if (create.pointer != handle) continue;
          Term ordered = access.write ? t.boolean(create.clock == access.clock)
                                      : t.ult(create.clock, access.clock);
          initialized = t.lor(initialized, t.land(create.guard, ordered));
        }
        synchronizationInvalid.push_back(t.land(access.guard, t.lnot(initialized)));
      }
    }
    checkHandleComparisons(seen);
    auto handleValue = [&](const Value *value) {
      const auto *constant = dyn_cast<ConstantInt>(value);
      return seen.contains(value) || (constant && constant->isZero());
    };
    // Copies preserve opaque identities; arbitrary numeric definitions do not.
    // In particular, assigning 1 must not guess occurrence number one.
    for (const Value *value : seen) {
      if (const auto *phi = dyn_cast<PHINode>(value)) {
        for (const Value *incoming : phi->incoming_values())
          if (!handleValue(incoming))
            throw Unsupported("numeric value merged into pthread handle");
      } else if (const auto *select = dyn_cast<SelectInst>(value)) {
        if (!handleValue(select->getTrueValue()) || !handleValue(select->getFalseValue()))
          throw Unsupported("numeric value selected as pthread handle");
      } else if (const auto *argument = dyn_cast<Argument>(value)) {
        for (const User *user : argument->getParent()->users())
          if (const auto *call = dyn_cast<CallBase>(user))
            if (argument->getArgNo() >= call->arg_size() ||
                !handleValue(call->getArgOperand(argument->getArgNo())))
              throw Unsupported("numeric argument supplied as pthread handle");
      } else if (const auto *call = dyn_cast<CallBase>(value)) {
        if (const Function *f = ir::calledFunction(*call); f && !f->isDeclaration())
          for (const BasicBlock &block : *f)
            if (const auto *ret = dyn_cast<ReturnInst>(block.getTerminator()))
              if (ret->getReturnValue() && !handleValue(ret->getReturnValue()))
                throw Unsupported("numeric return supplied as pthread handle");
      }
    }
    // Bucket by the same exact object term used by the overlap audit.
    DenseMap<const void *, SmallVector<size_t, 1>> storesByObject;
    DenseMap<const LoadInst *, SmallVector<Term, 1>> addressesByLoad;
    DenseSet<const void *> initializedGlobals;
    if (!threadHandles.empty() || !seen.empty() || !lifecycle.empty()) {
      for (size_t i = 0; i < threadStores.size(); ++i)
        storesByObject[mem.object(threadStores[i].second).id()].push_back(i);
      for (auto [load, address] : threadLoads)
        addressesByLoad[load].push_back(address);
      for (const GlobalVariable &global : threadMain->getParent()->globals())
        if (global.hasInitializer())
          if (Term p = mem.globalIfAny(&global))
            initializedGlobals.insert(mem.object(p).id());
    }
    auto auditCell = [&](const LoadInst *load, Term address) {
      auto id = mem.object(address).id();
      if (auto it = storesByObject.find(id); it != storesByObject.end())
        for (size_t i : it->second) {
          auto [store, destination] = threadStores[i];
          const APInt *left = t.constant(mem.offset(destination));
          const APInt *right = t.constant(mem.offset(address));
          uint64_t stored = mem.layout().getTypeStoreSize(store->getValueOperand()->getType());
          uint64_t loaded = mem.layout().getTypeStoreSize(load->getType());
          if (left && right &&
              (left->getLimitedValue() <= right->getLimitedValue()
                   ? right->getLimitedValue() - left->getLimitedValue() >= stored
                   : left->getLimitedValue() - right->getLimitedValue() >= loaded))
            continue;
          if (destination != address ||
              mem.layout().getTypeStoreSize(store->getValueOperand()->getType()) !=
                  mem.layout().getTypeStoreSize(load->getType()))
            throw Unsupported("partial pthread handle overwrite");
          if (threadUninitialized(store->getValueOperand()) &&
              none_of(threadLocals, [&](const auto &local) {
                return local.second == mem.object(destination);
              }))
            throw Unsupported("uninitialized value written to shared pthread handle");
          if (!threadUninitialized(store->getValueOperand()) &&
              !handleValue(store->getValueOperand()))
            throw Unsupported("pthread handle overwritten numerically");
        }
      if (initializedGlobals.contains(id)) {
        Term zero = t.eq(mem.load(threadInitial, address, load->getType()),
                         t.bv(0, load->getType()->getIntegerBitWidth()));
        // Initial bytes may remain array reads rather than fold to zero.
        // Prove the admission condition after all SC constraints are added.
        if (!t.isTrue(zero)) handleInvalid.push_back(t.lnot(zero));
      }
    };
    SmallVector<std::pair<const LoadInst *, Term>, 8> handleLoads;
    for (auto entry : threadLoads)
      if (seen.contains(entry.first)) handleLoads.push_back(entry);
    for (size_t i = 0; i < handleLoads.size(); ++i) {
      auto [load, address] = handleLoads[i];
      auditCell(load, address);
      // Bytes that a whole copy put there come under the same rules.
      for (const ThreadCopy &copy : threadCopies)
        if (Term from = copiedCell(copy, address, false))
          if (std::pair entry{load, from}; !is_contained(handleLoads, entry))
            handleLoads.push_back(entry);
    }

    // A pointer read from shared memory is decoded symbolically. For a
    // direct lifecycle use, require each read to select an audited global
    // cell or an earlier create in heap storage. A heap node may contain
    // arbitrary bytes until the create actually writes its handle.
    SmallPtrSet<const Instruction *, 4> indirectHandles;
    for (const auto &op : lifecycle) {
      auto *load = dyn_cast<LoadInst>(op.call->getArgOperand(0));
      if (!load || !load->hasOneUse() || !load->getType()->isIntegerTy(mem.pointerBits()) ||
          indirectHandles.contains(load))
        continue;
      auto addresses = addressesByLoad.find(load);
      ArrayRef<Term> instances;
      if (addresses != addressesByLoad.end()) instances = addresses->second;
      // Audit every dynamic instance, including indirect list traversal.
      if (seen.contains(load) &&
          (threadHeap.empty() || all_of(instances, [&](Term p) {
            return is_contained(threadHandles, p);
          })))
        continue;
      if (any_of(instances, [&](Term p) {
            return any_of(threadLocals, [&](auto local) { return local.second == mem.object(p); });
          }))
        continue;
      SmallVector<Term, 4> cells;
      for (Term handle : threadHandles)
        if (t.constant(mem.offset(handle)) &&
            initializedGlobals.contains(mem.object(handle).id())) {
          auditCell(load, handle);
          cells.push_back(handle);
        }
      if (cells.empty() && (threadHeap.empty() || handleCreates.empty())) continue;
      for (const auto &access : threadMemoryAdmission) {
        if (access.inst != load) continue;
        Term matches = t.boolean(false);
        for (Term cell : cells)
          matches = t.lor(matches, mem.equal(access.pointer, cell));
        // The exact-cell audit above excludes other writes to heap
        // handles. The shared access checks below still prove bounds,
        // lifetime and absence of overlapping writes through aliases.
        if (!threadHeap.empty()) {
          Term heapCell = t.boolean(false), created = t.boolean(false);
          for (const auto &heap : threadHeap)
            heapCell = t.lor(heapCell, t.eq(mem.object(access.pointer), mem.object(heap.pointer)));
          for (const auto &create : handleCreates) {
            Term same = mem.equal(access.pointer, create.pointer);
            if (t.isFalse(same)) continue;
            Term before = t.land(create.guard, t.ult(create.clock, access.clock));
            created = t.lor(created, t.land(same, before));
          }
          matches = t.lor(matches, t.land(heapCell, created));
        }
        synchronizationInvalid.push_back(t.land(access.guard, t.lnot(matches)));
        indirectHandles.insert(load);
        seen.insert(load);
      }
    }
    for (const auto &read : threadReadAdmission) {
      if (!seen.contains(read.load)) continue;
      claim(checks::Property::Unwinding, ir::location(*read.load),
            "pthread handle must be initialized", "", 0,
            t.land(read.attempt, t.lnot(read.initialized)), {read.load, &read});
      t.addConstraint(t.lor(t.lnot(read.completed), read.initialized));
    }
    // A worker can return the result of its own join. Build every returned
    // address before settling which results had theirs read.
    if (any_of(lifecycle, [&](const auto &join) {
          return join.result && mem.pointerAddressRead(join.result);
        }))
      for (auto &worker : workers) {
        worker.address = t.bv(0, mem.pointerBits());
        for (const auto &r : worker.returns)
          worker.address = t.ite(r.guard, mem.address(r.value), worker.address);
      }
    for (auto &join : lifecycle)
      if (join.result)
        join.address = mem.settlePointerAddress(join.result);
    for (const auto &join : lifecycle) {
      if (!seen.contains(join.call->getArgOperand(0)))
        throw Unsupported(join.detach ? "pthread_detach handle lacks create provenance"
                                      : "pthread_join handle lacks create provenance");
      Term valid = t.boolean(false), complete = t.boolean(false);
      for (unsigned index = 0; index < workers.size(); ++index) {
        const auto &worker = workers[index];
        const auto &end = events.events[worker.end];
        const auto &create = events.events[worker.create];
        const auto &event = events.events[join.event];
        Term selected = t.eq(join.handle, t.bv(index + 1, join.handle.width()));
        // Keep even false result claims so subsequent property IDs are stable.
        if (t.isFalse(selected)) {
          if (!join.detach)
            claim(checks::Property::Unwinding, ir::location(*join.call),
                  "observed thread result must be defined", "", 0,
                  t.boolean(false), {join.call, &worker});
          continue;
        }
        Term exists = t.land(worker.guard, t.ult(create.clock, event.clock));
        if (!join.detach && event.thread == index + 1)
          exists = t.boolean(false);
        // Both operations consume joinability. Keep an admission
        // obligation, and cut its continuation rather than inventing a result.
        for (const auto &other : lifecycle) {
          if (other.event == join.event) continue;
          const auto &prior = events.events[other.event];
          Term same = t.eq(other.handle, t.bv(index + 1, other.handle.width()));
          if (t.isFalse(same)) continue;
          exists = t.land(exists, t.lnot(t.land(prior.guard,
              t.land(same, t.ult(prior.clock, event.clock)))));
        }
        valid = t.lor(valid, t.land(selected, exists));
        // Detach neither waits for the end event nor observes its result.
        if (join.detach) continue;
        // A completed join with a known target orders the whole worker
        // before the continuation. An ambiguous handle establishes no
        // order with any particular worker.
        if (t.isTrue(selected) && event.thread != index + 1)
          events.edges.push_back({worker.end, join.event, join.guard});
        Term resultAllowed = join.observed ? worker.defined : t.boolean(true);
        claim(checks::Property::Unwinding, ir::location(*join.call),
              "observed thread result must be defined", "", 0,
              t.land(join.attempt, t.land(selected,
                  t.land(end.guard, t.lnot(resultAllowed)))), {join.call, &worker});
        complete = t.lor(complete, t.land(selected, t.land(exists,
            t.land(t.land(end.guard, resultAllowed), t.land(t.ult(end.clock, event.clock),
                                     t.land(t.eq(join.result, worker.result),
                                            join.address ? t.eq(join.address, worker.address)
                                                         : t.boolean(true)))))));
      }
      claim(checks::Property::Unwinding, ir::location(*join.call),
            join.detach ? "pthread_detach requires a joinable thread"
                        : "pthread_join requires a live unjoined thread", "", 0,
            t.land(join.attempt, t.lnot(valid)), {join.call, nullptr});
      t.addConstraint(t.lor(t.lnot(join.guard), join.detach ? valid : complete));
    }
    // Returning from main and process exit kill every outstanding thread.
    // A stopped prefix before that exit can still execute other threads.
    for (const auto &entry : processExits)
      for (size_t i = 0; i < events.events.size(); ++i) {
        if (i == entry.event) continue;
        const auto &a = events.events[i], &b = events.events[entry.event];
        if (a.thread != b.thread)
          t.addConstraint(t.lor(t.lnot(t.land(a.guard, b.guard)),
                               t.ult(a.clock, b.clock)));
      }
    if (events.events.size() >= UINT32_MAX)
      throw Unsupported("atomic occurrence token capacity");
    for (const auto &a : condWaits)
      for (const auto &b : condWaits) {
        if (&a == &b || t.isTrue(mem.equal(a.mutex, b.mutex))) continue;
        Term same = mem.equal(a.pointer, b.pointer);
        if (t.isFalse(same)) continue;
        Term aBeforeEndB = b.end ? t.lor(t.lnot(b.completed), t.ult(a.start, b.end)) : t.boolean(true);
        Term bBeforeEndA = a.end ? t.lor(t.lnot(a.completed), t.ult(b.start, a.end)) : t.boolean(true);
        synchronizationInvalid.push_back(t.land(t.land(a.guard, b.guard), t.land(same,
            t.land(t.lnot(mem.equal(a.mutex, b.mutex)), t.land(aBeforeEndB, bBeforeEndA)))));
      }
    for (const auto &resume : barrierResumes) {
      Term complete = t.boolean(false);
      for (size_t index : barrierArrivals) {
        const auto &arrival = events.events[index];
        if (arrival.object != resume.identity) continue;
        Term last = t.eq(t.urem(t.extract(arrival.readValue, 31, 0), resume.count),
                         t.sub(resume.count, t.bv(1, 32)));
        Term group = t.eq(t.udiv(resume.ticket, resume.count),
                         t.udiv(t.extract(arrival.readValue, 31, 0), resume.count));
        complete = t.lor(complete, t.land(arrival.guard,
            t.land(last, t.land(group, t.ult(arrival.clock, resume.clock)))));
      }
      threadRequire(resume.guard, complete);
      for (const auto &other : barrierResumes)
        if (other.identity == resume.identity) {
          Term same = t.eq(t.udiv(resume.ticket, resume.count),
                           t.udiv(other.ticket, resume.count));
          threadRequire(t.land(resume.guard, t.land(other.guard, same)),
                        t.eq(resume.choice, other.choice));
        }
    }
    resolveKeys();
    // Finish the complete points-to partition before either consumer. An
    // incomplete access leaves all regions unknown for both conflict audits.
    if (!eventRegionsUnknown)
      for (auto [index, site] : eventSites)
        events.events[index].region = eventRegions.getLeaderValue(site);
    collapseMutexSections();
    auto coverage = concurrency::sequentiallyConsistent(t, events);
    // Each lifetime obligation only compares uses of one identity.
    // Keep ledger order within each bucket, including conditional uses.
    auto usesByIdentity = [&](const auto &uses) {
      DenseMap<const void *, SmallVector<size_t, 4>> byIdentity;
      if (any_of(uses, [](const auto &use) { return use.second; }))
        for (auto [index, init] : uses)
          byIdentity[events.events[index].object.id()].push_back(index);
      return byIdentity;
    };
    auto syncIndex = usesByIdentity(syncUses);
    for (auto [index, init] : syncUses) {
      if (!init) continue;
      const auto &e = events.events[index];
      for (size_t other : syncIndex[e.object.id()]) {
        const auto &before = events.events[other];
        if (other != index)
          synchronizationInvalid.push_back(t.land(e.guard, t.land(before.guard,
                                                    t.ult(before.clock, e.clock))));
      }
    }
    if (!mutexDestructions.empty()) {
      DenseMap<const void *, SmallVector<const MutexAttempt *, 4>> attempts;
      for (const auto &use : mutexAttempts)
        attempts[use.identity.id()].push_back(&use);
      for (size_t index : mutexDestructions) {
        const auto &destroy = events.events[index];
        for (const auto *use : attempts[destroy.object.id()])
          if (use->clock != destroy.clock)
            synchronizationInvalid.push_back(t.land(destroy.guard, t.land(use->guard,
                t.lnot(t.ult(use->clock, destroy.clock)))));
      }
    }
    auto mutexIndex = usesByIdentity(mutexUses);
    for (auto [index, init] : mutexUses) {
      if (!init) continue;
      const auto &e = events.events[index];
      for (size_t other : mutexIndex[e.object.id()]) {
        const auto &before = events.events[other];
        bool orderedAfter = before.thread == e.thread && other > index;
        if (e.thread == 0 && before.thread != 0 &&
            workers[before.thread - 1].create > index)
          orderedAfter = true;
        if (other != index && !orderedAfter)
          synchronizationInvalid.push_back(t.land(e.guard, t.land(before.guard,
                                                    t.ult(before.clock, e.clock))));
      }
    }
    // Worker construction order says nothing about allocation order. Resolve
    // the predicates recorded at each instruction against the complete ledger.
    auto released = [&](Term p, Term clock, bool validOnly = false) {
      Term dead = t.boolean(false);
      auto consider = [&](size_t i) {
        const auto &f = threadFrees[i];
        if (clock == f.clock) return;
        Term match = t.land(f.guard, t.eq(p, f.pointer));
        if (t.isFalse(match)) return;
        if (validOnly) match = t.land(match, t.lnot(f.invalid));
        dead = t.lor(dead, t.land(match, t.ult(f.clock, clock)));
      };
      frees.visit(t, mem.object(p), consider);
      return dead;
    };
    // A block allocated before any release takes fresh space. A later one may
    // go anywhere, as in Memory::allocate, but every overlapping earlier
    // allocation (including its one-past address) must have been released.
    for (const auto &heap : threadHeap) {
      if (!heap.reused) continue;
      Term reused = t.boolean(false);
      if (!threadFrees.empty()) {
        Term start = mem.address(heap.pointer);
        Term past = t.add(start, mem.size(mem.object(heap.pointer)));
        for (const auto &old : threadHeap) {
          if (&old == &heap) continue;
          Term prior = t.land(t.land(heap.guard, old.guard), t.ule(old.clock, heap.clock));
          Term base = mem.address(old.pointer);
          Term end = t.add(base, mem.size(mem.object(old.pointer)));
          Term overlap = t.land(t.ule(start, end), t.ule(base, past));
          // A valid free strictly follows its allocation, excluding ties.
          Term gone = released(old.pointer, heap.clock, true);
          threadRequire(t.land(prior, overlap), gone);
          reused = t.lor(reused, t.land(prior, gone));
        }
      }
      t.addConstraint(t.eq(heap.reused, reused));
    }
    for (const auto &f : threadFrees) {
      Term valid = mem.equal(f.pointer, mem.null());
      for (const auto &heap : threadHeap) {
        Term matches = t.land(heap.guard, t.eq(heap.pointer, f.pointer));
        if (t.isFalse(matches)) continue;
        Term live = t.land(t.ult(heap.clock, f.clock),
                           t.lnot(released(heap.pointer, f.clock)));
        valid = t.lor(valid, t.land(matches, live));
      }
      t.addConstraint(t.eq(f.invalid, t.lnot(valid)));
    }
    // Publication accepts different objects than a shared data access.
    // Keep the full ordered disjunction for any symbolic identity.
    SmallVector<Term, 16> published;
    DenseSet<const void *> publishable;
    bool concrete = true;
    auto includePublished = [&](Term object) {
      published.push_back(object);
      if (t.constant(object)) publishable.insert(object.id());
      else concrete = false;
    };
    if (!workers.empty() || !threadPointers.empty()) {
      for (const GlobalVariable &global : threadMain->getParent()->globals())
        if (!global.isThreadLocal()) includePublished(mem.object(mem.global(&global)));
      for (auto [owner, pointer, global] : tlsCopies)
        includePublished(mem.object(pointer));
      for (const auto &heap : threadHeap)
        includePublished(mem.object(heap.pointer));
    }
    auto threadResultAllowed = [&](Term value) {
      Term object = mem.object(value);
      Term allowed = t.eq(object, t.bv(0, object.width()));
      if (concrete && t.constant(object))
        return publishable.contains(object.id()) ? t.boolean(true) : allowed;
      for (Term candidate : published)
        allowed = t.lor(allowed, t.eq(object, candidate));
      return allowed;
    };
    // Direct spawn arguments must stay live until their worker ends.
    // Indirect publications are checked at each access below.
    // A join establishes the end clock even when
    // the worker and the owner are built in the opposite order.
    for (const auto &worker : workers) {
      const auto &create = events.events[worker.create];
      const auto &end = events.events[worker.end];
      if (!worker.function->arg_empty() && numericArguments.contains(worker.function->getArg(0)))
        continue;
      Term valid = threadResultAllowed(worker.argument);
      for (const auto &local : sharedStack) {
        Term same = t.eq(mem.object(worker.argument), mem.object(local.pointer));
        if (t.isFalse(same)) continue;
        Term live = t.land(stackLive(local, create.clock),
            t.ule(mem.offset(worker.argument), mem.size(mem.object(local.pointer))));
        for (auto [guard, expiry] : local.ends)
          live = t.land(live, t.lor(t.lnot(guard), t.land(end.guard, t.ult(end.clock, expiry))));
        valid = t.lor(valid, t.land(same, live));
      }
      synchronizationInvalid.push_back(t.land(worker.guard, t.lnot(valid)));
    }
    // Check lifetime after constructing all threads, including frees
    // that were visited before their users. Ordinary bytes remain separate.
    auto ranges = mutexRanges;
    for (const auto &sync : syncObjects)
      if (sync.field) ranges.emplace_back(sync.field, sync.bytes);
    auto key = [&](Term p) {
      return std::pair(t.constant(mem.object(p))->getZExtValue(),
                       t.constant(mem.offset(p))->getZExtValue());
    };
    llvm::sort(ranges, [&](const auto &a, const auto &b) { return key(a.first) < key(b.first); });
    for (size_t i = 1; i < ranges.size(); ++i) {
      auto [prev, start] = key(ranges[i - 1].first);
      auto [object, offset] = key(ranges[i].first);
      if (prev == object && offset - start < ranges[i - 1].second)
        throw Unsupported("overlapping synchronization fields");
    }
    for (const auto &heap : threadHeap)
      for (auto [p, bytes] : ranges) {
        if (mem.object(heap.pointer) != mem.object(p)) continue;
        Term size = mem.size(mem.object(p)), n = t.bv(bytes, mem.pointerBits());
        Term fits = t.land(t.ule(n, size), t.ule(mem.offset(p), t.sub(size, n)));
        for (const auto &use : fieldUses) {
          if (use.pointer != p) continue;
          Term live = t.land(heap.guard, t.ult(heap.clock, use.clock));
          live = t.land(live, t.lnot(released(heap.pointer, use.clock)));
          synchronizationInvalid.push_back(t.land(use.guard, t.lnot(t.land(live, fits))));
        }
      }
    for (const auto &use : fieldUses)
      for (const auto &local : sharedStack)
        if (mem.object(use.pointer) == mem.object(local.pointer))
          synchronizationInvalid.push_back(t.land(use.guard, t.lnot(stackLive(local, use.clock))));
    // Keep unsupported storage outside the encoding. For valid-memsafety,
    // bounds and lifetime violations within that domain are property failures.
    // Other properties still require proof of safe access for admission.
    std::vector<Term> heapInvalid;
    auto &accessInvalid = threadHeap.empty() ? synchronizationInvalid : heapInvalid;
    auto index = [&](const auto &entries, auto objectOf) {
      ObjectIndex result;
      if (!threadMemoryAdmission.empty()) {
        for (const auto &entry : entries) {
          Term id = objectOf(entry);
          result.add(id, t.constant(id) != nullptr);
        }
      }
      return result;
    };
    bool reads = any_of(threadMemoryAdmission, [](const auto &access) { return !access.write; });
    SmallVector<std::pair<Term, bool>> globals;
    if (!threadMemoryAdmission.empty())
      for (const GlobalVariable &g : threadMain->getParent()->globals())
        // A constant without an initializer has one unknown value in a run.
        if ((g.hasInitializer() ? !g.isExternallyInitialized()
                                : g.isConstant() && g.getValueType()->isSized()) &&
            !g.isThreadLocal() && (reads || !g.isConstant()) && !mutexType(g.getValueType()))
          globals.emplace_back(mem.global(&g), g.isConstant());
    auto ownerId = [&](const auto &entry) { return mem.object(entry.pointer); };
    auto globalIndex = index(globals, [&](auto entry) { return mem.object(entry.first); });
    auto tlsIndex = index(tlsCopies, ownerId);
    auto heapIndex = index(threadHeap, ownerId);
    auto privateIndex = index(threadLocals, [](auto entry) { return entry.second; });
    for (const auto &access : threadMemoryAdmission) {
      Term valid = t.boolean(false);
      Term object = mem.object(access.pointer);
      Term admitted = t.eq(object, mem.object(mem.null()));
      auto include = [&](Term pointer, Term exists) {
        Term matches = t.land(exists, t.eq(object, mem.object(pointer)));
        if (t.isFalse(matches)) return;
        Term size = mem.size(mem.object(pointer));
        Term off = mem.offset(access.pointer);
        Term fits = access.bytes == 1
                        ? t.ult(off, size)
                        : t.land(t.ule(t.bv(access.bytes, mem.pointerBits()), size),
                                 t.ule(off, t.sub(size, t.bv(access.bytes, mem.pointerBits()))));
        if (access.invalid) admitted = t.lor(admitted, matches);
        Term dead = released(pointer, access.clock);
        fits = t.land(fits, t.lnot(dead));
        valid = t.lor(valid, t.land(matches, fits));
      };
      const void *idKey = t.constant(object) ? object.id() : nullptr;
      for (size_t i : globalIndex.candidates(idKey))
        if (!access.write || !globals[i].second)
          include(globals[i].first, t.boolean(true));
      for (size_t i : tlsIndex.candidates(idKey)) {
        auto [owner, pointer, global] = tlsCopies[i];
        if (t.isFalse(t.eq(object, mem.object(pointer)))) continue;
        Term live = t.boolean(true);
        if (owner) {
          const auto &worker = workers[owner - 1];
          const auto &end = events.events[worker.end];
          live = t.land(worker.guard, t.ult(events.events[worker.create].clock, access.clock));
          live = t.land(live, t.lnot(t.land(end.guard, t.ult(end.clock, access.clock))));
        } else {
          for (const auto &end : events.events)
            if (!end.thread && end.kind == concurrency::Event::End)
              live = t.land(live, t.lnot(t.land(end.guard, t.ult(end.clock, access.clock))));
        }
        if (!access.write || !global->isConstant()) include(pointer, live);
        if (access.invalid)
          admitted = t.lor(admitted, t.eq(object, mem.object(pointer)));
      }
      for (size_t i : heapIndex.candidates(idKey)) {
        const auto &heap = threadHeap[i];
        if (!t.isFalse(t.eq(object, mem.object(heap.pointer))))
          include(heap.pointer, t.land(heap.guard, t.ult(heap.clock, access.clock)));
      }
      for (size_t i : stackIndex.candidates(idKey)) {
        const auto &local = sharedStack[i];
        if (!t.isFalse(t.eq(object, mem.object(local.pointer))))
          include(local.pointer, stackLive(local, access.clock));
      }
      if (access.invalid) {
        t.addConstraint(t.eq(access.invalid, t.lnot(valid)));
        // A worker's private objects are dead by the time its result
        // can be read. Admit the expired identity for the property check
        // without making any of its bytes valid shared storage.
        for (size_t i : privateIndex.candidates(idKey)) {
          auto [owner, id] = threadLocals[i];
          if (!owner) continue;
          const auto &end = events.events[workers[owner - 1].end];
          admitted = t.lor(admitted, t.land(t.eq(object, id),
              t.land(end.guard, t.ult(end.clock, access.clock))));
        }
        valid = admitted;
      }
      // Opaque pthread identities retain their existing exact-cell audit.
      // A new symbolic/partial alias must not expose invented numeric handles.
      for (Term handle : threadHandles) {
        Term active = t.boolean(false);
        for (auto [cell, guard] : threadHandleGuards)
          if (cell == handle) active = t.lor(active, guard);
        // Copied identities without a create at this address remain audited
        // conservatively, including private cells outside the SC ledger.
        if (none_of(threadHandleGuards, [&](auto entry) { return entry.first == handle; }))
          active = t.boolean(true);
        if ((access.pointer == handle || indirectHandles.contains(access.inst)) &&
            access.bytes == mem.pointerBits() / 8) continue;
        Term off = mem.offset(access.pointer), begin = mem.offset(handle);
        Term overlap = t.land(t.eq(mem.object(access.pointer), mem.object(handle)),
            t.land(t.ult(off, t.add(begin, t.bv(mem.pointerBits() / 8, mem.pointerBits()))),
                   t.ult(begin, t.add(off, t.bv(access.bytes, mem.pointerBits())))));
        // Different symbolic instances of an audited handle access may name
        // the same whole cell. Partial aliases still cannot expose its bytes.
        bool handleAccess = seen.contains(access.inst) ||
            (isa<CallBase>(access.inst) && ir::calledFunction(*cast<CallBase>(access.inst)) &&
             ir::calledFunction(*cast<CallBase>(access.inst))->getName() == "pthread_create");
        if (handleAccess && access.bytes == mem.pointerBits() / 8)
          overlap = t.land(overlap, t.lnot(mem.equal(access.pointer, handle)));
        valid = t.land(valid, t.lnot(t.land(active, overlap)));
      }
      for (auto [mutex, identity] : mutexObjects)
        if (none_of(mutexRanges, [&](auto range) { return range.first == mutex; }))
          valid = t.land(valid, t.lnot(t.eq(object, mem.object(mutex))));
      for (auto [mutex, bytes] : ranges) {
        Term begin = mem.offset(mutex), off = mem.offset(access.pointer);
        Term overlap = t.land(t.eq(object, mem.object(mutex)),
            t.land(t.ult(off, t.add(begin, t.bv(bytes, mem.pointerBits()))),
                   t.ult(begin, t.add(off, t.bv(access.bytes, mem.pointerBits())))));
        valid = t.land(valid, t.lnot(overlap));
      }
      for (const auto &object : syncObjects)
        if (!object.field)
          valid = t.land(valid, t.lnot(t.eq(mem.object(access.pointer), object.object)));
      accessInvalid.push_back(t.land(access.guard, t.lnot(valid)));
    }
    std::vector<Term> pointerInvalid;
    for (auto [guard, pointer, clock] : threadPointers) {
      Term allowed = threadResultAllowed(pointer);
      // A callback stored in shared memory has a permanent code address.
      // Admit only the exact entry point. Dispatch still checks the target
      // after reads have been linked to writes, and data accesses still
      // require storage in the shared memory domain.
      for (const Function &fn : *threadMain->getParent())
        if (Term code = mem.globalIfAny(&fn))
          allowed = t.lor(allowed, mem.equal(pointer, code));
      for (const auto &local : sharedStack)
        allowed = t.lor(allowed, t.land(
            t.eq(mem.object(pointer), mem.object(local.pointer)), stackLive(local, clock)));
      pointerInvalid.push_back(t.land(guard, t.lnot(allowed)));
    }
    for (auto [index, address] : condDestructions) {
      const auto &destroy = events.events[index];
      for (const auto &wait : condWaits) {
        Term same = mem.equal(wait.pointer, address);
        if (t.isFalse(same)) continue;
        Term ended = wait.end ? t.land(wait.completed, t.ult(wait.end, destroy.clock))
                              : t.boolean(false);
        synchronizationInvalid.push_back(t.land(destroy.guard,
            t.land(t.land(wait.guard, same), t.land(t.ult(wait.start, destroy.clock), t.lnot(ended)))));
      }
    }
    if (opts.deadlockCheck)
      checkDeadlock();
    if (opts.dataRaceCheck)
      checkDataRaces();
    // A proof needs all schedules. A counterexample needs one prefix
    // satisfying every admission obligation in the same SC model. After the
    // first unproved obligation, constrain it and each remaining one. Earlier
    // obligations already hold for every schedule in the unrestricted ledger.
    const char *failure = nullptr;
    auto admit = [&](Term invalid, const char *reason) {
      if (t.isFalse(invalid)) return;
      if (!failure) {
        auto result = encode::checked(s, s.checkSatAssuming({t.queryTerm(invalid)}));
        if (result == camada::CheckResult::UNSAT)
          return;
        if (!opts.partialSchedule || coverage != concurrency::ScheduleCoverage::Complete ||
            result != camada::CheckResult::SAT)
          throw Unsupported(reason);
        failure = reason;
      }
      t.addConstraint(t.lnot(invalid));
    };
    // Admission obligations can share symbolic addresses and event clocks.
    // Prove their admission conditions separately in the same solver so
    // it need not search a disjunction of unrelated accesses. Start with
    // pointer escapes and work back through the accesses producing them.
    for (Term condition : llvm::reverse(pointerInvalid))
      admit(condition, "invalid shared pointer escape");
    for (Term condition : llvm::reverse(heapInvalid))
      admit(condition, "invalid shared heap access");
    for (Term condition : llvm::reverse(handleInvalid))
      admit(condition, "invalid pthread handle storage");
    for (Term condition : llvm::reverse(synchronizationInvalid))
      admit(condition, "invalid synchronization, shared storage or initialization");
    for (Term condition : atomicInvalid)
      admit(condition, "invalid atomic end or thread exit inside an atomic section");
    if (failure)
      *opts.partialSchedule = failure;
    if (opts.allSchedules)
      *opts.allSchedules = !failure && coverage == concurrency::ScheduleCoverage::Complete;
  }

  // The arrivals already captured their roots and graph predicates. Build
  // one fixpoint after the walk, and replace it when the bound advances.
  void finishLeaks() {
    if (!t.isFalse(mem.leakWordsMissed) &&
        (opts.induction || encode::checked(s, s.checkSatAssuming({t.queryTerm(mem.leakWordsMissed)})) !=
                               camada::CheckResult::UNSAT))
      missed("a heap block of unknown size whose pointers cannot be listed at an exit");
    if (leakGuards.empty())
      return;
    // The deferred exit graph appears only positively in violation
    // queries. Each incremental bound gets fresh auxiliaries. The trace
    // uses the original arrival guards, never the graph membership flags.
    using Query = memory::Memory::LeakQuery;
    Term lost = mem.untracked(exitGraph, incremental && !opts.induction
                                             ? Query::ExistsLeak : Query::ExactReachability);
    for (const auto &[index, guard] : leakGuards)
      checks[index].violated = t.lor(checks[index].violated, t.land(guard, lost));
  }

  // The number of loops summarised, as ESBMC prints it.
  void report() const {
    if (!summarised.empty())
      util::info() << "Summarised " << summarised.size() << " array loop(s)\n";
  }

  bool resumable() const { return stopped.has_value(); }

  bool coversEntry(const BasicBlock *header, unsigned depth) const {
    // Count occurrences, since several invocations can share a claim. An
    // earlier cut may hide an entry, an inner cut may hide a return, and
    // a later cut may hide a check on an early exit. Require the actual
    // cut as well as the checkpoint: a summary can also save a checkpoint.
    return !opts.induction && pathCuts == 1 && stopped && stopped->loop &&
           stopped->loop->getHeader() == header && stopped->iteration >= depth &&
           any_of(checks, [&](const checks::Check &c) {
             return c.loopHeader == header && c.boundCut && !t.isFalse(c.violated);
           });
  }

  void dischargeProgramCheck(size_t index) {
    // Ordinary BMC keeps its prefix constraints. A step can pop a solver
    // scope on resume, so its proof need not survive. A suffix can also
    // add occurrences to this slot after the checkpoint was taken.
    if (!stopped || opts.induction || stopped->constraints || index >= stopped->checks)
      return;
    const auto &check = checks[index];
    if (check.isUnwinding() || check.baseCandidate != SIZE_MAX ||
        stopped->violated[index] != check.violated)
      return;
    // recordClaim will OR in each new guarded occurrence on resume.
    // Leave the current result and all trace entries available to witnesses.
    stopped->violated[index] = t.boolean(false);
  }

  bool foldedContinuation() const { return stopped && stopped->foldedContinuation; }

  // Walk the loop headed by header as Transitions into out (walker.h).
  void iterate(const BasicBlock &header, std::vector<Transition> &out, ArrayRef<Function *> pure) {
    for (Function *f : pure)
      callResults.try_emplace(f);
    iterated = &header;
    transitions = &out;
  }

  void useProofAnalysis(Function &f, FunctionInfo &fi) {
    proofFunction = &f;
    proofInfo = &fi;
  }

  // Record a pure address DAG before walking the loop. A read's own
  // guard can equate an external index to a changing phi. Even when the
  // IR is invariant, its path-simplified term need not be repeatable.
  void rankAddress(Loop &loop, LoadInst &load) {
    Value *pointer = load.getPointerOperand();
    SmallVector<Instruction *, 8> order;
    if (!rankAddressOrder(loop, pointer, order, [&](Value *v) {
          if (auto *i = dyn_cast<Instruction>(v); i && loop.contains(i))
            return false;
          enc.value(v); // Keep the same outside binding for the real walk.
          return true;
        }))
      return;
    auto mark = enc.markBindings();
    auto restore = scope_exit([&] { enc.restoreBindings(mark); });
    for (Instruction *i : order)
      enc.encode(*i);
    Term p = enc.value(pointer);
    if (t.constant(mem.object(p)) && !t.constant(mem.offset(p)) &&
        !is_contained(rankReads, std::make_pair(p, load.getType())))
      rankReads.emplace_back(p, load.getType());
  }

  void scalarIteration(const BasicBlock &header, std::vector<Transition> &out,
                       bool entryGuards, const Value *byteBase) {
    Function &f = *const_cast<Function *>(header.getParent());
    FunctionInfo &fi = info(f);
    Loop *l = fi.li.getLoopFor(&header);
    if (!l || l->getHeader() != &header)
      throw Unsupported("a ranking transition requires a loop header");
    rankingLoop = l;
    if (byteBase) {
      // The only observable relation is aliasing. Translate arbitrary
      // bytes by the unknown initial offset so the root is at index zero.
      // GEP and byte indices still wrap at full pointer width. The
      // allocation is just a distinct ID: no check uses its extent.
      if (!l->isLoopInvariant(byteBase) || enc.bound(byteBase))
        throw Unsupported("ranking with a changing or already bound pointer root");
      enc.bind(byteBase, mem.allocate(t.bv(0, mem.pointerBits()), 1, t.boolean(true), true));
    }
    // No prefix is executed. Values that an outer iteration may change must
    // be arbitrary here, even when the first entry supplied a constant.
    encode::Encoder::OutsideInputs inputs(*l);
    auto *previousInputs = std::exchange(enc.outsideInputs, &inputs);
    auto restoreInputs = scope_exit([&] { enc.outsideInputs = previousInputs; });
    // Use arbitrary bytes even for initialized globals: this need not be
    // the first call of the function, or the first entry of an inner loop.
    bool globals = false;
    // Preserve only total SSA identities outside the loop, never path facts.
    // Phis, loads and calls remain fresh roots; in particular an outer phi
    // is not replaced by its first incoming value on an inner-loop re-entry.
    DenseSet<const Value *> expanded;
    auto expand = [&](auto &&self, Value *v) -> void {
      if (!globals && (isa<GlobalVariable, ConstantExpr>(v) ||
                       (isa<Function>(v) && !cast<Function>(v)->isDeclaration()))) {
        mem.allocateGlobals(*f.getParent(), [](const GlobalValue *) { return true; });
        globals = true;
      }
      auto *i = dyn_cast<Instruction>(v);
      if (!i || i == byteBase || l->contains(i) || !expanded.insert(i).second)
        return;
      if (auto *a = dyn_cast<AllocaInst>(i)) {
        auto bytes = a->getAllocationSize(a->getDataLayout());
        if (!bytes || bytes->isScalable() || !a->isStaticAlloca() ||
            !isUIntN(mem.pointerBits() - 1, bytes->getFixedValue()))
          throw Unsupported("ranking with a variable-size or non-entry allocation");
        enc.bind(a, mem.allocate(t.bv(bytes->getFixedValue(), mem.pointerBits()),
                                 a->getAlign().value(), t.boolean(true), true));
        return;
      }
      if (i->getType()->isPointerTy()) {
        if (!isa<GetElementPtrInst, SelectInst>(i) || i->getType()->getPointerAddressSpace())
          throw Unsupported("ranking with an unknown outside pointer");
        for (Value *operand : i->operands())
          self(self, operand);
        enc.encode(*i);
        return;
      }
      switch (i->getOpcode()) {
      case Instruction::Add: case Instruction::Sub: case Instruction::Mul:
      case Instruction::And: case Instruction::Or: case Instruction::Xor:
      case Instruction::Select: case Instruction::Trunc: case Instruction::ZExt:
      case Instruction::SExt: case Instruction::ICmp:
        break;
      default:
        return;
      }
      for (Value *operand : i->operands())
        if (!operand->getType()->isIntegerTy() ||
            !isa<Instruction, Argument, ConstantInt>(operand))
          return;
      for (Value *operand : i->operands())
        self(self, operand);
      enc.encode(*i);
    };
    for (BasicBlock *b : l->blocks())
      for (Instruction &i : *b)
        for (Value *operand : i.operands())
          expand(expand, operand);
    if (byteBase) {
      auto saved = std::exchange(enc.facts, encode::Encoder::Facts{});
      auto restore = scope_exit([&] { enc.facts = saved; });
      for (BasicBlock *b : l->blocks())
        for (Instruction &i : *b)
          if (auto *load = dyn_cast<LoadInst>(&i))
            rankAddress(*l, *load);
    }
    Term guard = t.boolean(true);
    if (entryGuards)
      for (BasicBlock *blockPtr : fi.entryBranches) {
        BasicBlock &block = *blockPtr;
        // An acyclic branch is evaluated once per activation. Its genuine
        // dominating edge constrains every entry, not just the first visit.
        if (fi.li.getLoopFor(&block))
          continue;
        auto *branch = dyn_cast<CondBrInst>(block.getTerminator());
        if (!branch || branch->getSuccessor(0) == branch->getSuccessor(1))
          continue;
        for (unsigned edge = 0; edge != 2; ++edge)
          if (fi.dt.dominates(BasicBlockEdge(&block, branch->getSuccessor(edge)), &header)) {
            expand(expand, branch->getCondition());
            Term condition = enc.value(branch->getCondition());
            guard = t.land(guard, edge ? t.lnot(condition) : condition);
          }
      }
    Frame frame;
    frame.traceInvocation = trace.nextInvocation();
    frame.arrivals[&header].push_back({guard, {}, mem.initial(false), {}});
    transitions = &out;
    stack.push_back(&f);
    transition(frame, fi, l);
    stack.pop_back();
    if (!out.empty()) {
      // Only fixed cells define a repeatable observation. In particular,
      // do not evaluate a varying index at pre and reuse it at post.
      auto &tr = out.back();
      mem.setContext(t.boolean(true));
      for (auto [p, ty] : rankReads) {
        tr.pre.push_back(mem.load(tr.preMem, p, ty));
        tr.post.push_back(mem.load(tr.postMem, p, ty));
      }
    }
  }

  void finalizeStopped() {
    if (stopped && !stopped->constraints && !stopped->immediate &&
        t.constraintsEpoch() != stopped->epoch) {
      enc.discardCheckpoint();
      stopped.reset();
    }
  }

  void advance(Function &f, unsigned bound, function_ref<void(unsigned)> callback,
               function_ref<void(const Instruction *)> history) {
    // An intervening induction step may have edited either candidate list.
    candidateHeaders.clear();
    innerHeaders.clear();
    SaveAndRestore scopedHistory(onHistory, history);
    SaveAndRestore scopedCallback(onFold, callback);
    if (opts.unwind != bound) {
      storageWindow.reset();
      storageWindowInstructions = 0;
    }
    opts.unwind = bound;
    if (opts.induction && opts.induction != bound)
      inductionStorageEntries.clear();
    if (opts.induction)
      opts.induction = bound;
    truncatedInner = false;
    retryFrame = false;
    if (!stopped) {
      entry(f);
      finalizeStopped();
      return;
    }
    Stopped saved = std::move(*stopped);
    pathCuts = saved.pathCuts;
    stopped.reset();
    exitGraph = std::move(saved.exitGraph);
    leakGuards = std::move(saved.leakGuards);
    checks.resize(saved.checks);
    if (opts.entryProbes)
      opts.entryProbes->resize(saved.entryProbes);
    if (auto *indices = opts.entryChecks)
      indices->erase(indices->lower_bound(saved.checks), indices->end());
    for (size_t j = 0; j < saved.checks; ++j)
      checks[j].violated = saved.violated[j];
    trace.truncate(saved.trace);
    if (saved.constraints) {
      t.rollbackConstraints(*saved.constraints);
      unsatGuards.clear();
    }
    if (!saved.immediate && (saved.layout || mem.objectCount() > saved.memMark.objects)) {
      trace.truncateObjects(saved.memMark.objects, mem.objectCount());
      mem.rollbackObjects(saved.memMark);
      syncHistorySites();
      if (saved.layout)
        mem.rollbackLayout(std::move(*saved.layout));
    }
    if (saved.immediate) {
      claims.erase({saved.loop, nullptr});
    } else {
      claims = std::move(saved.claims);
      candidateClaims = std::move(saved.candidateClaims);
      recursionNumber = std::move(saved.recursionNumber);
      recursionsIn = std::move(saved.recursionsIn);
      summarised = std::move(saved.summarised);
      recurrentSetsTried = std::move(saved.recurrentSetsTried);
    }
    // An immediate checkpoint saves neither the bindings nor the shadows:
    // nothing ran after it, so the live ones are still the prefix's.
    if (saved.bindingsMark)
      enc.restoreCheckpoint(*saved.bindingsMark);
    if (!saved.immediate)
      shadows = std::move(saved.shadows);
    stack = std::move(saved.stack);
    if (stack.empty())
      stack.push_back(&f);
    varArgs = std::move(saved.varArgs);
    reachError = saved.reachError;
    site = saved.site;
    callStack = std::move(saved.callers);
    Frame frame = std::move(saved.frame);
    FunctionInfo &fi = info(*stack.back());
    if (saved.loop) {
      // Only a restored checkpoint starts a new measurement span. A
      // normal return through finishRegion completes the iteration and
      // must include the work done in the caller and its callees.
      auto &progress = frame.unrolled[saved.loop];
      progress.instructionsAtHeader = progress.instructions;
      loop(frame, fi, saved.loop, saved.iteration);
      if (!pendingCall && (!stopped || !stopped->immediate))
        finishRegion(frame, fi, saved.loop->getParentLoop(), saved.loop->getHeader());
    } else {
      enc.facts = saved.facts;
      mem.setContext(saved.guard);
      Term guard = enter(frame, *saved.call, *ir::calledFunction(*saved.call),
                         saved.guard, saved.mem);
      if (!pendingCall)
        finishBlock(frame, *saved.call, guard, saved.mem);
    }
    drive(frame, nullptr, 0);
    stack.pop_back();
    finalizeStopped();
  }

private:
  bool canCheckpoint(Term guard) const {
    // The base certificate applies only to the current induction depth.
    if (opts.coveredEntry)
      return false;
    // A cut inside an allocating prefix must be revisited before the
    // selected step. Its checkpoint would not restore the assumption mode.
    if (opts.inductionHeader && !checkingInduction && opts.property == Property::NoOverflow)
      return false;
    // A larger induction bound also deepens every inner unrolling. Rebuild
    // nested steps so no hypothesis or cut retains the old inner bound.
    return incremental && !threads && !mutexOnly && !(opts.induction && !inductionInnerLoops.empty()) && !summary &&
           !stopped && !truncatedInner && !retryFrame && !t.isFalse(guard);
  }

  void checkpoint(const Frame &frame, Loop *l, unsigned iteration,
                  CallBase *call = nullptr, Term guard = {}, const memory::State &st = {}) {
    Stopped cp;
    cp.exitGraph = exitGraph;
    cp.leakGuards = leakGuards;
    cp.frame = frame;
    cp.loop = l;
    cp.iteration = iteration;
    cp.pathCuts = pathCuts;
    cp.call = call;
    cp.guard = guard;
    cp.mem = st;
    cp.facts = enc.facts;
    cp.checks = checks.size();
    if (opts.entryProbes)
      cp.entryProbes = opts.entryProbes->size();
    cp.trace = trace.size();
    cp.violated.reserve(checks.size());
    for (const checks::Check &check : checks)
      cp.violated.push_back(check.violated);
    cp.claims = claims;
    cp.candidateClaims = candidateClaims;
    cp.recursionNumber = recursionNumber;
    cp.recursionsIn = recursionsIn;
    cp.summarised = summarised;
    cp.recurrentSetsTried = recurrentSetsTried;
    cp.bindingsMark = enc.markCheckpoint();
    cp.shadows = shadows;
    cp.stack = stack;
    cp.varArgs = varArgs;
    cp.reachError = reachError;
    cp.site = site;
    cp.callers = callStack;
    if (opts.induction && l == inductionLoop && l) {
      cp.constraints = t.markConstraints();
      cp.layout = mem.markLayout();
    }
    cp.epoch = t.constraintsEpoch();
    cp.memMark = mem.markObjects();
    stopped = std::move(cp);
  }

  // Finish a suspended block/loop region, then each enclosing iteration up to
  // stopLoop (null to finish the whole function).
  void finishRegion(Frame &frame, FunctionInfo &fi, Loop *l, BasicBlock *after,
                    Loop *stopLoop = nullptr) {
    while (!pendingCall && (!stopped || !stopped->immediate)) {
      region(frame, fi, l, after);
      if (pendingCall || l == stopLoop || (stopped && stopped->immediate))
        break;
      unsigned next = frame.iteration.lookup(l) + 1;
      frame.iteration.erase(l);
      loop(frame, fi, l, next);
      if (pendingCall || (stopped && stopped->immediate))
        break;
      after = l->getHeader();
      l = l->getParentLoop();
    }
  }

  void finishBlock(Frame &frame, CallBase &call, Term guard, memory::State &st,
                   Loop *stopLoop = nullptr) {
    if (!t.isFalse(guard))
      walkInstructions(frame, std::next(call.getIterator()), guard, st);
    if (pendingCall || (stopped && stopped->immediate))
      return;
    FunctionInfo &fi = info(*call.getFunction());
    finishRegion(frame, fi, fi.li.getLoopFor(call.getParent()), call.getParent(), stopLoop);
  }

  // Drives suspended defined-callee calls and their returns iteratively on
  // callStack until returning to baseDepth, avoiding C++ recursion per call
  // of the program (#730).
  void drive(Frame &frame, Loop *stopLoop, size_t baseDepth) {
    Loop *curStop = stopLoop;
    for (;;) {
      // Return directly on an immediate checkpoint without running leave() for
      // suspended callers, keeping live bindings and shadows at the prefix as
      // advance() expects.
      if (stopped && stopped->immediate)
        return;
      if (pendingCall) {
        PendingCall pc = std::move(*pendingCall);
        pendingCall.reset();
        callStack.push_back({std::move(frame), std::move(pc.context), curStop});
        curStop = nullptr;
        frame = Frame();
        frame.inheritedExtension = pc.extension;
        frame.callerMeter = pc.meter;
        frame.traceInvocation = trace.nextInvocation();
        frame.locals = std::move(pc.locals);
        for (Term p : pc.leakLocals)
          frame.leakLocals.push_back({p, t.boolean(true)});
        frame.arrivals[&pc.callee->getEntryBlock()].push_back(
            {pc.guard, {}, std::move(pc.st), enc.facts});
        stack.push_back(pc.callee);
        region(frame, info(*pc.callee), nullptr);
        continue;
      }
      if (callStack.size() == baseDepth)
        return;
      stack.pop_back();
      Caller caller = std::move(callStack.back());
      callStack.pop_back();
      curStop = caller.stopLoop;
      Term guard = leave(frame, caller.state, caller.state.mem);
      frame = std::move(caller.frame);
      finishBlock(frame, *caller.state.call, guard, caller.state.mem, curStop);
    }
  }

  // LLVM's default capture-tracking cap (100 uses) is too small for an array
  // written by an unrolled loop, where every store is a use of the alloca.
  static constexpr unsigned MaxCaptureUses = 16384;

  // Whether the address of v, an alloca, a global or a function, may reach
  // code outside the program or an integer, or be compared with one
  // (memory.h, #137): any capture but a test against null (stored, passed to
  // a call, converted to an integer, returned, compared), or it is in a
  // global's initialiser. A constant getelementptr or cast of v is followed
  // as an instruction would be.
  // Whether v, a load, argument or call result, is only copied: stored, or
  // passed to (returned to) a defined function's argument (call result) that
  // is itself only copied. Its bytes may then be uninitialised without being
  // read as a value, as when clang copies a struct with padding or members
  // not yet set by loading it as an integer (C17 6.2.6.1p6); the walker
  // carries their initialisation to where they are stored, and checks them
  // when they are loaded again. Any other use checks at the load; a value
  // not used at all is not checked.
  bool copyOnly(const Value *root) {
    if (!isa<LoadInst, Argument, CallBase>(root) || root->use_empty())
      return false;
    if (auto it = copies.find(root); it != copies.end())
      return it->second;
    struct Pending {
      const Value *v;
      SmallVector<const Value *, 4> deps;
      bool ready;
    };
    SmallVector<Pending, 8> work;
    work.push_back({root, {}, false});
    while (!work.empty()) {
      Pending cur = std::move(work.back());
      work.pop_back();
      if (cur.ready) {
        copies[cur.v] = all_of(cur.deps, [&](const Value *d) { return copies.lookup(d); });
        continue;
      }
      if (!isa<LoadInst, Argument, CallBase>(cur.v) || cur.v->use_empty()) {
        copies[cur.v] = false;
        continue;
      }
      if (copies.contains(cur.v))
        continue;
      copies[cur.v] = false; // a cycle through recursion is not a copy
      SmallVector<const Value *, 4> deps;
      bool ok = true;
      for (const Use &u : cur.v->uses()) {
        if (isa<StoreInst>(u.getUser())) {
          if (u.getOperandNo() != 0) {
            ok = false;
            break;
          }
          continue;
        }
        if (auto *r = dyn_cast<ReturnInst>(u.getUser())) {
          const Function *f = r->getFunction();
          if (f->use_empty()) {
            ok = false;
            break;
          }
          for (const Use &fu : f->uses()) {
            auto *c = dyn_cast<CallBase>(fu.getUser());
            if (!c || !c->isCallee(&fu)) {
              ok = false;
              break;
            }
            deps.push_back(c);
          }
          if (!ok)
            break;
          continue;
        }
        auto *c = dyn_cast<CallBase>(u.getUser());
        Function *callee = c ? ir::calledFunction(*c) : nullptr;
        if (!callee || callee->isDeclaration() || !c->isArgOperand(&u)) {
          ok = false;
          break;
        }
        unsigned i = c->getArgOperandNo(&u);
        if (i >= callee->arg_size() || c->isByValArgument(i) ||
            !ir::calledArgument(*c, *callee->getArg(i))) {
          ok = false;
          break;
        }
        deps.push_back(callee->getArg(i));
      }
      if (!ok)
        continue;
      if (deps.empty()) {
        copies[cur.v] = true;
        continue;
      }
      SmallVector<const Value *, 4> toPush = deps;
      work.push_back({cur.v, std::move(deps), true});
      for (const Value *d : reverse(toPush))
        if (!copies.contains(d))
          work.push_back({d, {}, false});
    }
    return copies.lookup(root);
  }

  // main's argv points to argc pointers to strings and a null one after
  // them (C17 5.1.2.2.1p2): an object of its own, whose first MaxArgs + 1
  // entries say so; past them the object ends. argc is at least 1, as ESBMC
  // assumes: C allows 0, but programs read argv[0], the program's name,
  // unchecked. envp, POSIX's third argument, is not null either.
  static constexpr unsigned MaxArgs = 8;
  static constexpr uint64_t MaxArgBytes = 4096;
  std::vector<Term> argumentBlocks; // the objects of main's arguments
  // Tell apart the null and use-after-free checks of one call, per kind of
  // operand (ir's checkDereferences).
  static constexpr char callInvalidCheck = 0, callOffsetCheck = 0, divisorCheck = 0;
  static constexpr char nullCheck[5] = {}, freedCheck[5] = {}, invalidCheck[5] = {}, boundsCheck = 0, expiredCheck[2] = {}, leakCheck = 0, formatCheck = 0;
  // Tells apart the historical allocation claims of one instruction.
  static constexpr char historyCheck = 0;
  static constexpr char differenceCheck = 0;
  static bool decimalScan(const CallBase &c) {
    auto *fn = c.getCalledFunction();
    StringRef format;
    return fn && fn->isDeclaration() &&
           is_contained<StringRef>({"sscanf", "__isoc99_sscanf", "__isoc23_sscanf"}, fn->getName()) &&
           c.getType()->isIntegerTy(32) && c.getFunctionType()->getNumParams() == 2 &&
           c.arg_size() == 3 && all_of(c.args(), [](Value *a) { return a->getType()->isPointerTy(); }) &&
           getConstantStringInfo(c.getArgOperand(1), format) && format == "%d";
  }

  // A decimal scan can observe an arbitrary argument without unrolling all
  // 4096 bytes only when neither the vector nor its strings escape and the
  // program cannot inspect or change their spelling another way.
  static bool scannedArguments(Argument *argv) {
    SmallVector<Value *, 8> work{argv};
    while (!work.empty()) {
      Value *slot = work.pop_back_val();
      for (User *user : slot->users()) {
        if (auto *gep = dyn_cast<GetElementPtrInst>(user); gep && gep->hasAllConstantIndices()) {
          work.push_back(gep);
          continue;
        }
        if (auto *call = dyn_cast<CallBase>(user))
          if (auto *fn = call->getCalledFunction(); fn && fn->isDeclaration() &&
              fn->getName().starts_with("__vereda_check_"))
            continue;
        auto *load = dyn_cast<LoadInst>(user);
        if (!load || !load->getType()->isPointerTy()) return false;
        for (Use &use : load->uses()) {
          auto *call = dyn_cast<CallBase>(use.getUser());
          if (!call || !call->isArgOperand(&use) || call->getArgOperandNo(&use) != 0 ||
              !decimalScan(*call))
            return false;
        }
      }
    }
    return true;
  }

  void mainArguments(Function &f, memory::State &st) {
    if (f.getName() != "main" || f.arg_size() < 2 || !f.getArg(0)->getType()->isIntegerTy() ||
        !f.getArg(1)->getType()->isPointerTy())
      return;
    Term argc = enc.value(f.getArg(0));
    unsigned bits = mem.pointerBits(), w = argc.width();
    uint64_t bytes = f.getParent()->getDataLayout().getPointerSize();
    // envp: an array of pointers the runtime wrote, null after the last
    // (POSIX), each to a string outside the program.
    if (f.arg_size() >= 3 && f.getArg(2)->getType()->isPointerTy() && !f.getArg(2)->use_empty()) {
      Term n = t.symbol("envc", t.solver().mkBVSort(bits));
      uint64_t cap = (uint64_t(1) << (bits - 2)) / bytes - 1;
      t.addConstraint(t.ule(n, t.bv(cap, bits)));
      Term size = t.mul(t.add(n, t.bv(1, bits)), t.bv(bytes, bits));
      mem.observing = observed(f.getArg(2));
      Term envp = mem.allocate(size, bytes, t.boolean(true), exposed(f.getArg(2)),
                               memory::Memory::Kind::Static);
      mem.runtimePointers(st, envp, size);
      mem.store(st, mem.advance(envp, t.mul(n, t.bv(bytes, bits))), mem.null(),
                f.getArg(2)->getType());
      enc.bind(f.getArg(2), envp);
    }
    positiveArgc = t.sle(t.bv(1, w), argc);
    t.addConstraint(positiveArgc);
    if (f.getArg(1)->use_empty())
      return;
    // argv is an object of argc + 1 entries, so that its bounds are checked,
    // though only the first MaxArgs + 1 are modelled (#632). Like any other
    // object it holds at most PTRDIFF_MAX bytes and, as allocate places it,
    // does not wrap the address space: argc is bounded so that the entries
    // fit, which keeps argv + argc a valid address (#1689).
    uint64_t limit = (uint64_t(-1) >> (65 - bits)) / bytes - 1;
    if (w >= 64 || limit < uint64_t(1) << (w - 1))
      t.addConstraint(t.sle(argc, t.bv(limit, w)));
    Term offset = t.mul(enc.resize(argc, bits, false), t.bv(bytes, bits));
    Term size = t.add(offset, t.bv(bytes, bits));
    // The runtime's storage, live for the whole program: static, so an entry
    // past the modelled ones is an unknown pointer, not bytes nothing wrote.
    mem.observing = observed(f.getArg(1));
    Term argv = mem.allocate(size, bytes, t.boolean(true), exposed(f.getArg(1)),
                             memory::Memory::Kind::Static);
    enc.bind(f.getArg(1), argv);
    if (threads && scannedArguments(f.getArg(1))) {
      threadLocals.emplace_back(trace.thread, mem.object(argv));
      scanArgv = f.getArg(1);
      scanArgc = argc;
    }
    mem.runtimePointers(st, argv, size);
    Type *ptrTy = f.getArg(1)->getType();
    // The null after the arguments, even past the modelled entries (#1689).
    // Stored first, so that the entries stored below at known offsets hide
    // it from reads at those offsets.
    mem.store(st, mem.advance(argv, offset), mem.null(), ptrTy);
    // Each argument is a string of its own (C17 5.1.2.2.1p2): an object of
    // MaxArgBytes unknown bytes, the last 0, so that reads through it have
    // an object to be checked against. A fixed size lets a read at a known
    // offset settle its bounds check; one with the string's own length made
    // the solver prove every strlen or strcmp step inside it (#677), at the
    // price of reads past the NUL but inside the object going unreported.
    LLVMContext &ctx = f.getContext();
    for (unsigned i = 0; i <= MaxArgs; ++i) {
      Term at = mem.advance(argv, t.bv(i * bytes, bits));
      mem.observing = observedUnattributed();
      Term arg = mem.allocate(t.bv(MaxArgBytes, bits), 1, t.boolean(true), exposed(f.getArg(1)),
                              memory::Memory::Kind::Static);
      argumentBlocks.push_back(mem.object(arg));
      mem.store(st, mem.advance(arg, t.bv(MaxArgBytes - 1, bits)), t.bv(0, 8),
                Type::getInt8Ty(ctx));
      // argv[0] is always an argument: argc is at least 1, so argv[1] is
      // one or the null after them, never an entry past the object (an
      // unknown pointer the string reads of github_1533 searched). An entry
      // past the null keeps the environment's bytes (memory.h).
      Term index = t.bv(i, w);
      auto written = st;
      mem.store(written, at, i == 0 ? arg : t.ite(t.slt(index, argc), arg, mem.null()), ptrTy);
      st = i <= 1 ? written : mem.ite(t.sle(index, argc), written, st);
    }
  }

  // Follow one use at a time. A value used as both an argument and a
  // bundle operand must pass both checks, as must repeated arguments.
  struct ValueFlow {
    SmallVector<const Value *, 8> pending;
    SmallPtrSet<const Value *, 16> seen;

    explicit ValueFlow(const Value *root) { push(root); }
    void push(const Value *v) {
      if (seen.insert(v).second)
        pending.push_back(v);
    }
    const Value *next() { return pending.empty() ? nullptr : pending.pop_back_val(); }

    enum Kind { Integer, Pointer };
    bool argument(const CallBase &call, const Use &use, Kind kind) {
      if (!call.isArgOperand(&use))
        return false;
      const Function *callee = ir::calledFunction(call);
      unsigned i = call.getArgOperandNo(&use);
      if (!callee || callee->isDeclaration() || i >= callee->arg_size())
        return false;
      if (kind == Pointer && (call.paramHasAttr(i, Attribute::ByVal) ||
                              call.paramHasAttr(i, Attribute::InAlloca)))
        return false;
      push(callee->getArg(i));
      return true;
    }

    // An indirect use prevents a complete list. Keep any direct callers
    // already queued for policies that continue after an escape.
    bool callers(const ReturnInst &ret) {
      const Function *f = ret.getFunction();
      for (const Use &use : f->uses()) {
        auto *call = dyn_cast<CallBase>(use.getUser());
        if (!call || !call->isCallee(&use) || ir::calledFunction(*call) != f)
          return false;
        push(call);
      }
      return true;
    }
  };

  static bool pointerExpression(const ConstantExpr &ce) {
    return isa<GEPOperator>(ce) || ce.getOpcode() == Instruction::BitCast ||
           ce.getOpcode() == Instruction::AddrSpaceCast;
  }

  struct PointerTracker : CaptureTracker {
    ValueFlow flow;
    bool found = false;
    explicit PointerTracker(const Value *root) : flow(root) {}
    void tooManyUses() override { found = true; }
    bool run() {
      while (const Value *v = flow.next()) {
        PointerMayBeCaptured(v, this, MaxCaptureUses);
        if (found)
          break;
      }
      return found;
    }

    bool forward(const Use &use) {
      const User *user = use.getUser();
      if (auto *ce = dyn_cast<ConstantExpr>(user); ce && pointerExpression(*ce)) {
        flow.push(ce);
        return true;
      }
      if (auto *call = dyn_cast<CallBase>(user))
        return flow.argument(*call, use, ValueFlow::Pointer);
      if (auto *ret = dyn_cast<ReturnInst>(user))
        return flow.callers(*ret);
      return false;
    }
  };

  bool exposed(const Value *v) {
    // The library can obtain errno through its own accessor, even when the
    // program never calls __errno_location or otherwise exposes its address.
    if (isa<GlobalVariable>(v) && v->getName() == "__vereda_errno")
      return true;
    // An external pointer cannot acquire an object's ID through a nonescaping
    // global, function or descriptor that is itself only retained by
    // llvm.compiler.used. Follow unique initializer uses to the retention
    // list. A shared aggregate or a runtime user breaks the proof, as does
    // linker retention (llvm.used).
    if (auto *root = dyn_cast<GlobalObject>(v);
        root && root->getParent()->getModuleInlineAsm().empty()) {
      const Value *at = root;
      for (unsigned depth = 0; depth < MaxCaptureUses && at->hasOneUse(); ++depth) {
        if (auto *g = dyn_cast<GlobalObject>(at)) {
          auto *var = dyn_cast<GlobalVariable>(g);
          if (var ? !var->hasInitializer() || var->isExternallyInitialized()
                  : !g->hasLocalLinkage())
            break;
        } else if (!isa<ConstantAggregate>(at)) {
          break;
        }
        const User *next = *at->user_begin();
        if (auto *owner = dyn_cast<GlobalVariable>(next);
            owner && isa<ConstantArray>(at) && ir::compilerRetentionList(*owner))
          return false;
        at = next;
      }
    }
    struct Tracker : PointerTracker {
      bool local, tls;
      Tracker(const Value *v, bool tls)
          : PointerTracker(v), local(isa<AllocaInst>(v)), tls(tls) {}
      bool shouldExplore(const Use *u) override {
        // Threaded IR marks observations volatile. An atomic access through
        // a TLS pointer is still private, but storing the pointer can publish it.
        if (tls) {
          const User *user = u->getUser();
          if (isa<LoadInst>(user) ||
              (isa<StoreInst>(user) && u->getOperandNo() == StoreInst::getPointerOperandIndex()) ||
              (isa<AtomicRMWInst, AtomicCmpXchgInst>(user) && u->getOperandNo() == 0))
            return false;
        }
        return !local || !analysis::volatileAddressUse(u);
      }
      Action captured(const Use *u, UseCaptureInfo ci) override {
        if (forward(*u) || integerDifference(u->getUser()))
          return ContinueIgnoringReturn;
        // A return that could not be followed has an indirect caller.
        found = isa<ReturnInst>(u->getUser()) || !isa<Instruction>(u->getUser()) ||
                !capturesAddressIsNullOnly(ci.UseCC);
        return found ? Stop : Continue;
      }
    };
    auto [it, inserted] = statics.exposes.try_emplace(v, true);
    if (inserted) {
      auto *global = dyn_cast<GlobalVariable>(v);
      Tracker tracker(v, threads && global && global->isThreadLocal());
      it->second = tracker.run();
    }
    return it->second;
  }

  // Address bytes can outlive a call without capturing pointer provenance.
  bool capturedStackLocal(const AllocaInst &a) {
    auto [it, first] = statics.stackCaptures.try_emplace(&a, true);
    if (first)
      it->second = !analysis::framePrivateLocal(&a);
    return it->second;
  }

  // Where the program can observe an object's address beyond its provenance:
  // its relative order or its adjacency to another object. Only such objects
  // need a free place (Memory::Object::observed); every other one keeps the
  // gapped chain. Static and conservative over the IR:
  // - a pointer into v reaches a ptrtoint whose integer relates it to other
  //   addresses (unobservedAddress), an ordered compare with a pointer that
  //   may be into another object (not a relation the bounds check prunes), an
  //   equality compare with another identified object, or inline assembly;
  // - v escapes (stored, or passed where Vereda cannot follow it) and the
  //   program so observes a pointer no object's tracker follows (tracked), or
  //   reads pointer bytes as integers it so uses (ObservationFacts::indirect);
  // - where the program makes up addresses (converts to a pointer an integer
  //   it did not rebuild from pointers, rebuiltAddress, or takes a pointer
  //   from an unknown external or a nondet call: ObservationFacts::intToPtr),
  //   v is compared for equality with any pointer.
  // Not counted, so as on main: an equality compare between pointers neither
  // of which can be attributed, and a made-up address dereferenced without
  // a compare.
  bool prunedRelations = false;
  bool queriesPointers = false; // ir::queriesPointers
  const Function *entryFunction = nullptr;

  // Allocation sites a pointer can be attributed to.
  static bool identifiedObject(const Value *root) {
    if (isa<AllocaInst, GlobalObject>(root))
      return true;
    auto *call = dyn_cast<CallBase>(root);
    const Function *f = call ? ir::calledFunction(*call) : nullptr;
    return f && f->isDeclaration() &&
           is_contained<StringRef>({"malloc", "calloc"}, f->getName());
  }
  static const Value *identified(const Value *p) {
    SmallPtrSet<const Function *, 8> active;
    const Value *root = differenceObject(p, active);
    return root && identifiedObject(root) ? root : nullptr;
  }
  // Whether every object p may point into is one whose own tracker
  // (observed) reaches p: an allocation site, an object reaching p through
  // defined calls and returns, or a formal of the entry or of a function
  // called only directly with such actuals. A pointer loaded from memory, made
  // from an integer or returned by a bodyless call is not.
  bool tracked(const Value *p, SmallPtrSetImpl<const Value *> &active) {
    SmallVector<const Value *, 4> roots;
    getUnderlyingObjects(p, roots, nullptr, 0);
    for (const Value *root : roots) {
      if (identifiedObject(root) || isa<ConstantPointerNull>(root) || !active.insert(root).second)
        continue;
      if (auto *arg = dyn_cast<Argument>(root)) {
        const Function *f = arg->getParent();
        if (f == entryFunction)
          continue;
        if (f->hasAddressTaken() || arg->hasByValAttr())
          return false;
        for (const Use &use : f->uses()) {
          auto *call = dyn_cast<CallBase>(use.getUser());
          if (!call || !call->isCallee(&use) || arg->getArgNo() >= call->arg_size() ||
              !tracked(call->getArgOperand(arg->getArgNo()), active))
            return false;
        }
        continue;
      }
      auto *call = dyn_cast<CallBase>(root);
      const Function *f = call ? ir::calledFunction(*call) : nullptr;
      if (!f || f->isDeclaration())
        return false;
      for (const BasicBlock &bb : *f)
        if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
          if (!tracked(ret->getReturnValue(), active))
            return false;
    }
    return true;
  }
  bool tracked(const Value *p) {
    SmallPtrSet<const Value *, 8> active;
    return tracked(p, active);
  }
  static bool sameObject(const Value *a, const Value *b) {
    SmallPtrSet<const Function *, 8> active;
    const Value *x = differenceObject(a, active);
    active.clear();
    return x && x == differenceObject(b, active);
  }
  // Whether integer v, computed from one pointer's address, reveals nothing
  // of where objects lie relative to each other. It may be combined with
  // integers holding no address (mayHoldAddress), compared with a constant
  // below the first page, converted back to a pointer, kept in a local only
  // written, passed to a library model, to an external Vereda knows nothing
  // of (its result is unconstrained anyway), to a call that ends the path (a
  // Rust panic or exit, never walked) or to a defined function that uses it
  // so, returned to calls that do (aggregates are followed whole), and
  // subtracted from or compared with an address in the same object. A
  // compare with a larger constant counts: it can tell an address the chain
  // could never give.
  bool unobservedAddress(const Value *v, SmallPtrSetImpl<const Value *> &seen,
                         bool *usesLastPage = nullptr) {
    for (const Use &use : v->uses()) {
      const User *u = use.getUser();
      unsigned opcode = Operator::getOpcode(u);
      if (!seen.insert(u).second || opcode == Instruction::IntToPtr)
        continue;
      if (auto *call = dyn_cast<CallBase>(u)) {
        const Function *f = ir::calledFunction(*call);
        if (endsPath(*call) || (f && (isModel(*f) || unknownExternal(*f))))
          continue;
        if (f && !f->isDeclaration() && call->isArgOperand(&use) &&
            call->getArgOperandNo(&use) < f->arg_size() &&
            unobservedAddress(f->getArg(call->getArgOperandNo(&use)), seen, usesLastPage))
          continue;
        return false;
      }
      if (auto *store = dyn_cast<StoreInst>(u)) {
        // A local or global the program only loads and stores directly
        // (the driver harnesses keep error codes in such globals): follow
        // what its loads give.
        const Value *slot = store->getPointerOperand();
        if (use.getOperandNo() != 0 || !isa<AllocaInst, GlobalVariable>(slot) ||
            !all_of(slot->users(), [&](const User *w) {
              if (auto *other = dyn_cast<StoreInst>(w))
                return other->getPointerOperand() == slot && other->getValueOperand() != slot;
              return isa<LoadInst>(w) ||
                     (isa<IntrinsicInst>(w) && cast<IntrinsicInst>(w)->isLifetimeStartOrEnd());
            }))
          return false;
        for (const User *w : slot->users())
          if (isa<LoadInst>(w) && !unobservedAddress(w, seen, usesLastPage))
            return false;
        continue;
      }
      if (isa<PHINode, CastInst, InsertValueInst, ExtractValueInst>(u) ||
          (isa<SelectInst>(u) && u->getOperand(0) != v)) {
        if (!unobservedAddress(u, seen, usesLastPage))
          return false;
        continue;
      }
      if (auto *ret = dyn_cast<ReturnInst>(u)) {
        const Function *f = ret->getFunction();
        if (f == entryFunction || f->hasAddressTaken())
          return false;
        for (const User *call : f->users())
          if (!unobservedAddress(call, seen, usesLastPage))
            return false;
        continue;
      }
      if (!isa<BinaryOperator, ICmpInst>(u) && !(isa<ConstantExpr>(u) && Instruction::isBinaryOp(opcode)))
        return false;
      const Value *other = u->getOperand(use.getOperandNo() ^ 1);
      // Two addresses compared for equality are two pointers so compared
      // (CIL writes every pointer compare so): count it as comparesObjects
      // would, for the object v's pointer is attributed to.
      const Value *x = ir::addressOperand(v), *y = ir::addressOperand(other);
      if (x && y && isa<ICmpInst>(u) && cast<ICmpInst>(u)->isEquality()) {
        if (identified(x) && equalityObserves(x, y))
          return false;
        continue;
      }
      if (mayHoldAddress(other)) {
        if (pointerDifference(u))
          continue;
        const Value *x = addressRoot(v), *y = addressRoot(other);
        // A compare with a function's address tells nothing; a difference
        // from one is followed, as it can be added back.
        if (codeAddress(x) || codeAddress(y)) {
          if (opcode != Instruction::ICmp && !unobservedAddress(u, seen, usesLastPage))
            return false;
          continue;
        }
        if ((opcode == Instruction::Sub || opcode == Instruction::ICmp) && x && y &&
            sameObject(x, y))
          continue;
        return false;
      }
      if (opcode == Instruction::ICmp) {
        auto *c = dyn_cast<ConstantInt>(other);
        // An address itself in the last page: an integer made from it by
        // arithmetic may be in any page.
        if (!c || !(c->getValue().ult(memory::Memory::FirstPage) ||
                    (ir::addressOperand(v) && pageConstant(c, pointerBits(u)))))
          return false;
        if (usesLastPage && !ir::addressOperand(v))
          *usesLastPage = true;
        continue;
      }
      if (!unobservedAddress(u, seen, usesLastPage))
        return false;
    }
    return true;
  }
  // Whether integer v may hold bits of an address: a ptrtoint feeds it
  // through integer arithmetic, casts, phis or selects.
  static bool mayHoldAddress(const Value *v) {
    SmallVector<const Value *, 8> work{v};
    SmallPtrSet<const Value *, 16> seen;
    while (!work.empty()) {
      const Value *x = work.pop_back_val();
      if (!seen.insert(x).second)
        continue;
      if (seen.size() > 64 || ir::addressOperand(x))
        return true;
      if (isa<PHINode, SelectInst, CastInst, BinaryOperator>(x) ||
          (isa<ConstantExpr>(x) && Instruction::isBinaryOp(Operator::getOpcode(x))))
        for (const Value *op : cast<User>(x)->operands())
          if (op->getType()->isIntegerTy())
            work.push_back(op);
    }
    return false;
  }
  // A C pointer subtraction, as clang emits it: the difference of two
  // pointers into different objects is undefined (C17 6.5.6p9), so it is
  // taken as one within an object and observes no layout; differenceInObject
  // refuses an answer where it is not. An integer difference of two
  // converted addresses is defined and still counts.
  static bool pointerDifference(const User *u) {
    auto *sub = dyn_cast<BinaryOperator>(u);
    return sub && sub->getOpcode() == Instruction::Sub && sub->getName().starts_with("sub.ptr.sub") &&
           ir::addressOperand(sub->getOperand(0)) && ir::addressOperand(sub->getOperand(1));
  }
  // Claims that the pointers sub subtracts share an object, as
  // pointerDifference took them to. Where they do not, the difference depends
  // on a layout the walk may have fixed: no property fails, but without
  // another failure the answer is UNKNOWN. Older generations of one site
  // share a tag in an induction step, but their offsets are unconstrained, so
  // the difference already takes every value there.
  void differenceInObject(const Instruction &sub, Term guard) {
    Term p = enc.value(ir::addressOperand(sub.getOperand(0)));
    Term q = enc.value(ir::addressOperand(sub.getOperand(1)));
    Term apart = t.land(guard, t.lnot(enc.assuming(t.eq(mem.object(p), mem.object(q)))));
    if (!t.isFalse(apart))
      claim(checks::Property::Unwinding, ir::location(sub),
            "subtraction of pointers that may be into different objects", "", 0, apart,
            {&sub, &differenceCheck});
  }
  bool unobservedAddress(const User *cast, bool *usesLastPage = nullptr) {
    SmallPtrSet<const Value *, 8> seen;
    return integerDifference(cast) || unobservedAddress(cast, seen, usesLastPage);
  }
  // The pointer whose address integer v holds, up to constant offsets and
  // masks clearing low bits.
  static const Value *addressRoot(const Value *v) {
    for (unsigned depth = 0; depth < 8; ++depth) {
      if (const Value *p = ir::addressOperand(v))
        return p;
      unsigned opcode = Operator::getOpcode(v);
      if (opcode != Instruction::Add && opcode != Instruction::Sub && opcode != Instruction::And)
        return nullptr;
      v = cast<User>(v)->getOperand(0);
    }
    return nullptr;
  }
  // A C library model (ir links them for calls without a body). What a model
  // does with an address is the C library's specified behaviour, which does
  // not depend on where objects lie, so it observes nothing; only the text
  // %p prints does, and a program that parses it back is not modelled.
  static bool isModel(const Function &f) { return f.getMetadata("vereda.linked.model"); }
  // A bodyless function the walker knows nothing of: its result is
  // unconstrained whatever integers it gets, so it reads none of them.
  bool unknownExternal(const Function &f) const {
    LibFunc lib;
    StringRef name = f.getName();
    return f.isDeclaration() && !f.isIntrinsic() && !name.starts_with("__VERIFIER_") &&
           (!name.starts_with("__vereda") || name.starts_with("__vereda_unknown_target")) &&
           !statics.tlii.getLibFunc(name, lib);
  }
  // A call the walker ends the path at without walking the callee.
  bool endsPath(const CallBase &c) {
    const Function *f = ir::calledFunction(c);
    if (!f || !(f->getName().starts_with("_R") || f->getName().starts_with("_ZN")))
      return false;
    RustCallInfo info = rustCallInfo(f);
    return info.kind == RustCallInfo::Kind::Exit || info.kind == RustCallInfo::Kind::Panic ||
           (info.kind == RustCallInfo::Kind::LibraryPanic &&
            (c.doesNotReturn() || isa_and_nonnull<UnreachableInst>(c.getNextNode())));
  }
  // Whether integer v only rebuilds addresses read from pointers, up to
  // constant offsets and low bits set or cleared (tagged pointers): an
  // inttoptr of it names no address the program made up. Nonzero offsets
  // can wrap into the first page, so they still require last-page reservation.
  static bool rebuiltAddress(const Value *v, SmallPtrSetImpl<const Value *> &seen,
                             bool &offset) {
    if (!seen.insert(v).second || ir::addressOperand(v))
      return true;
    if (auto *phi = dyn_cast<PHINode>(v))
      return all_of(phi->incoming_values(),
                    [&](const Value *in) { return rebuiltAddress(in, seen, offset); });
    if (auto *sel = dyn_cast<SelectInst>(v))
      return rebuiltAddress(sel->getTrueValue(), seen, offset) &&
             rebuiltAddress(sel->getFalseValue(), seen, offset);
    unsigned opcode = Operator::getOpcode(v);
    if (opcode != Instruction::Add && opcode != Instruction::Sub && opcode != Instruction::And &&
        opcode != Instruction::Or && opcode != Instruction::Xor)
      return false;
    auto *op = cast<User>(v);
    bool swap = opcode != Instruction::Sub && isa<ConstantInt>(op->getOperand(0));
    auto *c = dyn_cast<ConstantInt>(op->getOperand(swap ? 0 : 1));
    if (!c)
      return false;
    APInt low = opcode == Instruction::And ? ~c->getValue() : c->getValue();
    if (opcode != Instruction::Add && opcode != Instruction::Sub &&
        low.uge(memory::Memory::FirstPage))
      return false;
    if ((opcode == Instruction::Add || opcode == Instruction::Sub) && !c->isZero())
      offset = true;
    return rebuiltAddress(op->getOperand(swap ? 1 : 0), seen, offset);
  }
  // A constant no object's address or one-past address can equal or lie
  // beyond: one in the first page, or, at the width of a pointer, in the
  // last (Memory::belowLastPage), where the error pointers lie.
  static bool pageConstant(const ConstantInt *c, unsigned bits) {
    const APInt &v = c->getValue();
    return v.ult(memory::Memory::FirstPage) ||
           (v.getBitWidth() == bits && (-v).ule(memory::Memory::FirstPage));
  }
  static unsigned pointerBits(const User *u) {
    auto *i = dyn_cast<Instruction>(u);
    return i ? i->getModule()->getDataLayout().getPointerSizeInBits() : 0;
  }
  // A null pointer, or a constant one in the first or last page, as the
  // integer compares in unobservedAddress take them.
  static bool lowConstant(const Value *p, unsigned bits) {
    if (isa<ConstantPointerNull>(p))
      return true;
    auto *ce = dyn_cast<ConstantExpr>(p);
    auto *c = ce && ce->getOpcode() == Instruction::IntToPtr
                  ? dyn_cast<ConstantInt>(ce->getOperand(0))
                  : nullptr;
    return c && pageConstant(c, bits);
  }
  // Where the program makes up addresses, a pointer it compares for
  // equality may be one; the object compared can then be told apart by
  // where it lies.
  bool equalityObserves(const Value *a, const Value *b) {
    if (unrelated(a, b))
      return false;
    return (identified(a) || identified(b)) &&
           ((identified(a) && identified(b)) || statics.observation->intToPtr);
  }
  // A function's address: code and data addresses never meet, and a
  // function's address can only equal another function's or null, whatever
  // the layout, so comparing it with, or subtracting it from, any pointer
  // but a constant address observes no object.
  static bool codeAddress(const Value *p) {
    return p && isa<Function>(getUnderlyingObject(p));
  }
  static bool constantAddress(const Value *p) {
    auto *ce = dyn_cast<ConstantExpr>(p);
    return ce && ce->getOpcode() == Instruction::IntToPtr && isa<ConstantInt>(ce->getOperand(0));
  }
  // Two pointers whose compare tells nothing of where objects lie: one is
  // null or a constant in the first or last page, one is a function's
  // address and the other no constant address, or both are into one object.
  bool unrelated(const Value *a, const Value *b) {
    unsigned bits = mem.pointerBits();
    return lowConstant(a, bits) || lowConstant(b, bits) ||
           (codeAddress(a) && !constantAddress(b)) || (codeAddress(b) && !constantAddress(a)) ||
           sameObject(a, b);
  }
  // Whether cmp observes more than equality to null or a same-object relation.
  bool comparesObjects(const ICmpInst *cmp) {
    const Value *a = cmp->getOperand(0), *b = cmp->getOperand(1);
    if (cmp->isEquality())
      return equalityObserves(a, b);
    if (unrelated(a, b))
      return false;
    return !prunedRelations || !cmp->getMetadata("vereda.checked-pointer-relation");
  }
  const ObservationFacts &observationFacts(const Module &m) {
    auto &observation = statics.observation;
    if (observation)
      return *observation;
    ObservationFacts &facts = observation.emplace(ObservationFacts{});
    SmallVector<const Constant *, 16> work;
    DenseSet<const Constant *> seen;
    auto lastPageInt = [&](const ConstantInt *c) {
      const APInt &v = c->getValue();
      return v.getBitWidth() == mem.pointerBits() && !v.isZero() &&
             (-v).ule(memory::Memory::FirstPage);
    };
    auto constants = [&](const Value *v) {
      if (auto *c = dyn_cast<Constant>(v); c && !isa<GlobalValue>(c) && seen.insert(c).second)
        work.push_back(c);
      while (!work.empty()) {
        const Constant *c = work.pop_back_val();
        if (auto *ce = dyn_cast<ConstantExpr>(c); ce && ce->getOpcode() == Instruction::IntToPtr) {
          SmallPtrSet<const Value *, 8> rebuilt;
          bool offset = false;
          bool dynamic = !rebuiltAddress(ce->getOperand(0), rebuilt, offset);
          facts.lastPage |= offset;
          if (auto *ci = dyn_cast<ConstantInt>(ce->getOperand(0)))
            facts.lastPage |= lastPageInt(ci);
          else
            facts.lastPage |= dynamic;
          facts.intToPtr |= !lowConstant(ce, mem.pointerBits()) && dynamic;
        } else if (auto *ce = dyn_cast<ConstantExpr>(c);
                   ce && ir::addressOperand(ce)) {
          bool addrArith = false;
          if (unobservedAddress(ce, &addrArith) && addrArith)
            facts.lastPage = true;
        }
        for (const Use &u : c->operands())
          if (auto *k = dyn_cast<Constant>(u.get()); k && !isa<GlobalValue>(k) && seen.insert(k).second)
            work.push_back(k);
      }
    };
    for (const GlobalVariable &g : m.globals())
      if (g.hasInitializer())
        constants(g.getInitializer());
    for (const Function &f : m) {
      if (f.isDeclaration() || isModel(f))
        continue;
      // Per address operand: accessed as a pointer, stored as an integer,
      // and the integer loads. Bytes of a pointer read as an integer hold
      // an address; an integer read as a pointer is a made-up address.
      struct Access {
        bool pointer = false, pointerLoad = false, intStore = false;
        SmallVector<const LoadInst *, 2> intLoads;
      };
      MapVector<const Value *, Access> access;
      for (const Instruction &inst : instructions(f)) {
        for (const Use &u : inst.operands())
          constants(u.get());
        if (isa<IntToPtrInst>(inst)) {
          SmallPtrSet<const Value *, 8> seen;
          bool offset = false;
          if (!rebuiltAddress(inst.getOperand(0), seen, offset))
            facts.intToPtr = facts.lastPage = true;
          facts.lastPage |= offset;
        } else if (const Value *p = ir::addressOperand(&inst)) {
          bool addrArith = false;
          if (!unobservedAddress(&inst, &addrArith)) {
            if (!tracked(p))
              facts.indirect = true;
          } else if (addrArith) {
            facts.lastPage = true;
          }
        } else if (auto *cmp = dyn_cast<ICmpInst>(&inst)) {
          if (cmp->getOperand(0)->getType()->isPointerTy()) {
            if (!cmp->isEquality() && comparesObjects(cmp) &&
                (!tracked(cmp->getOperand(0)) || !tracked(cmp->getOperand(1))))
              facts.indirect = true;
          } else {
            for (unsigned i : {0u, 1u})
              if (ir::addressOperand(cmp->getOperand(i)))
                if (auto *ci = dyn_cast<ConstantInt>(cmp->getOperand(i ^ 1)); ci && lastPageInt(ci))
                  facts.lastPage = true;
          }
        } else if (auto *call = dyn_cast<CallBase>(&inst)) {
          // An unknown external or a nondet call returns a pointer as a
          // made-up address. The value ir gives an uninitialised local is
          // indeterminate: comparing it is undefined.
          const Function *callee = ir::calledFunction(*call);
          StringRef name = callee ? callee->getName() : "";
          facts.indirect |= call->isInlineAsm();
          // A fresh code address excludes every data object. Preserve the
          // bounds used to solve that whole-layout disjointness query.
          facts.lastPage |= callee && callee->getIntrinsicID() == Intrinsic::returnaddress;
          facts.intToPtr |= call->getType()->isPointerTy() && callee &&
                            (unknownExternal(*callee) ||
                             (name.starts_with("__VERIFIER_nondet") &&
                              !name.starts_with("__VERIFIER_nondet_uninitialised.")));
        }
        if (auto *load = dyn_cast<LoadInst>(&inst)) {
          Access &a = access[load->getPointerOperand()];
          if (load->getType()->isPointerTy())
            a.pointer = a.pointerLoad = true;
          else if (load->getType()->isIntegerTy())
            a.intLoads.push_back(load);
        } else if (auto *store = dyn_cast<StoreInst>(&inst)) {
          Access &a = access[store->getPointerOperand()];
          Type *ty = store->getValueOperand()->getType();
          a.pointer |= ty->isPointerTy();
          a.intStore |= ty->isIntegerTy();
        }
      }
      // Integer bytes only copied to memory (a struct copied field by
      // field) inspect nothing; their destination holds pointer bytes then.
      SmallVector<const Value *, 8> work;
      for (const auto &[at, a] : access)
        if (a.pointer)
          work.push_back(at);
      DenseSet<const Value *> done;
      while (!work.empty()) {
        const Value *at = work.pop_back_val();
        if (!done.insert(at).second)
          continue;
        for (const LoadInst *load : access[at].intLoads) {
          bool copied = all_of(load->users(), [&](const User *u) {
            auto *store = dyn_cast<StoreInst>(u);
            return store && store->getValueOperand() == load;
          });
          if (!copied) {
            facts.indirect |= !unobservedAddress(load);
            continue;
          }
          for (const User *u : load->users())
            work.push_back(cast<StoreInst>(u)->getPointerOperand());
        }
      }
      for (const auto &[at, a] : access)
        if (a.pointerLoad && a.intStore)
          facts.intToPtr = facts.lastPage = true;
    }
    return facts;
  }

  // An object with no IR value of its own (a thread's copy of a thread-local,
  // a library buffer, a variadic area): observed wherever the program observes
  // addresses it cannot attribute.
  bool observedUnattributed() const { return statics.observation->indirect; }
  bool observed(const Value *v) {
    const ObservationFacts &facts = *statics.observation;
    struct Tracker : PointerTracker {
      Walk &walk;
      bool escaped = false;
      Tracker(const Value *v, Walk &walk) : PointerTracker(v), walk(walk) {}
      Action captured(const Use *u, UseCaptureInfo) override {
        const User *user = u->getUser();
        if (auto *inst = dyn_cast<Instruction>(user);
            inst && isModel(*inst->getFunction()) &&
            (ir::addressOperand(inst) || isa<ICmpInst>(inst)))
          return Continue;
        if (forward(*u))
          return ContinueIgnoringReturn;
        if (ir::addressOperand(user)) {
          found = !walk.unobservedAddress(user);
          return found ? Stop : Continue;
        }
        if (isa<ConstantExpr>(user)) {
          escaped = true;
          return Continue;
        }
        // A volatile access through the pointer keeps its address.
        if (isa<LoadInst>(user) || (isa<StoreInst>(user) && u->getOperandNo() == 1))
          return Continue;
        if (auto *cmp = dyn_cast<ICmpInst>(user)) {
          found = walk.comparesObjects(cmp);
          return found ? Stop : Continue;
        }
        if (auto *call = dyn_cast<CallBase>(user); call && call->isInlineAsm()) {
          found = true;
          return Stop;
        }
        escaped = true;
        return Continue;
      }
    };
    auto [it, inserted] = statics.observes.try_emplace(v, true);
    if (inserted) {
      Tracker tracker(v, *this);
      it->second = tracker.run() || (tracker.escaped && facts.indirect);
    }
    return it->second;
  }

  // Whether the walk follows local a's life (llvm.lifetime): ir found an
  // access to it that may come after its end (keepExpiredLocals), or its
  // address, or one into it, goes somewhere it can outlive the local (a
  // phi, a select, memory, a return, a call that may keep it). Any other
  // local is never reached once its life ends, and following it would cost
  // the path's dead array a store at every marker, which on
  // esbmc-unix2/27_exStbFb's loop more than doubled the solve.
  bool mortal(const AllocaInst &a) {
    auto [it, inserted] = statics.mortals.try_emplace(&a, true);
    if (!inserted || a.getMetadata(ir::AccessedAfterEnd))
      return it->second;
    SmallVector<const Value *, 8> work{&a};
    while (!work.empty()) {
      const Value *v = work.pop_back_val();
      for (const Use &use : v->uses()) {
        const User *u = use.getUser();
        if (isa<GetElementPtrInst>(u)) {
          work.push_back(u);
          continue;
        }
        auto *store = dyn_cast<StoreInst>(u);
        auto *call = dyn_cast<CallBase>(u);
        bool stays =
            isa<LoadInst, ICmpInst>(u) || (store && store->getValueOperand() != v) ||
            (call && (marksOnly(call) ||
                      (ir::calledFunction(*call) &&
                       ir::calledFunction(*call)->getName().starts_with("__vereda_check_")) ||
                      (call->isArgOperand(&use) &&
                       !capturesAnyProvenance(
                           CaptureComponents(call->getCaptureInfo(call->getArgOperandNo(&use)))))));
        if (!stays)
          return true;
      }
    }
    return it->second = false;
  }

  bool provenanceCaptured(const Value *v) {
    struct Tracker : CaptureTracker {
      bool capturedProvenance = false;
      SmallVector<const Value *, 8> work;
      SmallPtrSet<const Use *, 32> seen;
      void tooManyUses() override { capturedProvenance = true; }
      bool shouldExplore(const Use *u) override {
        if (capturedProvenance || !seen.insert(u).second)
          return false;
        if (seen.size() > MaxCaptureUses) {
          tooManyUses();
          return false;
        }
        return true;
      }
      Action captured(const Use *u, UseCaptureInfo ci) override {
        if (capturedProvenance)
          return Stop;
        auto *ce = dyn_cast<ConstantExpr>(u->getUser());
        if (ce && ce->getType()->isPointerTy() && pointerExpression(*ce)) {
          // LLVM conservatively captures constant expressions. As in exposed,
          // follow pointer-preserving expressions to their actual uses instead.
          work.push_back(ce);
          return ContinueIgnoringReturn;
        }
        capturedProvenance = capturesAnyProvenance(ci.UseCC);
        return capturedProvenance ? Stop : Continue;
      }
    };
    auto [it, inserted] = statics.capturedProvenance.try_emplace(v, true);
    if (inserted) {
      Tracker tracker;
      tracker.work.push_back(v);
      while (!tracker.work.empty() && !tracker.capturedProvenance)
        PointerMayBeCaptured(tracker.work.pop_back_val(), &tracker, MaxCaptureUses);
      it->second = tracker.capturedProvenance;
    }
    return it->second;
  }

  // Whether the alloca or global v gets arrays of its own (memory.h, #71):
  // a getelementptr reaches it at a symbolic offset, which is where a short
  // chain and a pointer-width index pay, and no pointer to it is stored or
  // passed on (only its provenance counts; comparing its address does not),
  // so few accesses reach it through an unknown pointer, where each object
  // with arrays of its own is one more choice. Returns the bits of their
  // elements (elementBits), or 0 for none.
  unsigned ownsArrays(const Value *v, const DataLayout &dl) {
    auto [it, inserted] = owns.try_emplace(v, 0);
    if (!inserted)
      return it->second;
    // Keep storage eligibility stable: more precise capture tracking for
    // holdsNoPointers does not by itself make private arrays profitable.
    if (capturesAnything(
            PointerMayBeCaptured(v, CaptureComponents::Provenance, capturesAnything, MaxCaptureUses)
                .WithRet))
      return it->second;
    SmallVector<const Value *, 8> work{v};
    SmallPtrSet<const Value *, 8> seen;
    while (!work.empty())
      for (const User *u : work.pop_back_val()->users())
        if (auto *g = dyn_cast<GEPOperator>(u); g && seen.insert(g).second) {
          if (!g->hasAllConstantIndices())
            return it->second = elementBits(v, dl);
          work.push_back(g);
        }
    return 0;
  }

  static bool containsPointer(const Type *root) {
    SmallVector<const Type *, 8> work{root};
    while (!work.empty()) {
      const Type *ty = work.pop_back_val();
      if (ty->isPointerTy())
        return true;
      if (auto *st = dyn_cast<StructType>(ty))
        work.append(st->element_begin(), st->element_end());
      else if (auto *at = dyn_cast<ArrayType>(ty))
        work.push_back(at->getElementType());
      else if (auto *vt = dyn_cast<VectorType>(ty))
        work.push_back(vt->getElementType());
    }
    return false;
  }

  // A call that marks a local without reading or writing it: ir's
  // __vereda_uninitialised and __vereda_check_access, or llvm.lifetime.
  static bool marksOnly(const CallBase *c) {
    const Function *f = ir::calledFunction(*c);
    return f && (f->getName() == "__vereda_uninitialised" ||
                 f->getName() == "__vereda_check_access" ||
                 f->getIntrinsicID() == Intrinsic::lifetime_start ||
                 f->getIntrinsicID() == Intrinsic::lifetime_end);
  }

  static bool isMemoryCopyOrSet(const CallBase *c, bool &isCopy) {
    const Function *callee = ir::calledFunction(*c);
    if (!callee || c->arg_size() < 3 || !c->use_empty())
      return false;
    StringRef name = callee->getName();
    isCopy = name.starts_with("llvm.memcpy") || name.starts_with("llvm.memmove") ||
             name == "memcpy" || name == "memmove";
    return isCopy || name.starts_with("llvm.memset") || name == "memset";
  }

  // A same-object difference may be observed as an integer, but must never
  // reconstruct an address. Follow SSA integer computations; memory and
  // unknown calls are excluded because they could hide a later inttoptr.
  static bool integerOnly(const Value *root) {
    ValueFlow flow(root);
    while (const Value *v = flow.next()) {
      for (const Use &use : v->uses()) {
        const User *u = use.getUser();
        if (isa<UncondBrInst, CondBrInst, SwitchInst>(u))
          continue;
        if ((isa<BinaryOperator, PHINode, SelectInst, CastInst, ICmpInst>(u)) &&
            u->getType()->isIntegerTy()) {
          flow.push(u);
          continue;
        }
        if (auto *call = dyn_cast<CallBase>(u)) {
          const Function *f = ir::calledFunction(*call);
          if (f && (f->getName() == "__VERIFIER_assume" ||
                    f->getName() == "__VERIFIER_assert"))
            continue;
          if (flow.argument(*call, use, ValueFlow::Integer))
            continue;
        }
        if (auto *ret = dyn_cast<ReturnInst>(u); ret && flow.callers(*ret))
          continue;
        return false;
      }
    }
    return true;
  }

  // Resolve one object through pointer joins and defined pointer returns. A
  // callee's formal is mapped at this call site; different formals are never
  // assumed to alias. Recursive returns and returned local objects fail closed.
  static const Value *differenceObject(const Value *v,
                                      SmallPtrSetImpl<const Function *> &active) {
    SmallVector<const Value *, 4> roots;
    getUnderlyingObjects(v, roots, nullptr, 0);
    const Value *object = nullptr;
    for (const Value *root : roots) {
      if (auto *call = dyn_cast<CallBase>(root)) {
        const Function *f = ir::calledFunction(*call);
        if (!f || f->isDeclaration() || !active.insert(f).second)
          return nullptr;
        const Value *returned = nullptr;
        bool valid = true;
        for (const BasicBlock &bb : *f) {
          auto *ret = dyn_cast<ReturnInst>(bb.getTerminator());
          if (!ret)
            continue;
          const Value *base = differenceObject(ret->getReturnValue(), active);
          if (!base || (returned && returned != base)) {
            valid = false;
            break;
          }
          returned = base;
        }
        if (!valid || !returned)
          return nullptr;
        if (auto *arg = dyn_cast<Argument>(returned)) {
          if (arg->getParent() != f || arg->getArgNo() >= call->arg_size() ||
              call->paramHasAttr(arg->getArgNo(), Attribute::ByVal) ||
              call->paramHasAttr(arg->getArgNo(), Attribute::InAlloca))
            return nullptr;
          root = differenceObject(call->getArgOperand(arg->getArgNo()), active);
        } else if (isa<GlobalValue>(returned)) {
          root = returned;
        } else {
          return nullptr;
        }
        active.erase(f);
      }
      if (!root || (object && object != root))
        return nullptr;
      object = root;
    }
    return object;
  }

  static bool integerDifference(const User *u) {
    if (!isa<Instruction>(u) || !ir::addressOperand(u))
      return false;
    for (const User *use : u->users()) {
      auto *sub = dyn_cast<BinaryOperator>(use);
      const Value *a = sub ? ir::addressOperand(sub->getOperand(0)) : nullptr;
      const Value *b = sub ? ir::addressOperand(sub->getOperand(1)) : nullptr;
      if (!a || !b || sub->getOpcode() != Instruction::Sub || !integerOnly(sub))
        return false;
      SmallPtrSet<const Function *, 8> active;
      const Value *left = differenceObject(a, active);
      const Value *right = differenceObject(b, active);
      // An integer difference between objects reveals their relative addresses,
      // even when only an assume or branch observes it. Either address can then
      // be rebuilt from the other and an independently constrained integer.
      if (!left || left != right)
        return false;
    }
    return true;
  }

  // Whether v, an alloca or global, can never hold a pointer with provenance:
  // every alias is followed through defined calls and their returns, any
  // global initialiser has no pointer type, and every reachable write
  // stores a non-pointer value, is a memset, or copies from another such object.
  // Phis and selects are followed like getelementptrs: a pointer derived from
  // v may reach v's bytes only through them, and their other operands, which
  // point elsewhere, do not matter here. clang turns max(a, b) over two
  // globals into a phi of their addresses feeding one load (SV-COMP's
  // hardness tasks), which must not make either global look like a pointer.
  bool holdsNoPointers(const Value *root, const Value *assumeOk = nullptr) {
    if (auto it = noPointers.find(root); it != noPointers.end())
      return it->second;
    SmallPtrSet<const Value *, 8> visiting;
    if (assumeOk)
      visiting.insert(assumeOk);
    SmallVector<const Value *, 8> objWork{root};
    bool ok = true;
    while (!objWork.empty() && ok) {
      const Value *v = objWork.pop_back_val();
      if (auto it = noPointers.find(v); it != noPointers.end()) {
        if (!it->second)
          ok = false;
        continue;
      }
      if (!isa<AllocaInst>(v) && !isa<GlobalVariable>(v)) {
        ok = false;
        break;
      }
      if (!visiting.insert(v).second)
        continue;
      if (auto *gv = dyn_cast<GlobalVariable>(v))
        if (!gv->hasInitializer() || containsPointer(gv->getInitializer()->getType())) {
          noPointers[v] = false;
          ok = false;
          break;
        }
      // Keep integer-to-pointer conversions and unexplained pointer loads
      // from reaching the object outside this alias walk. The exposure test
      // shares the callee and integer-difference rules with the write test.
      if (exposed(v)) {
        noPointers[v] = false;
        ok = false;
        break;
      }
      ValueFlow flow(v);
      while (const Value *p = flow.next()) {
        for (const Use &use : p->uses()) {
          const User *u = use.getUser();
          if (isa<ICmpInst>(u) || isa<LoadInst>(u) || integerDifference(u))
            continue;
          if (isa<GEPOperator, PHINode, SelectInst>(u)) {
            flow.push(u);
            continue;
          }
          if (auto *s = dyn_cast<StoreInst>(u)) {
            if (s->getValueOperand() == p || containsPointer(s->getValueOperand()->getType()) ||
                couldBeAddress(s->getValueOperand())) {
              noPointers[v] = false;
              ok = false;
              break;
            }
            continue;
          }
          if (auto *c = dyn_cast<CallBase>(u)) {
            // The dereference and offset helpers check metadata and cannot
            // put pointers into the object. Direct stores retain this call even
            // when IR preparation folds their global pointer slot to its
            // initializer.
            const Function *callee = ir::calledFunction(*c);
            if (marksOnly(c) || (callee && callee->isDeclaration() &&
                                 (callee->getName() == "__vereda_check_deref" ||
                                  callee->getName() == "__vereda_check_offset")))
              continue;
            bool isCopy = false;
            if (isMemoryCopyOrSet(c, isCopy)) {
              if (!isCopy && c->getArgOperand(0) == p)
                continue;
              if (isCopy && (c->getArgOperand(0) == p || c->getArgOperand(1) == p)) {
                if (c->getArgOperand(0) == p)
                  objWork.push_back(getUnderlyingObject(c->getArgOperand(1)));
                continue;
              }
            }
            if (flow.argument(*c, use, ValueFlow::Pointer))
              continue;
          }
          if (auto *ret = dyn_cast<ReturnInst>(u); ret && flow.callers(*ret))
            continue;
          noPointers[v] = false;
          ok = false;
          break;
        }
        if (!ok)
          break;
      }
    }
    if (ok) {
      if (!assumeOk)
        for (const Value *u : visiting)
          noPointers[u] = true;
    } else if (!assumeOk) {
      noPointers[root] = false;
    }
    return ok;
  }

  // A float is its bits, which a union or memcpy may have taken from a pointer.
  static bool carriesAddress(const Type *ty) {
    return ty->isIntegerTy() || ty->isFloatingPointTy();
  }

  // Whether the leak check must know integer v, stored to memory, as a
  // possible address (Memory::store).
  bool mayBeAddress(const Value *v) {
    if (!tracksLeaks() || threads || !carriesAddress(v->getType()))
      return false;
    return addresses().contains(v);
  }

  ir::AddressIntegers &addresses() {
    if (!statics.addresses)
      statics.addresses.emplace(statics.module);
    return *statics.addresses;
  }

  // The same before the walk knows what any load reads, to choose storage
  // that keeps each byte's provenance.
  bool couldBeAddress(const Value *v) {
    if (!tracksLeaks() || threads || !carriesAddress(v->getType()))
      return false;
    if (!statics.anyAddresses)
      statics.anyAddresses.emplace(statics.module).addLoads(statics.module);
    return statics.anyAddresses->contains(v);
  }

  bool holdsAddress(const memory::State &st, Term p, Type *ty) {
    return tracksLeaks() && !threads && carriesAddress(ty) && !ty->isIntegerTy(1) &&
           mem.anyHeap() && mem.mayHoldAddress(st, p, mem.layout().getTypeStoreSize(ty));
  }

  // The integer that i reads at p carries on an address the memory holds.
  void readsAddress(const Instruction &i, const memory::State &st, Term p, Type *ty) {
    // The provenance of the bytes may be known less well than what the
    // module ever stores there.
    if (isa<LoadInst>(i) && !couldBeAddress(&i))
      return;
    if (!i.use_empty() && !mayBeAddress(&i) && holdsAddress(st, p, ty))
      addresses().add(&i);
  }

  // N for N = 16, 32 or 64 when every use of v and of the getelementptrs
  // from it is a load or store of iN at an offset that is a multiple of N/8,
  // a comparison, the no-op __vereda_uninitialised, or a memcpy/memmove/memset
  // of a constant multiple of N/8 bytes (issue #107), with any copy into v
  // coming from an object that holds no pointers: its own arrays then hold
  // whole elements. 8, for bytes, otherwise.
  unsigned elementBits(const Value *v, const DataLayout &dl) {
    if (auto *gv = dyn_cast<GlobalVariable>(v);
        gv && gv->hasInitializer() && containsPointer(gv->getInitializer()->getType()))
      return 8;
    unsigned bits = 0;
    auto access = [&](Type *ty) {
      if (!ty->isIntegerTy() || (bits && !ty->isIntegerTy(bits)))
        return false;
      bits = ty->getIntegerBitWidth();
      return true;
    };
    SmallVector<const Value *, 8> work{v};
    SmallPtrSet<const Value *, 8> seen{v};
    SmallVector<const GEPOperator *, 8> geps;
    SmallVector<const ConstantInt *, 4> lengths;
    while (!work.empty()) {
      const Value *p = work.pop_back_val();
      for (const User *u : p->users()) {
        bool ok = isa<ICmpInst>(u) || isa<GEPOperator>(u); // a pointer is no index
        if (auto *l = dyn_cast<LoadInst>(u))
          ok = access(l->getType());
        else if (auto *s = dyn_cast<StoreInst>(u))
          ok = s->getValueOperand() != p && access(s->getValueOperand()->getType()) &&
               !couldBeAddress(s->getValueOperand());
        else if (auto *g = dyn_cast<GEPOperator>(u)) {
          if (seen.insert(g).second) {
            geps.push_back(g);
            work.push_back(g);
          }
        } else if (auto *c = dyn_cast<CallBase>(u)) {
          bool isCopy = false;
          if (marksOnly(c)) {
            ok = true;
          } else if (isMemoryCopyOrSet(c, isCopy)) {
            auto *len = dyn_cast<ConstantInt>(c->getArgOperand(2));
            bool isDst = c->getArgOperand(0) == p;
            bool isSrc = isCopy && c->getArgOperand(1) == p;
            if (len && (isDst || isSrc)) {
              ok = true;
              if (isCopy && isDst)
                ok = holdsNoPointers(getUnderlyingObject(c->getArgOperand(1)), v);
              if (ok)
                lengths.push_back(len);
            }
          }
        }
        if (!ok)
          return 8;
      }
    }
    if (bits != 16 && bits != 32 && bits != 64)
      return 8;
    // Each getelementptr moves by a multiple of N/8: its constant offset
    // and the scale of each of its indices have that many low zero bits.
    unsigned shift = Log2_32(bits / 8);
    for (const ConstantInt *len : lengths)
      if (len->getValue().countr_zero() < shift)
        return 8;
    for (const GEPOperator *g : geps) {
      SmallMapVector<Value *, APInt, 4> scales;
      APInt constant(dl.getIndexTypeSizeInBits(g->getType()), 0);
      if (!g->collectOffset(dl, constant.getBitWidth(), scales, constant) ||
          constant.countr_zero() < shift || any_of(scales, [&](const auto &s) {
            return s.second.countr_zero() + computeKnownBits(s.first, dl).countMinTrailingZeros() <
                   shift;
          }))
        return 8;
    }
    return bits;
  }

  struct FieldLayout {
    uint64_t stride;
    std::vector<memory::Memory::Field> fields;
  };

  const FieldLayout *fieldLayout(const Value *v, const DataLayout &dl) {
    auto [it, inserted] = fieldLayouts.try_emplace(v);
    if (inserted)
      it->second = computeFieldLayout(v, dl);
    return it->second ? &*it->second : nullptr;
  }

  std::optional<FieldLayout> computeFieldLayout(const Value *v, const DataLayout &dl) {
    // Keep all address observations on the source object. Only disjoint scalar
    // accesses and bounded whole-object copies/zeroing enter the partitions.
    if (exposed(v) || v->getType()->getPointerAddressSpace() != 0)
      return std::nullopt;
    Type *type = nullptr;
    bool fixed = true;
    if (auto *g = dyn_cast<GlobalVariable>(v)) {
      if (!g->hasInitializer())
        return std::nullopt;
      type = g->getValueType();
    } else if (auto *a = dyn_cast<AllocaInst>(v)) {
      type = a->getAllocatedType();
      auto *count = dyn_cast<ConstantInt>(a->getArraySize());
      fixed = count && count->isOne();
      if (!fixed && !type->isStructTy())
        return std::nullopt;
    }
    if (!type)
      return std::nullopt;
    uint64_t bytes = fixed ? dl.getTypeAllocSize(type).getFixedValue() : 0;
    if (auto *array = dyn_cast<ArrayType>(type))
      type = array->getElementType();
    else if (fixed)
      return std::nullopt;
    if (!type->isStructTy() || !type->isSized())
      return std::nullopt;
    uint64_t stride = dl.getTypeAllocSize(type).getFixedValue();
    if (stride < 2)
      return std::nullopt;
    unsigned bits = dl.getPointerSizeInBits();
    if (bits < 64 && stride >= (uint64_t(1) << bits))
      return std::nullopt;
    struct Pointer {
      const Value *value;
      APInt constant;
      unsigned depth, terms;
    };
    SmallVector<Pointer, 8> work{{v, APInt(bits, 0), 0, 0}};
    SmallPtrSet<const Value *, 16> seen{v};
    FieldLayout result{stride, {}};
    bool copiedPointers = false;
    while (!work.empty()) {
      Pointer at = work.pop_back_val();
      for (const User *u : at.value->users()) {
        if (auto *g = dyn_cast<GEPOperator>(u)) {
          SmallMapVector<Value *, APInt, 4> scales;
          APInt constant(bits, 0);
          if (at.depth >= 4 || dl.getIndexTypeSizeInBits(g->getType()) != bits ||
              !g->collectOffset(dl, bits, scales, constant) || at.terms + scales.size() > 4 ||
              any_of(scales, [&](const auto &s) { return isPowerOf2_64(stride)
                  ? s.second.countr_zero() < Log2_64(stride)
                  : !s.second.urem(APInt(bits, stride)).isZero() &&
                    !s.second.srem(APInt(bits, stride)).isZero(); }))
            return std::nullopt;
          if (seen.insert(g).second)
            work.push_back({g, at.constant + constant, at.depth + 1,
                            at.terms + static_cast<unsigned>(scales.size())});
          continue;
        }
        if (isa<ICmpInst>(u))
          continue;
        Type *access = nullptr;
        if (auto *load = dyn_cast<LoadInst>(u))
          access = load->getType();
        else if (auto *store = dyn_cast<StoreInst>(u)) {
          if (store->getValueOperand() != at.value && !couldBeAddress(store->getValueOperand()))
            access = store->getValueOperand()->getType();
        } else if (auto *call = dyn_cast<CallBase>(u)) {
          if (marksOnly(call) || (ir::calledFunction(*call) &&
                                  ir::calledFunction(*call)->getName() == "__vereda_check_alignment"))
            continue;
          bool copy = false;
          if (at.value == v && bytes && isMemoryCopyOrSet(call, copy)) {
            auto *length = dyn_cast<ConstantInt>(call->getArgOperand(2));
            auto *byte = dyn_cast<ConstantInt>(call->getArgOperand(1));
            if (length && length->getValue() == bytes &&
                ((copy && bytes <= memory::Memory::MaxBytes) || (!copy && byte && byte->isZero()))) {
              if (copy && call->getArgOperand(0) == v)
                copiedPointers |= !holdsNoPointers(getUnderlyingObject(call->getArgOperand(1)));
              continue;
            }
          }
        }
        if (!access || (!access->isIntegerTy() && !access->isPointerTy()) ||
            (access->isPointerTy() && access->getPointerAddressSpace() != 0))
          return std::nullopt;
        unsigned width = dl.getTypeStoreSize(access).getFixedValue();
        APInt remainder = at.constant.srem(APInt(at.constant.getBitWidth(), stride));
        if (remainder.isNegative())
          remainder += APInt(at.constant.getBitWidth(), stride);
        uint64_t offset = remainder.getZExtValue();
        if (!isPowerOf2_32(width) || width > 8 || width > stride - offset)
          return std::nullopt;
        memory::Memory::Field field{offset, width, access->isPointerTy()};
        bool present = false;
        for (const auto &old : result.fields) {
          if (old.offset == field.offset && old.bytes == field.bytes && old.pointer == field.pointer) {
            present = true;
            break;
          }
          if (old.offset < offset + width && offset < old.offset + old.bytes)
            return std::nullopt;
        }
        if (!present)
          result.fields.push_back(field);
      }
    }
    if (result.fields.empty() || (result.fields.size() == 1 && result.fields[0].bytes == stride))
      return std::nullopt;
    // Initialisers and copies can carry pointer provenance even if a field
    // is only read as an integer in this module.
    bool supported = true;
    SmallVector<std::pair<Type *, uint64_t>, 8> typeWork{{type, 0}};
    while (!typeWork.empty()) {
      auto [ty, at] = typeWork.pop_back_val();
      if (ty->isPointerTy()) {
        supported &= ty->getPointerAddressSpace() == 0;
        uint64_t n = dl.getTypeStoreSize(ty).getFixedValue();
        for (auto &field : result.fields)
          field.pointer |= at < field.offset + field.bytes && field.offset < at + n;
      } else if (auto *s = dyn_cast<StructType>(ty)) {
        const StructLayout *layout = dl.getStructLayout(s);
        for (unsigned i = 0; i < s->getNumElements(); ++i)
          typeWork.push_back({s->getElementType(i), at + layout->getElementOffset(i)});
      } else if (auto *a = dyn_cast<ArrayType>(ty)) {
        uint64_t step = dl.getTypeAllocSize(a->getElementType()).getFixedValue();
        if (step)
          for (uint64_t i = 0; i < a->getNumElements(); ++i)
            typeWork.push_back({a->getElementType(), at + i * step});
      } else if (auto *vec = dyn_cast<FixedVectorType>(ty)) {
        uint64_t step = dl.getTypeStoreSize(vec->getElementType()).getFixedValue();
        for (unsigned i = 0; i < vec->getNumElements(); ++i)
          typeWork.push_back({vec->getElementType(), at + i * step});
      }
    }
    if (!supported)
      return std::nullopt;
    // Wrapped non-power-of-two strides can reach another column, so any
    // column that a pointer access can reach must retain byte provenance.
    bool wrappedPointers = !isPowerOf2_64(stride) &&
        any_of(result.fields, [](const auto &field) { return field.pointer; });
    for (auto &field : result.fields)
      field.pointer |= copiedPointers || wrappedPointers;
    return result;
  }

  void ownObject(memory::State &st, const Value *v, Term p, const DataLayout &dl) {
    if (threads) return; // Shared event locations stay in source object/offset space.
    if (unsigned bits = ownsArrays(v, dl)) {
      mem.own(st, p, bits);
      // An arbitrary header pointer can name even an unexposed array
      // at any byte offset. Keep the source storage intact for those
      // indirect reads and writes throughout the inductive step.
      if (opts.induction || mem.exposeReusedStack)
        return;
      if (const FieldLayout *fields = fieldLayout(v, dl))
        mem.ownFields(st, p, fields->stride, fields->fields);
    }
  }

  FunctionInfo &info(Function &f) {
    if (proofInfo && proofFunction == &f)
      return *proofInfo;
    std::unique_ptr<FunctionInfo> &fi = statics.infos[&f];
    if (!fi)
      fi = std::make_unique<FunctionInfo>(f);
    return *fi;
  }

  // Resolve the property semantics of a direct call once for both
  // execution and effect analysis. Some targets override a definition,
  // while ordinary assertion builtins only apply to declarations.
  enum class CheckCall { Ordinary, Target, Label, Predicate, Report };
  static CheckCall checkCall(Property property, const Function &f, unsigned args) {
    StringRef name = ir::libraryName(f);
    if (property == Property::UnreachCall && name == "reach_error")
      return CheckCall::Target;
    if (name == "__vereda_error_label")
      return CheckCall::Label;
    if (f.isDeclaration()) {
      if (ir::reportsError(name, args))
        return CheckCall::Report;
      if (name == "__VERIFIER_assert" || (name == "assert" && args == 1))
        return CheckCall::Predicate;
    }
    return CheckCall::Ordinary;
  }

  analysis::Loops &loopsFor(FunctionInfo &fi, Function &f) {
    if (!fi.loops) {
      bool assertions = opts.assertions && counts(false);
      auto effect = [property = opts.property, assertions](const Function &f, unsigned args) {
        using Call = analysis::Counted::Call;
        switch (checkCall(property, f, args)) {
        case CheckCall::Target: return Call::Violation;
        case CheckCall::Label:
          return property == Property::UnreachCall || assertions ? Call::Violation : Call::Ordinary;
        case CheckCall::Report: return assertions ? Call::Violation : Call::Ordinary;
        case CheckCall::Predicate: return assertions ? Call::Predicate : Call::Ordinary;
        case CheckCall::Ordinary: return Call::Ordinary;
        }
        llvm_unreachable("unknown check disposition");
      };
      fi.ownedLoops = std::make_unique<analysis::Loops>(
          f, fi.dt, fi.li, statics.tlii,
          analysis::Counted{assertions, counts(true), counts(false), effect, accessChecked()},
          threads);
      fi.loops = fi.ownedLoops.get();
    }
    return *fi.loops;
  }

  // Walks f's body from a call guarded by guard with memory st. Returns the
  // frame's return arrivals.
  Frame function(Function &f, Term guard, const memory::State &st) {
    if (t.isFalse(guard))
      return Frame();
    Frame frame;
    frame.traceInvocation = trace.nextInvocation();
    frame.arrivals[&f.getEntryBlock()].push_back({guard, {}, st, enc.facts});
    size_t baseDepth = callStack.size();
    stack.push_back(&f);
    region(frame, info(f), nullptr);
    drive(frame, nullptr, baseDepth);
    stack.pop_back();
    return frame;
  }

  // Walks the blocks of loop l, or of the whole function when l is null, in
  // reverse post-order with each inner loop collapsed to its header.
  // With after, finish the region following an already-walked inner loop.
  void region(Frame &frame, FunctionInfo &fi, Loop *l, BasicBlock *after = nullptr) {
    auto cutAtBody = [&](BasicBlock *body) {
      auto cut = frame.cutAfterTests.find(l);
      if (cut == frame.cutAfterTests.end() || body != cut->second.first)
        return false;
      bool ownsCheckpoint = cut->second.second;
      frame.cutAfterTests.erase(cut);
      frame.iteration.erase(l);
      bool finished = true;
      auto in = frame.arrivals.find(body);
      if (in != frame.arrivals.end()) {
        Term reached = anyGuard(in->second);
        if (!t.isFalse(reached)) {
          finished = false;
          // The next iteration is unconditional relative to the header.
          // This only schedules base work. Keep the full unwind obligation.
          if (ownsCheckpoint)
            stopped->foldedContinuation = reached == stopped->guard;
          unwound(Unwound::Loop, fi.loopNumber.lookup(l), loopLocation(l), reached, l);
          boundUnwinding(fi, l);
        }
        frame.arrivals.erase(in);
      }
      if (finished && opts.finishedLoops && pathCuts == frame.unrolled.lookup(l).cutsAtEntry)
        opts.finishedLoops->insert(l->getHeader());
      // A header that exits leaves no truncated prefix to resume. Keep
      // its live effects, but let later loops save their own checkpoint.
      // An earlier/outer stop belongs to somebody else and must remain;
      // a callee cut during this header still needs this prefix too. Any
      // open unwind claim conservatively keeps it without another query.
      // Retiring the encoder checkpoint rebases active recursive marks
      // while preserving the undo history needed by their callers.
      if (ownsCheckpoint && enc.canDiscardCheckpoint() &&
          none_of(checks, [&](const checks::Check &check) {
            return check.isUnwinding() && !t.isFalse(check.violated);
          })) {
        util::info() << "Retiring completed loop checkpoint\n";
        enc.discardCheckpoint();
        stopped.reset();
      }
      return true;
    };
    auto it = fi.regionBlocks.find(l);
    if (it == fi.regionBlocks.end())
      return;
    size_t first = 0;
    if (after) {
      auto at = fi.regionIndex.find({l, after});
      if (at == fi.regionIndex.end())
        return;
      first = at->second + 1;
    }
    for (BasicBlock *bb : drop_begin(it->second, first)) {
      if (l && cutAtBody(bb))
        return;
      Loop *inner = fi.li.getLoopFor(bb);
      if (inner == l)
        block(frame, *bb);
      else
        loop(frame, fi, inner);
      if (pendingCall || (stopped && stopped->immediate))
        return;
    }
  }

  // Whether no path leaves l and no iteration can fail a check: each edge
  // out of it is a branch on a constant that never takes it, it calls
  // nothing but intrinsics that neither write nor read memory, and each of
  // its loads, stores and atomics hits a whole in-bounds slice of a global
  // or of a local of this activation at a constant offset (the walker's own
  // access checks have no edge out of the loop, ESBMC's #7964), with no
  // uninitialised read under --ub-uninit-check and no alloca. Nothing after
  // l is reached, so ending the paths into it is then sound whatever it
  // stores (#373). ESBMC turns only `while (1);` into assume(0).
  bool endless(FunctionInfo &fi, const Loop *l) {
    const DataLayout &dl = l->getHeader()->getModule()->getDataLayout();
    // Prove accesses structurally, for all iterations, rather than from
    // the current encoder state. Cyclic phis and variable offsets remain
    // ordinary loops. Each arm of a select/phi must independently be safe.
    SmallPtrSet<const Value *, 16> visiting;
    auto safeAccess = [&](auto &&self, const Value *p, APInt offset,
                          uint64_t bytes, bool write) -> bool {
      if (!visiting.insert(p).second)
        return false;
      bool safe = [&]() {
        if (auto *g = dyn_cast<GEPOperator>(p)) {
          APInt delta(dl.getIndexTypeSizeInBits(g->getType()), 0);
          if (!g->accumulateConstantOffset(dl, delta))
            return false;
          bool overflow;
          APInt sum = offset.sadd_ov(delta.sextOrTrunc(128), overflow);
          return !overflow && self(self, g->getPointerOperand(), sum, bytes, write);
        }
        if (auto *s = dyn_cast<SelectInst>(p))
          return self(self, s->getTrueValue(), offset, bytes, write) &&
                 self(self, s->getFalseValue(), offset, bytes, write);
        if (auto *phi = dyn_cast<PHINode>(p))
          return all_of(phi->incoming_values(), [&](const Value *v) {
            return self(self, v, offset, bytes, write);
          });
        if (auto *op = dyn_cast<Operator>(p);
            op && op->getOpcode() == Instruction::BitCast)
          return self(self, op->getOperand(0), offset, bytes, write);
        std::optional<TypeSize> size;
        if (auto *g = dyn_cast<GlobalVariable>(p)) {
          if (!g->hasInitializer() || (write && g->isConstant()))
            return false;
          size = dl.getTypeAllocSize(g->getValueType());
        } else if (auto *a = dyn_cast<AllocaInst>(p)) {
          // Locals from this activation only, with no tracked lifetime
          // end that could have invalidated them before entering the loop.
          if (a->getFunction() != l->getHeader()->getParent() || l->contains(a))
            return false;
          if (mortal(*a))
            for (const Instruction &inst : instructions(a->getFunction()))
              if (auto *ii = dyn_cast<IntrinsicInst>(&inst);
                  ii && ii->getIntrinsicID() == Intrinsic::lifetime_end)
                return false;
          size = a->getAllocationSize(dl);
        }
        if (!size || size->isScalable() || offset.isNegative())
          return false;
        uint64_t extent = size->getFixedValue();
        return bytes <= extent && offset.ule(APInt(128, extent - bytes));
      }();
      visiting.erase(p);
      return safe;
    };
    auto [it, inserted] = fi.endlessLoop.try_emplace(l, true);
    if (!inserted)
      return it->second;
    for (BasicBlock *bb : l->blocks()) {
      auto *br = dyn_cast<CondBrInst>(bb->getTerminator());
      auto *c = br ? dyn_cast<ConstantInt>(br->getCondition()) : nullptr;
      for (BasicBlock *succ : successors(bb))
        if (!l->contains(succ) && (!c || br->getSuccessor(c->isZero()) == succ))
          return it->second = false;
      for (Instruction &i : *bb) {
        if (isa<CallBase>(i) &&
            (!isa<IntrinsicInst>(i) || i.mayHaveSideEffects() || i.mayReadFromMemory()))
          return it->second = false;
        Value *pointer = nullptr;
        Type *type = nullptr;
        bool write = false, read = false;
        if (auto *load = dyn_cast<LoadInst>(&i)) {
          pointer = load->getPointerOperand();
          type = load->getType();
          read = true;
        } else if (auto *store = dyn_cast<StoreInst>(&i)) {
          pointer = store->getPointerOperand();
          type = store->getValueOperand()->getType();
          write = true;
        } else if (auto *rmw = dyn_cast<AtomicRMWInst>(&i)) {
          pointer = rmw->getPointerOperand();
          type = rmw->getType();
          read = write = true;
        } else if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&i)) {
          pointer = cx->getPointerOperand();
          type = cx->getNewValOperand()->getType();
          read = write = true;
        } else if (isa<AllocaInst>(&i)) {
          // Allocation-size checks, and a fresh object on every visit.
          return it->second = false;
        }
        if (pointer && ((read && opts.uninitCheck) ||
                        !safeAccess(safeAccess, pointer, APInt(128, 0),
                                    dl.getTypeStoreSize(type).getFixedValue(), write)))
          return it->second = false;
      }
    }
    return true;
  }

  // Small exact counts can skip feasibility queries without --unwind
  // or use the shared extra iterations during incremental base walks.
  static constexpr uint64_t SmallConstantLoop = 64;
  static constexpr uint64_t MaxBoundedInsts = 16384;

  // Constant max backedge-taken count of l when l (and any nested subloops)
  // stay within the bounded-unroll trip and instruction budgets, else 0.
  uint64_t boundedBackedges(FunctionInfo &fi, Loop *root, unsigned maxTrips,
                            uint64_t &workOut) {
    if (!maxTrips)
      return 0;
    if (auto it = boundedLoop.find({root, maxTrips}); it != boundedLoop.end()) {
      if (it->second.first)
        workOut = it->second.second;
      return it->second.first;
    }
    auto &se = loopsFor(fi, *root->getHeader()->getParent()).scev();
    SmallVector<std::pair<Loop *, bool>, 8> work{{root, false}};
    while (!work.empty()) {
      auto [l, ready] = work.pop_back_val();
      if (boundedLoop.contains({l, maxTrips}))
        continue;
      if (!ready) {
        work.push_back({l, true});
        for (Loop *sub : l->getSubLoops())
          if (!boundedLoop.contains({sub, maxTrips}))
            work.push_back({sub, false});
        continue;
      }
      auto cache = [&](uint64_t be, uint64_t w) { boundedLoop[{l, maxTrips}] = {be, w}; };
      auto *n = dyn_cast<SCEVConstant>(se.getConstantMaxBackedgeTakenCount(l));
      if (!n || n->getAPInt().isZero() || n->getAPInt().ugt(maxTrips)) {
        cache(0, 0);
        continue;
      }
      uint64_t be = n->getAPInt().getZExtValue();
      uint64_t trips = be + 1;
      uint64_t insts = 0;
      bool hasCall = false;
      for (BasicBlock *bb : l->blocks()) {
        if (fi.loops && fi.li.getLoopFor(bb) != l)
          continue;
        for (Instruction &inst : *bb) {
          ++insts;
          if (auto *c = dyn_cast<CallBase>(&inst)) {
            Function *callee = ir::calledFunction(*c);
            if (callee && !callee->isDeclaration()) {
              hasCall = true; // avoid multiplying through callee loops
              break;
            }
          }
        }
        if (hasCall)
          break;
      }
      if (hasCall) {
        cache(0, 0);
        continue;
      }
      uint64_t bodyWork = insts;
      bool ok = true;
      for (Loop *sub : l->getSubLoops()) {
        auto [subBe, subWork] = boundedLoop.lookup({sub, maxTrips});
        // maxTrips bounds each loop. The instruction estimate below
        // already multiplies the full child cost by the parent trips.
        if (!subBe) {
          ok = false;
          break;
        }
        bodyWork += subWork;
      }
      if (!ok || trips * bodyWork > MaxBoundedInsts)
        cache(0, 0);
      else
        cache(be, trips * bodyWork);
    }
    auto [be, totalWork] = boundedLoop.lookup({root, maxTrips});
    if (be)
      workOut = totalWork;
    return be;
  }

  // Keep the SCEV maximum on either form of the loop cut, so incremental
  // scheduling can grow exponentially rather than trying every bound.
  void boundUnwinding(FunctionInfo &fi, Loop *l) {
    if (auto c = claims.find({l, nullptr}); c != claims.end())
      if (auto *n = dyn_cast<SCEVConstant>(
              loopsFor(fi, *l->getHeader()->getParent()).scev().getConstantMaxBackedgeTakenCount(l)))
        checks[c->second].unwindsAt = n->getAPInt().getLimitedValue(UINT_MAX - 1) + 1;
  }

  // Extend an exiting header through a linear chain of further exiting
  // tests. Unconditional blocks between tests are included only when another
  // exiting test follows them. Stop before cycles, inner loops, branches
  // with two in-loop successors, different exits or exits into unreachable.
  // No back edge or continuation is executed at the bound. Pure tests retain
  // their existing solver-query schedule.
  static BasicBlock *testedBody(Loop *l) {
    BasicBlock *bb = l->getHeader(), *frontier = nullptr, *exit = nullptr;
    SmallPtrSet<BasicBlock *, 8> seen;
    bool effects = false, frontierEffects = false;
    while (seen.insert(bb).second) {
      if (any_of(l->getSubLoops(), [&](Loop *sub) { return sub->contains(bb); }))
        break;
      Instruction *br = bb->getTerminator();
      if (!isa<UncondBrInst, CondBrInst>(br))
        break;
      bool conditional = isa<CondBrInst>(br);
      bool exiting = conditional &&
                     l->contains(br->getSuccessor(0)) != l->contains(br->getSuccessor(1));
      // Extend only tests sharing the header's exit block. A distinct exit
      // can start a body check, break or allocation-failure loop. Crossing
      // it would execute body effects and checks before the cut.
      if (exiting) {
        BasicBlock *outside = br->getSuccessor(l->contains(br->getSuccessor(0)));
        if (exit && (outside != exit || isa<UnreachableInst>(outside->getTerminator())))
          break;
        exit = outside;
      }
      if ((!exiting && conditional) || (!frontier && !exiting))
        break;
      BasicBlock *next = br->getSuccessor(exiting && !l->contains(br->getSuccessor(0)) ? 1 : 0);
      if (!l->contains(next) || seen.contains(next))
        break;
      for (Instruction &inst : *bb) {
        if (isa<PHINode>(inst) || inst.isTerminator())
          continue;
        if (auto *call = dyn_cast<CallBase>(&inst)) {
          Function *callee = ir::calledFunction(*call);
          if (marksOnly(call) || isa<DbgInfoIntrinsic>(call) ||
              (callee && callee->getName().starts_with("__vereda_check_")) ||
              (callee && (callee->getIntrinsicID() == Intrinsic::assume ||
                          callee->getIntrinsicID() == Intrinsic::prefetch)))
            continue;
        }
        effects |= inst.mayHaveSideEffects();
        for (User *u : inst.users())
          if (auto *phi = dyn_cast<PHINode>(u); phi && l->contains(phi->getParent()))
            effects = true;
      }
      if (exiting) {
        frontier = next;
        frontierEffects = effects;
      }
      bb = next;
    }
    return frontierEffects ? frontier : nullptr;
  }

  // Audit the entire reachable prefix from the entry, including every caller.
  // Each top-level header keeps its own snapshots across completed child
  // iterations. Nested leaves compare visits only within one activation.
  bool recurrentRegisters(Loop *l) {
    if (summary || iterating || transitions || opts.induction || stack.empty() ||
        (!stack.front()->hasFnAttribute("vereda.recurrent.registers") &&
         !(opts.checkedLassoCandidates &&
           stack.front()->hasFnAttribute("vereda.recurrent.checked"))) ||
        !stack.front()->arg_empty() || (l->getParentLoop() && !l->getSubLoops().empty())) {
      if (opts.checkedLassoIncomplete)
        *opts.checkedLassoIncomplete = true;
      return false;
    }
    if (!recurrentAudit) {
      DenseMap<Function *, bool> audited;
      recurrentAudit = recurrentFunction(*stack.front(), audited) &&
                       ir::recurrentMemory(
                           *stack.front(), audited, true, recurrentPlan,
                           stack.front()->hasFnAttribute("vereda.recurrent.registers"));
      if (!*recurrentAudit)
        ir::reportRecurrentRefusal("prepared program");
      else
        recurrentDeciding = ir::recurrentDeciding(audited, recurrentPlan);
    }
    if (!*recurrentAudit && opts.checkedLassoIncomplete)
      *opts.checkedLassoIncomplete = true;
    return *recurrentAudit;
  }
  std::optional<bool> recurrentAudit;
  ir::RecurrentMemory recurrentPlan;
  DenseSet<const Value *> recurrentDeciding;

  // All reachable functions must have exact integer operations, closed
  // memory and no recursion (audited[g] is false while g is being audited).
  // Other loops may occur in the prefix or in calls: only paths returning to
  // the candidate header participate in its repeated-state claim.
  bool recurrentFunction(Function &f, DenseMap<Function *, bool> &audited) {
    auto [it, fresh] = audited.try_emplace(&f, false);
    if (!fresh)
      return it->second || ir::recurrentRefuse("recursion");
    for (Argument &a : f.args())
      if (!a.getType()->isIntegerTy() && !a.getType()->isPointerTy())
        return ir::recurrentRefuse("parameter type or attribute", &f.getEntryBlock().front());
    // Preparation can leave blocks containing bare unreachable or poison
    // that are disconnected, or behind a branch on a constant: the input
    // audit admitted only total operations, so a pass folds a condition to a
    // constant only when it has that value in every run. Such blocks cannot
    // occur in a header-to-header execution. Audit the entry-reachable CFG
    // that the walk uses, with both successors of every other conditional
    // branch; do not infer reachability from UB.
    SmallPtrSet<BasicBlock *, 32> reachable;
    SmallVector<BasicBlock *, 32> todo{&f.getEntryBlock()};
    while (!todo.empty()) {
      BasicBlock *bb = todo.pop_back_val();
      if (!reachable.insert(bb).second)
        continue;
      auto *br = dyn_cast<CondBrInst>(bb->getTerminator());
      if (auto *taken = br ? dyn_cast<ConstantInt>(br->getCondition()) : nullptr)
        todo.push_back(br->getSuccessor(taken->isZero()));
      else
        append_range(todo, successors(bb));
    }
    // Folding a proven-safe operation can rebuild its result pair with
    // insertvalue. Only the overwritten field may be poison or undef.
    auto rebuiltPair = [](Value *v) {
      auto *insert = dyn_cast<InsertValueInst>(v);
      if (!insert || insert->getNumIndices() != 1)
        return false;
      auto *ty = dyn_cast<StructType>(insert->getType());
      auto *base = dyn_cast<Constant>(insert->getAggregateOperand());
      Value *field = insert->getInsertedValueOperand();
      if (!ty || ty->getNumElements() != 2 || !base || !field->getType()->isIntegerTy() ||
          (isa<Constant>(field) && !isa<ConstantInt>(field)))
        return false;
      unsigned other = 1 - *insert->idx_begin();
      return isa_and_nonnull<ConstantInt>(base->getAggregateElement(other));
    };
    auto pair = [&](Value *v) { return ir::recurrentOverflow(v) || rebuiltPair(v); };
    auto overflowResult = [&](Value *v) {
      auto *phi = dyn_cast<PHINode>(v);
      return pair(v) || (phi && all_of(phi->incoming_values(), pair));
    };
    for (Instruction &inst : instructions(f)) {
      if (!reachable.contains(inst.getParent()))
        continue;
      // Induction starts with arbitrary storage. The reachable prefix's
      // pointer assignments do not bound what a havoced slot can contain.
      if (opts.induction && inst.getType()->isPointerTy() &&
          !isa<AllocaInst, GetElementPtrInst>(inst))
        return ir::recurrentRefuse("pointer value under induction", &inst);
      auto ends = [&](Instruction *i) {
        auto *c = dyn_cast_or_null<CallInst>(i);
        Function *callee = c ? ir::calledFunction(*c) : nullptr;
        return callee && !c->hasOperandBundles() &&
               (ir::recurrentEnd(*callee, c->arg_size()) ||
                (opts.property == Property::UnreachCall && callee->isDeclaration() &&
                 callee->getName() == "reach_error")) &&
               !(opts.multiProperty && isAssertFail(callee->getName(), c->arg_size()));
      };
      if (ends(&inst) || (isa<UnreachableInst>(inst) && ends(inst.getPrevNode())))
        continue;
      if (rebuiltPair(&inst))
        continue;
      // A pass that moves a phi (FixIrreducible) gives it poison on the edges
      // that do not lead to its uses. An integer phi may take any value
      // there, and the walk gives it a fresh one each time: every run walked
      // is a run of the program. No other operation may read poison.
      auto *phi = dyn_cast<PHINode>(&inst);
      for (Use &u : inst.operands())
        if (Value *v = u.get();
            phi && (!reachable.contains(phi->getIncomingBlock(u)) ||
                    (isa<UndefValue>(v) && phi->getType()->isIntegerTy())))
          continue;
        else if (isa<UndefValue, PoisonValue>(v) ||
            (isa<Constant>(v) && !isa<ConstantInt, Function>(v) &&
             !isa<GlobalVariable, GEPOperator, ConstantPointerNull>(v)))
          return ir::recurrentRefuse(isa<UndefValue>(v) ? "undef or poison operand"
                                                        : "constant that is no integer or address",
                                     &inst);
      if (!inst.getType()->isVoidTy() && !inst.getType()->isIntegerTy() &&
          !inst.getType()->isPointerTy() && !overflowResult(&inst))
        return ir::recurrentRefuse("value that is no integer or pointer", &inst);
      switch (inst.getOpcode()) {
      case Instruction::Alloca:
      case Instruction::Load:
      case Instruction::Store:
      case Instruction::GetElementPtr:
      case Instruction::ICmp:
        break; // Checked together by recurrentMemory.
      case Instruction::ExtractValue:
        if (!overflowResult(cast<ExtractValueInst>(inst).getAggregateOperand()))
          return ir::recurrentRefuse("aggregate value", &inst);
        break;
      case Instruction::Call: {
        auto &c = cast<CallInst>(inst);
        if (ir::recurrentOverflow(&c) || ir::recurrentAllocation(c) ||
            ir::recurrentArrayCall(c, true))
          break;
        Function *callee = ir::calledFunction(c);
        if (!callee || c.hasOperandBundles())
          return ir::recurrentRefuse("indirect call", &inst);
        StringRef name = callee->getName();
        if (!callee->isDeclaration()) {
          // call() must walk the body as written, not answer for it by name.
          if (c.getFunctionType() != callee->getFunctionType() ||
              name.starts_with("_R") || name.starts_with("_ZN") || name.starts_with("__vereda_") ||
              name.starts_with("__ubsan_") ||
              ir::stringOperation(name) != ir::StringOperation::None)
            return ir::recurrentRefuse("call answered by name or with another type", &inst);
          if (!recurrentFunction(*callee, audited))
            return false;
          break;
        }
        if (!ir::recurrentBuiltin(c, *callee))
          return ir::recurrentRefuse("external call", &inst);
        break;
      }
      default:
        if (!ir::recurrentOpcode(inst))
          return ir::recurrentRefuse("operation", &inst);
      }
    }
    return audited[&f] = true;
  }

  // This deliberately small domain admits only a single scalar path. Every
  // operation is total at its original bit width; no overflow premise is
  // borrowed from the termination ranking proof.
  DenseSet<const Loop *> recurrentSetsTried;
  void recurrentSet(Loop *loop, Term reached, ArrayRef<Term> phis) {
    if (!recurrentSetsTried.insert(loop).second || !loop->getSubLoops().empty())
      return;
    auto bindings = enc.markBindings();
    auto facts = std::exchange(enc.facts, {});
    llvm::scope_exit restore([&] {
      enc.restoreBindings(bindings);
      enc.facts = std::move(facts);
    });
    DenseMap<Value *, Term> env, roots;
    SmallVector<Term, 4> predicates;
    SmallVector<std::pair<Term, Term>, 4> equalities;
    SmallVector<APInt, 4> constants;
    SmallVector<Value *> variables;
    SmallVector<Term> actual;
    unsigned index = 0;
    auto root = [&](Value *v, Term value) {
      Term x = enc.fresh(v->getType(), "recurrent.set");
      env[v] = roots[v] = x;
      enc.bind(v, x);
      variables.push_back(v);
      actual.push_back(value);
      return x;
    };
    for (auto &phi : loop->getHeader()->phis()) {
      if (!phi.getType()->isIntegerTy() || phi.getType()->isIntegerTy(1))
        return;
      root(&phi, phis[index++]);
    }
    std::function<Term(Value *)> get = [&](Value *v) -> Term {
      if (auto *c = dyn_cast<ConstantInt>(v))
        return c->getType()->isIntegerTy(1) ? t.boolean(!c->isZero()) : t.bv(c->getValue());
      if (auto it = env.find(v); it != env.end())
        return it->second;
      if (!v->getType()->isIntegerTy() || !loop->isLoopInvariant(v))
        return {};
      Term value = enc.bound(v);
      if (!value)
        return {};
      return root(v, value);
    };
    auto encodeScalar = [&](Instruction &i) -> bool {
      if (auto *call = dyn_cast<CallInst>(&i)) {
        Function *fn = ir::calledFunction(*call);
        if (!fn || !fn->isDeclaration() || !call->arg_empty() ||
            !fn->getName().starts_with("__VERIFIER_nondet_") ||
            !call->getType()->isIntegerTy() || call->getType() != fn->getReturnType() ||
            !fn->arg_empty() ||
            call->getCallingConv() != CallingConv::C || fn->getCallingConv() != CallingConv::C ||
            call->hasPoisonGeneratingAnnotations() || call->hasOperandBundles() ||
            call->doesNotReturn() || fn->doesNotReturn())
          return false;
        // A fresh frozen parameter describes a constant input strategy. The
        // reachability query chooses its value; closure holds for every value
        // admitted by the candidate. This is never a program-defined function.
        root(call, enc.fresh(call->getType(), "recurrent.input"));
        return true;
      }
      if (!i.getType()->isIntegerTy() || i.hasPoisonGeneratingFlags())
        return false;
      switch (i.getOpcode()) {
      case Instruction::Add:
      case Instruction::Sub:
      case Instruction::Mul:
      case Instruction::And:
      case Instruction::Or:
      case Instruction::Xor:
      case Instruction::ICmp:
      case Instruction::Select:
      case Instruction::Trunc:
      case Instruction::ZExt:
      case Instruction::SExt:
        break;
      default:
        return false;
      }
      for (Value *v : i.operands()) {
        if (auto *c = dyn_cast<ConstantInt>(v);
            c && !c->getType()->isIntegerTy(1) && constants.size() < 16 &&
            !any_of(constants, [&](const APInt &old) {
              return old.getBitWidth() == c->getBitWidth() && old == c->getValue();
            }))
          constants.push_back(c->getValue());
        if (!get(v))
          return false;
      }
      // Use exactly the ordinary walk's instruction semantics, with fresh
      // roots and no path facts. Only total scalar operations reach here.
      enc.encode(i);
      env[&i] = enc.bound(&i);
      if (auto *cmp = dyn_cast<ICmpInst>(&i)) {
        predicates.push_back(env[&i]);
        if (cmp->isEquality() && get(cmp->getOperand(0)).isBV())
          equalities.emplace_back(get(cmp->getOperand(0)), get(cmp->getOperand(1)));
      }

      return true;
    };
    Term path = t.boolean(true);
    BasicBlock *bb = loop->getHeader(), *latch = nullptr, *previous = nullptr;
    SmallPtrSet<BasicBlock *, 8> visited;
    while (visited.insert(bb).second) {
      for (Instruction &i : *bb) {
        if (isa<PHINode>(i)) {
          if (!env.count(&i)) {
            auto &phi = cast<PHINode>(i);
            if (!previous || phi.getBasicBlockIndex(previous) < 0)
              return;
            Term value = get(phi.getIncomingValueForBlock(previous));
            if (!value)
              return;
            env[&i] = value;
            enc.bind(&i, value);
          }
          continue;
        }
        if (i.isTerminator())
          break;
        if (!encodeScalar(i))
          return;
      }
      BasicBlock *next;
      if (auto *br = dyn_cast<UncondBrInst>(bb->getTerminator()))
        next = br->getSuccessor(0);
      else if (auto *br = dyn_cast<CondBrInst>(bb->getTerminator())) {
        bool a = loop->contains(br->getSuccessor(0));
        bool b = loop->contains(br->getSuccessor(1));
        Term condition = get(br->getCondition());
        if (!condition)
          return;
        if (t.isTrue(condition) || t.isFalse(condition)) {
          next = br->getSuccessor(t.isFalse(condition));
          if (!loop->contains(next))
            return;
        } else if (a && b) {
          // Encode both total scalar arms and merge their simultaneous phis.
          // Untaken expressions have no side effects or poison.
          BasicBlock *left = br->getSuccessor(0), *right = br->getSuccessor(1);
          if (left == right || left == loop->getHeader() || right == loop->getHeader() ||
              visited.contains(left) || visited.contains(right))
            return;
          auto armTarget = [](BasicBlock *block) -> BasicBlock * {
            auto *jump = dyn_cast<UncondBrInst>(block->getTerminator());
            return jump ? jump->getSuccessor(0) : nullptr;
          };
          BasicBlock *join = nullptr, *predLeft = bb, *predRight = bb;
          if (armTarget(left) == right) {
            join = right;
            predLeft = left;
          } else if (armTarget(right) == left) {
            join = left;
            predRight = right;
          } else if (armTarget(left) && armTarget(left) == armTarget(right)) {
            join = armTarget(left);
            predLeft = left;
            predRight = right;
          }
          if (!join || join == loop->getHeader() || !loop->contains(join) || visited.contains(join))
            return;
          auto encodeArm = [&](BasicBlock *arm) {
            if (arm == join)
              return true;
            if (visited.contains(arm) || !arm->phis().empty())
              return false;
            for (Instruction &inst : *arm)
              if (!inst.isTerminator() && !encodeScalar(inst))
                return false;
            visited.insert(arm);
            return true;
          };
          if (!encodeArm(left) || !encodeArm(right))
            return;
          SmallVector<std::pair<PHINode *, Term>> selected;
          for (auto &phi : join->phis()) {
            if (!phi.getType()->isIntegerTy())
              return;
            Term x = get(phi.getIncomingValueForBlock(predLeft));
            Term y = get(phi.getIncomingValueForBlock(predRight));
            if (!x || !y)
              return;
            selected.push_back({&phi, t.ite(condition, x, y)});
          }
          for (auto [phi, value] : selected) {
            env[phi] = value;
            enc.bind(phi, value);
          }
          next = join;
        } else {
          if (!a && !b)
            return;
          path = t.land(path, a ? condition : t.lnot(condition));
          next = br->getSuccessor(a ? 0 : 1);
        }
      } else
        return;
      if (next == loop->getHeader()) {
        latch = bb;
        break;
      }
      if (!loop->contains(next))
        return;
      previous = bb;
      bb = next;
    }
    if (!latch)
      return;
    for (auto &phi : loop->getHeader()->phis())
      if (!get(phi.getIncomingValueForBlock(latch)))
        return;
    if (variables.size() > 16)
      return;
    SmallVector<Term> before, after;
    for (Value *v : variables) {
      before.push_back(roots.lookup(v));
      auto *phi = dyn_cast<PHINode>(v);
      Term value = phi && phi->getParent() == loop->getHeader()
                       ? get(phi->getIncomingValueForBlock(latch)) : roots.lookup(v);
      if (!value)
        return;
      after.push_back(value);
    }
    // Rebuild once with all roots mapped simultaneously. In particular, two
    // phis may exchange values without either replacement being substituted.
    auto replace = [&](Term formula, ArrayRef<Term> values) {
      DenseMap<const void *, Term> mapped;
      for (unsigned j = 0; j < before.size(); ++j)
        mapped[before[j].id()] = values[j];
      return t.copyScalar(formula, t, mapped);
    };
    SmallVector<Term> candidates{path};
    for (unsigned a = 0; a < before.size(); ++a)
      for (unsigned b = a+1; b < before.size(); ++b)
        if (before[a].isBV() && before[b].isBV())
          candidates.push_back(t.land(path, t.lnot(t.eq(t.extract(before[a],0,0),
                                                       t.extract(before[b],0,0)))));
    for (Term value : before) {
      if (!value.isBV())
        continue;
      for (unsigned bits = 1; bits <= std::min(5u, value.width()); ++bits) {
        Term zero = t.eq(t.extract(value,bits-1,0), t.bv(0,bits));
        candidates.push_back(t.land(path, zero));
        candidates.push_back(t.land(path, t.lnot(zero)));
      }
    }
    // A reset counter remains below its reset threshold, while the target
    // can lie above it. These are proposals; closure still checks every bit.
    for (const APInt &constant : constants) {
      if (constant.isZero())
        continue;
      for (unsigned a = 0; a < before.size(); ++a)
        for (unsigned b = 0; b < before.size(); ++b)
          if (a != b && before[a].isBV() && before[b].isBV() &&
              before[a].width() == constant.getBitWidth() &&
              before[b].width() == constant.getBitWidth()) {
            Term bound = t.bv(constant);
            candidates.push_back(t.land(path, t.land(t.ult(before[a], bound),
                                                    t.ule(bound, before[b]))));
            candidates.push_back(t.land(path, t.land(t.ule(before[a], bound),
                                                    t.ult(bound, before[b]))));
          }
    }
    // Preserve the exact signedness and strictness of invariant loop tests,
    // including comparisons canonicalized from n >= 8 into n > 7.
    size_t guarded = candidates.size();
    for (Term predicate : predicates) {
      Term next = replace(predicate, after);
      if (!next)
        return;
      if (next != predicate)
        predicate = next;
      next = replace(predicate, after);
      if (!next)
        return;
      if (t.isTrue(predicate) || t.isFalse(predicate) || next != predicate)
        continue;
      for (size_t k = 0; k < guarded && candidates.size() + 2 <= 128; ++k) {
        candidates.push_back(t.land(candidates[k], predicate));
        candidates.push_back(t.land(candidates[k], t.lnot(predicate)));
      }
    }
    // A loop-invariant step can select a closed subset of the inputs, e.g.
    // x += step with an even step. These predicates are checked with the
    // candidate, rather than assumed from a few observed iterations.
    size_t initial = candidates.size();
    for (unsigned j = 0; j < before.size(); ++j) {
      if (before[j] != after[j])
        continue;
      if (!before[j].isBV()) {
        for (size_t k = 0; k < initial && candidates.size() + 2 <= 128; ++k) {
          candidates.push_back(t.land(candidates[k], before[j]));
          candidates.push_back(t.land(candidates[k], t.lnot(before[j])));
        }
        continue;
      }
      for (size_t k = 0; k < initial && candidates.size() < 128; ++k) {
        candidates.push_back(t.land(candidates[k], t.eq(t.extract(before[j],0,0), t.bv(0,1))));
        for (const APInt &constant : constants)
          if (constant.getBitWidth() == before[j].width() && candidates.size() + 3 <= 128) {
            candidates.push_back(t.land(candidates[k], t.eq(before[j], t.bv(constant))));
            candidates.push_back(t.land(candidates[k], t.ult(before[j], t.bv(constant))));
            candidates.push_back(t.land(candidates[k], t.ule(t.bv(constant), before[j])));
          }
      }
    }
    // When the distance between two compared values changes by a constant
    // stride, its low countr_zero(stride) bits survive even a wrap. Unequal
    // residues keep the comparison unequal forever. Propose the relation at
    // that width and check closure and reachability as for every other set.
    for (auto [a, b] : equalities) {
      Term nextA = replace(a, after);
      Term nextB = replace(b, after);
      if (!nextA || !nextB)
        continue;
      Term stride = t.sub(t.sub(nextA, a), t.sub(nextB, b));
      const APInt *step = t.constant(stride);
      if (!step || step->isZero() || !step->countr_zero())
        continue;
      unsigned high = step->countr_zero() - 1;
      Term same = t.eq(t.extract(a, high, 0), t.extract(b, high, 0));
      candidates.push_back(t.land(path, t.lnot(same)));
    }
    // Closure contains only fresh scalar roots. Keep it independent of the
    // walk's prefix constraints, search state, and array encoding.
    auto created = solver::create(s.getSolverKind(), true);
    if (!created) {
      consumeError(created.takeError());
      return;
    }
    auto &closureSolver = **created;
    encode::Terms closure(closureSolver);
    DenseMap<const void *, Term> copies;
    for (unsigned j = 0; j < before.size(); ++j) {
      Term x = before[j];
      auto sort = x.isBool() ? closureSolver.mkBoolSort() : closureSolver.mkBVSort(x.width());
      copies[x.id()] = closure.symbol("recurrent.root." + std::to_string(j), sort);
    }
    DenseSet<const void *> triedCandidates;
    DenseMap<const void *, Term> violations;
    auto violation = [&](Term candidate) -> Term {
      if (auto it = violations.find(candidate.id()); it != violations.end())
        return it->second;
      Term next = replace(candidate, after);
      if (!next)
        return {};
      return violations[candidate.id()] = t.land(candidate, t.lnot(next));
    };
    for (unsigned i = 0; i < candidates.size(); ++i) {
      Term candidate = candidates[i];
      if (!triedCandidates.insert(candidate.id()).second)
        continue;
      Term sourceBad = violation(candidate);
      if (!sourceBad)
        continue;
      Term bad = t.copyScalar(sourceBad, closure, copies);
      if (!bad)
        continue;
      auto answer = encode::checked(closureSolver,
          closureSolver.checkSatAssuming({closure.solverTerm(bad)}));
      if (answer == camada::CheckResult::SAT) {
        // Read each root once, then fold the remaining violations at this
        // concrete point. Querying the backend for every compound formula
        // repeats its preprocessing. A true G(s) && !G(F(s)) is a witness
        // against that template, so no closed template can be discarded.
        solver::Model model(closureSolver, closure);
        DenseMap<const void *, Term> point;
        for (Term root : before)
          if (const APInt *value = model.value(copies.lookup(root.id())))
            point[root.id()] = root.isBool() ? closure.boolean(!value->isZero())
                                            : closure.bv(*value);
        for (unsigned j = i + 1; j < candidates.size(); ++j) {
          Term other = candidates[j];
          if (triedCandidates.contains(other.id()))
            continue;
          Term refutation = violation(other);
          if (!refutation)
            continue;
          Term value = t.copyScalar(refutation, closure, point);
          if (value && closure.isTrue(value))
            triedCandidates.insert(other.id());
        }
        continue;
      }
      if (answer != camada::CheckResult::UNSAT)
        continue;
      // Empty templates are vacuously closed. Discard them here too, so they
      // never ask the prefix solver to establish their unreachability.
      Term nonempty = t.copyScalar(candidate, closure, copies);
      if (!nonempty || encode::checked(closureSolver,
              closureSolver.checkSatAssuming({closure.solverTerm(nonempty)})) !=
              camada::CheckResult::SAT)
        continue;
      Term instance = replace(candidate, actual);
      if (!instance)
        return;
      Term reachable = t.land(reached, instance);
      // A closed candidate can be empty or miss this reachable prefix. Only
      // stop after finding a reachable one; later candidates may intersect it.
      if (encode::checked(s, s.checkSatAssuming({t.solverTerm(reachable)})) !=
          camada::CheckResult::SAT)
        continue;
      static const char setClaim = 0;
      claim(checks::Property::NonTermination, loopLocation(loop),
            "reachable closed recurrent set", "", 0, reachable, {loop, &setClaim});
      return;
    }
  }

  void recurrentVisit(Frame &frame, Loop *l, unsigned iteration, ArrayRef<Arrival> arrivals,
                      std::vector<Term> *equalities = nullptr) {
    Term reached = anyGuard(arrivals);
    // A Frame spans all outer iterations. On each fresh entry discard both
    // saved snapshots and diagnostic candidates. Only a backedge within
    // this activation can close a cycle with the same SSA live-ins.
    if (!iteration && l->getParentLoop())
      frame.recurrent.erase(l);
    RecurrentState &state = frame.recurrent[l];
    // A resumed bound replays its cut header. That is the same visit,
    // not a nonempty cycle, and its snapshot and claim already exist.
    if (state.lastVisit == iteration)
      return;
    state.lastVisit = iteration;
    // The last block walked can be an exit or just one incoming edge.
    // Snapshot loads may use only facts common to all header arrivals.
    auto context = mem.getContext();
    auto facts = std::exchange(enc.facts, common(arrivals));
    mem.setContext(reached);
    llvm::scope_exit restore([&] {
      mem.setContext(context);
      enc.facts = std::move(facts);
    });
    SmallVector<Term, 2> phis;
    // Only header phis can change among this activation's register live-ins.
    // Arguments, other SSA live-ins and the suspended continuation are fixed;
    // snapshots stay in this Frame, including across checkpoint resumes.
    unsigned p = 0;
    for (PHINode &phi : l->getHeader()->phis())
      phis.push_back(balancedPhi(arrivals, reached, p++));
    if (!equalities && opts.property == Property::Termination &&
        stack.front()->hasFnAttribute("vereda.recurrent.registers"))
      recurrentSet(l, reached, phis);
    // Replay only depends on what a step can read. Simple-path pruning
    // additionally needs writes visible to a later exit, even if the loop
    // never reads them. There is one byte union for the entire call tree.
    if (!state.planned) {
      DenseSet<std::pair<const Value *, uint64_t>> seen;
      for (const Instruction *access : analysis::headerAccesses(*l)) {
        // Nor does a cycle depend on a read that decides nothing in it.
        if (!equalities && !recurrentDeciding.contains(access))
          continue;
        auto it = recurrentPlan.find(access);
        if (it == recurrentPlan.end()) {
          state.incomplete = true;
          break;
        }
        for (auto [root, begin, end] : it->second) {
          // A direct callee's local storage is private and reinitialized
          // before every read. Suspended callers' storage is persistent.
          auto *local = dyn_cast<Instruction>(root);
          if (local && !is_contained(stack, local->getFunction()))
            continue;
          Term p = local ? enc.bound(root) : enc.value(root);
          // Never compare a truncated footprint. Large symbolic ranges
          // can otherwise turn one visit into millions of byte queries.
          constexpr size_t maxBytes = 4096;
          if (!p || end - begin > maxBytes) {
            state.incomplete = true;
            break;
          }
          Type *ty = isa<StoreInst>(access) ? cast<StoreInst>(access)->getValueOperand()->getType()
                                            : access->getType();
          for (uint64_t i = begin; i < end; ++i)
            if (seen.insert({root, i}).second) {
              if (i == begin && ty->isPointerTy())
                state.slots.push_back(p);
              state.addresses.push_back(mem.advance(p, t.bv(i, mem.pointerBits())));
            }
          if (seen.size() > maxBytes) {
            state.incomplete = true;
            break;
          }
        }
        if (state.incomplete)
          break;
      }
      state.planned = true;
    }
    if (state.incomplete) {
      if (opts.checkedLassoIncomplete)
        *opts.checkedLassoIncomplete = true;
      return;
    }
    memory::State snapshot = merged(arrivals, reached);
    SmallVector<Term, 8> bytes;
    Type *byte = Type::getInt8Ty(l->getHeader()->getContext());
    for (Term p : state.slots)
      bytes.push_back(mem.load(snapshot, p, PointerType::getUnqual(byte->getContext())));
    for (Term address : state.addresses) {
      bytes.push_back(mem.load(snapshot, address, byte));
      if (opts.uninitCheck)
        bytes.push_back(mem.initBytes(snapshot, address, 1)[0]);
    }
    uint64_t fixed = 0, values = 0;
    bool constant = true;
    auto part = [&](Term x) {
      const APInt *c = t.constant(x);
      constant &= c != nullptr;
      fixed = hash_combine(fixed, c != nullptr);
      if (c)
        values = hash_combine(values, *c);
    };
    for_each(phis, part);
    for_each(bytes, part);
    auto *found = state.visits.find({fixed, values});
    std::shared_ptr<const RecurrentCandidate> old = found ? *found : nullptr;
    // Calls f with the condition on which each earlier visit has this state.
    auto compare = [&](function_ref<void(Term)> f) {
      auto visit = [&](const RecurrentCandidate *old) {
        for (; old; old = old->previous.get()) {
          Term repeats = t.land(reached, old->reached);
          for (unsigned i = 0; i < phis.size() && !t.isFalse(repeats); ++i)
            repeats = t.land(repeats, t.eq(phis[i], old->phis[i]));
          for (unsigned i = 0; i < bytes.size() && !t.isFalse(repeats); ++i)
            repeats = t.land(repeats, t.eq(bytes[i], old->memory[i]));
          if (!t.isFalse(repeats))
            f(repeats);
        }
      };
      state.visits.forObjects([&](uint64_t other) {
        if (other != fixed)
          state.visits.forObject(other, [&](auto, const auto &old) { visit(old.get()); });
      });
      visit(old.get());
    };
    if (equalities || !stack.front()->hasFnAttribute("vereda.recurrent.registers")) {
      compare([&](Term repeats) {
        (equalities ? equalities : opts.checkedLassoCandidates)->push_back(repeats);
      });
      state.visits.set({fixed, values}, std::make_shared<RecurrentCandidate>(
          RecurrentCandidate{reached, phis, bytes, old}));
      return;
    }
    Term repeats = t.boolean(false);
    compare([&](Term one) { repeats = t.lor(repeats, one); });
    // The saved state belongs to a strictly earlier visit. Independent
    // nondet calls are existential choices: repeat the finite sequence of
    // choices on this cycle forever. No fairness restriction is assumed.
    static const char recurrentClaim = 0;
    claim(checks::Property::NonTermination, loopLocation(l),
          "repeated loop-header state", "", 0, repeats, {l, &recurrentClaim});
    // One saved visit for each group. Which one is a choice, unless all of
    // the group's visits have the same constant state.
    auto next = std::make_shared<RecurrentCandidate>(RecurrentCandidate{
        old ? old->reached : t.boolean(false), old ? old->phis : phis,
        old ? old->memory : bytes, nullptr});
    Term save = t.land(reached, t.lnot(next->reached));
    if (!constant)
      save = t.land(save, enc.fresh(Type::getInt1Ty(l->getHeader()->getContext()), "lasso.save"));
    for (unsigned i = 0; i < phis.size(); ++i)
      next->phis[i] = t.ite(save, phis[i], next->phis[i]);
    for (unsigned i = 0; i < bytes.size(); ++i)
      next->memory[i] = t.ite(save, bytes[i], next->memory[i]);
    next->reached = t.lor(next->reached, save);
    state.visits.set({fixed, values}, next);
  }

  // Collect every descendant, including those in direct callees. Checked
  // unrolling keeps its cuts in assumed iterations; a reachable cut may
  // request an arbitrary-iteration transition on a subsequent walk.
  void inductionInner(Loop *l) {
    if (l == inductionLoop && !opts.inductionHeader)
      throw Unsupported("k-induction needs one outer loop, entered once");
    inductionInnerLoops.insert(l);
    for (Loop *inner : l->getSubLoops())
      inductionInner(inner);
  }

  // Admit one outer loop across the reachable functions, with checked inner
  // unrolling at every depth, or sequential outer invocations selected by
  // header and, for repeated calls, the full call path.
  void inductionCalls(Function &f, DenseSet<const Function *> &active,
                      DenseSet<const Function *> &done, unsigned body) {
    if (active.contains(&f))
      throw Unsupported("k-induction through recursion");
    if (!inductionContexts.insert({&f, unsigned(body != 0)}).second)
      return;
    active.insert(&f);
    for (Loop *l : info(f).li) {
      if (body) {
        inductionInner(l);
      } else if (opts.inductionHeader) {
        if (l->getHeader() == opts.inductionHeader)
          inductionLoop = l;
        for (Loop *inner : l->getSubLoops())
          inductionInner(inner);
      } else {
        if ((inductionLoop && inductionLoop != l) || inductionInnerLoops.contains(l))
          throw Unsupported("k-induction needs one outer loop, entered once");
        inductionLoop = l;
        for (Loop *inner : l->getSubLoops())
          inductionInner(inner);
      }
    }
    for (Instruction &i : instructions(f)) {
      Loop *local = info(f).li.getLoopFor(i.getParent());
      unsigned depth = body + (local ? local->getLoopDepth() : 0);
      bool inside = depth != 0;
      // A static local of a function called from the loop is made after the
      // arbitrary header state and dies at the return. When neither its
      // address nor its provenance leaves the call (only unobserved
      // private links, ignored arguments, bounded local integer casts),
      // no later header state can name it, so that state needs no object for
      // it. Captured call locals instead need a dead summary for earlier
      // calls and physical address reuse between concrete activations. A
      // symbolic size is supported when the instruction executes at most
      // once per call. Loop-owned allocations remain refused.
      auto privateLocal = [&](const Value *v) {
        auto *a = dyn_cast<AllocaInst>(v);
        return a && body && a->isStaticAlloca() &&
               analysis::framePrivateLocal(a);
      };
      if (inside && isa<AllocaInst>(i) && !privateLocal(&i)) {
        auto &a = cast<AllocaInst>(i);
        if (!body || local || threads || mutexOnly)
          throw Unsupported("k-induction with allocation in the loop or its calls: " +
                            f.getName().str() + ": " + i.getName().str());
        mem.reuseStack = true;
        mem.exposeReusedStack |= capturedStackLocal(a);
      }
      auto *c = dyn_cast<CallBase>(&i);
      if (!c)
        continue;
      if (c->isInlineAsm()) {
        if (!isa<CallInst>(c))
          throw Unsupported("k-induction with jumping inline assembly");
        continue;
      }
      Function *callee = ir::calledFunction(*c);
      if (!callee)
        throw Unsupported("k-induction with an indirect call");
      StringRef n = callee->getName();
      if (inside) {
        if (isa<LifetimeIntrinsic>(c)) {
          const Value *v = c->getArgOperand(0);
          if (privateLocal(v) || (body && isa<AllocaInst>(v) &&
                                  (cast<AllocaInst>(v)->isStaticAlloca() || !local)))
            continue;
          // In the loop's own frame the allocation survives the backedge.
          // Admit only private storage whose markers leave both lifetime
          // and leak state untouched. headerWrites still audits its bytes.
          auto *a = dyn_cast<AllocaInst>(v);
          if (!body && a && a->isStaticAlloca() && !trackExitRoots && !mortal(*a) &&
              !analysis::localAddressCaptured(a))
            continue;
        }
        if (n.starts_with("llvm.lifetime") || n.starts_with("llvm.stacksave") ||
            n.starts_with("llvm.stackrestore"))
          throw Unsupported("k-induction with a lifetime-changing intrinsic " + n.str());
        for (unsigned arg = 0; arg < c->arg_size(); ++arg)
          if (c->paramHasAttr(arg, Attribute::ByVal) ||
              c->paramHasAttr(arg, Attribute::InAlloca) ||
              c->paramHasAttr(arg, Attribute::Preallocated))
            throw Unsupported("k-induction with an implicit argument allocation");
      }
      // Memory effects, including external calls and allocations, belong
      // to headerWrites. This walk only bounds the call/loop structure and
      // excludes frame structures and implicit state we cannot project.
      if (callee->isDeclaration()) {
        bool privateVaList = (callee->getIntrinsicID() == Intrinsic::vastart ||
                              callee->getIntrinsicID() == Intrinsic::vaend ||
                              callee->getIntrinsicID() == Intrinsic::vacopy) &&
                             c->arg_size() && privateLocal(c->getArgOperand(0));
        if (inside && callee->isIntrinsic() && !privateVaList &&
            (n.starts_with("llvm.va_") || n.starts_with("llvm.coro.")))
          throw Unsupported("k-induction with stateful intrinsic " + n.str());
        continue;
      }
      if (n == "reach_error" && opts.property == Property::UnreachCall)
        continue;
      inductionCalls(*callee, active, done, depth);
    }
    active.erase(&f);
    done.insert(&f);
  }

  // Whether a run calls g at most once: one call path leads from the entry
  // function to it. The call graph of the reachable functions is acyclic
  // (inductionCalls refuses recursion) and has no indirect calls, and each of
  // them has a call path, so that holds when each function from g up has a
  // single call site among them.
  static bool enteredOnce(const Function &entry, const Function *g,
                          const DenseSet<const Function *> &reachable) {
    while (g != &entry) {
      const Function *caller = nullptr;
      for (const User *u : g->users())
        if (auto *c = dyn_cast<CallBase>(u); c && reachable.contains(c->getFunction())) {
          if (caller || c->getCalledOperand() != g)
            return false;
          caller = c->getFunction();
        }
      if (!caller)
        return false;
      g = caller;
    }
    return true;
  }

  // Whether the walk can evaluate c at l's header (analysis/candidates.h).
  static bool evaluable(const analysis::Candidate &c, Loop *l, FunctionInfo &fi) {
    if (c.witness || c.pointer)
      return c.header == l->getHeader();
    if (c.positiveProduct) {
      auto [left, right] = *c.positiveProduct;
      if (c.header != l->getHeader() || left->getType() != right->getType() ||
          !left->getType()->isIntegerTy())
        return false;
      for (const Value *v : {left, right}) {
        if (auto *i = dyn_cast<Instruction>(v)) {
          if (i->getParent() == c.header || !fi.dt.dominates(i->getParent(), c.header))
            return false;
        } else if (!isa<Argument, ConstantInt>(v))
          return false;
      }
      return true;
    }
    unsigned w = c.allowed.empty() ? 0 : c.allowed[0].getBitWidth();
    auto fits = [&](Type *ty) {
      return ty->isIntegerTy(w) || (c.zeroExtendTerms && ty->isIntegerTy() &&
                                    ty->getIntegerBitWidth() < w);
    };
    if (!w || c.terms.empty() || c.header != l->getHeader())
      return false;
    if (c.modulus && (c.modulus->getBitWidth() != w || c.modulus->isZero()))
      return false;
    if (c.ifSignedLE && w == 1)
      return false;
    for (const ConstantRange &r : c.allowed)
      if (r.getBitWidth() != w)
        return false;
    if (c.ifSignedLE)
      for (const Value *v : {c.ifSignedLE->first, c.ifSignedLE->second}) {
        if (!v || !v->getType()->isIntegerTy(w))
          return false;
        if (auto *phi = dyn_cast<PHINode>(v); phi && phi->getParent() == c.header)
          continue;
        if (!l->isLoopInvariant(v)) return false;
        if (auto *i = dyn_cast<Instruction>(v)) {
          if (i->getFunction() != c.header->getParent() || i->getParent() == c.header ||
              !fi.dt.dominates(i->getParent(), c.header))
            return false;
        } else if (auto *argument = dyn_cast<Argument>(v)) {
          if (argument->getParent() != c.header->getParent())
            return false;
        } else if (!isa<ConstantInt>(v))
          return false;
      }
    for (const auto &[v, coefficient] : c.terms) {
      if (coefficient.getBitWidth() != w)
        return false;
      if (auto *cell = c.cell(v)) {
        int64_t offset = 0;
        auto *base = GetPointerBaseWithConstantOffset(cell->getPointerOperand(), offset,
                                                      cell->getDataLayout());
        if (auto *a = dyn_cast<AllocaInst>(base))
          if (a->getFunction() != c.header->getParent() || l->contains(a) ||
              !fi.dt.dominates(a, c.header))
            return false;
        if (!fits(cell->getType()))
          return false;
        continue;
      }
      if (auto *g = dyn_cast<GlobalVariable>(v)) {
        if (!fits(g->getValueType()))
          return false;
        continue;
      }
      if (auto *a = dyn_cast<AllocaInst>(v)) {
        if (!a->isStaticAlloca() || !fits(a->getAllocatedType()) ||
            a->getFunction() != c.header->getParent() || l->contains(a) ||
            !fi.dt.dominates(a, c.header))
          return false;
        continue;
      }
      if (!fits(v->getType()))
        return false;
      auto *i = dyn_cast<Instruction>(v);
      if (i && !(isa<PHINode>(i) && i->getParent() == c.header) &&
          !(i->getParent() != c.header && fi.dt.dominates(i->getParent(), c.header)))
        return false;
      if (!i && !isa<Argument, ConstantInt>(v))
        return false;
    }
    return true;
  }

  // The descriptor's GEP may be in the loop body. Only its fixed base
  // needs to exist on entry, so rebuild the address in this frame.
  Term readCell(memory::State &st, const LoadInst &cell) {
    int64_t offset = 0;
    auto *base = GetPointerBaseWithConstantOffset(cell.getPointerOperand(), offset,
                                                  cell.getDataLayout());
    Term ptr = mem.advance(enc.value(base), t.bv(offset, mem.pointerBits()));
    return mem.load(st, ptr, cell.getType());
  }

  // A value used as a fixed cell in one proposal may instead name an
  // immutable SSA input in another. Keep only header positions and actual
  // memory reads in these short-lived caches.
  using PhiPositions = DenseMap<const PHINode *, unsigned>;
  using ArrivalReads = DenseMap<const Value *, Term>;

  // Snapshot only values specific to this arrival. An immutable operand
  // can be encoded while checking a candidate, but recording a base visit
  // must not introduce bindings or symbols for it.
  Term arrivalValue(const analysis::Candidate &c, const Arrival &a, const Value *v,
                    bool encodeImmutable, PhiPositions &positions) {
    if (auto *phi = dyn_cast<PHINode>(v); phi && phi->getParent() == c.header) {
      if (positions.empty()) {
        unsigned index = 0;
        for (const PHINode &other : c.header->phis())
          positions.try_emplace(&other, index++);
      }
      return a.phiValues[positions.find(phi)->second];
    }
    if (auto *cell = c.cell(v)) {
      memory::State st = a.mem;
      return readCell(st, *cell);
    }
    if (auto *g = dyn_cast<GlobalVariable>(v)) {
      memory::State st = a.mem;
      return mem.load(st, mem.global(g), g->getValueType());
    }
    if (auto *slot = dyn_cast<AllocaInst>(v)) {
      memory::State st = a.mem;
      return mem.load(st, enc.value(slot), slot->getAllocatedType());
    }
    return encodeImmutable ? enc.value(v) : Term{};
  }

  // Whether c holds at an arrival on its header, read under the arrival's
  // own facts. The encoder's are those of the block walked last, in the
  // step the code after the loop or the end of a resumed walk: another
  // path's, which would narrow the candidate's values that are not header
  // phis and so assume more than was checked
  // (docs/survey/2026-12-11-step-candidate-facts.md).
  Term holds(const analysis::Candidate &c, Arrival &a, PhiPositions &phiPositions,
             ArrivalReads &reads) {
    std::swap(enc.facts, a.facts);
    // A preceding prefix visit can also leave a disjoint memory context.
    Term context = mem.getContext();
    mem.setContext(a.guard);
    llvm::scope_exit restore([&] {
      mem.setContext(context);
      std::swap(enc.facts, a.facts);
    });
    auto input = [&](const Value *v) {
      if (c.witness || !(isa<GlobalVariable, AllocaInst>(v) || c.cell(v)))
        return arrivalValue(c, a, v, true, phiPositions);
      auto [it, fresh] = reads.try_emplace(v);
      if (fresh)
        it->second = arrivalValue(c, a, v, true, phiPositions);
      return it->second;
    };
    if (c.pointer) {
      auto old = mem.getContext();
      mem.setContext(a.guard);
      llvm::scope_exit restoreContext([&] { mem.setContext(old); });
      memory::State snapshot = a.mem;
      Term value = isa<PHINode>(c.pointer)
          ? input(c.pointer)
          : mem.load(snapshot, enc.value(c.pointer),
                     PointerType::getUnqual(c.header->getContext()));
      Term member = t.boolean(false);
      for (auto *address : *c.addresses)
        member = t.lor(member, c.objectsOnly
                                   ? t.eq(mem.object(value), mem.object(enc.value(address)))
                                   : t.eq(value, enc.value(address)));
      return member;
    }
    if (c.witness) {
      // Read original operands before binding the private expression. Its
      // temporaries must never become independent scalar transition inputs.
      SmallVector<Term, 4> headerValues;
      for (const Value *v : c.witness->headerInputs)
        // Header-DAG pointer leaves also denote the allocation's address.
        headerValues.push_back(isa<AllocaInst>(v) ? enc.value(v) : input(v));
      auto mark = enc.markBindings();
      auto *outside = std::exchange(enc.outsideInputs, nullptr);
      llvm::scope_exit undo([&] {
        enc.restoreBindings(mark);
        enc.outsideInputs = outside;
      });
      for (auto [v, value] : zip(c.witness->headerInputs, headerValues))
        enc.bind(v, value);
      for (Instruction *i : c.witness->headerInstructions)
        enc.encode(*i);
      SmallVector<Term, 4> values;
      for (auto [copy, original] : c.witness->inputs)
        // A source pointer bound to an alloca denotes its address.
        values.push_back(isa<AllocaInst>(original) ? enc.value(original) : input(original));
      for (auto [binding, value] : zip(c.witness->inputs, values))
        enc.bind(binding.first, value);
      for (auto [binding, global] : c.witness->addresses)
        enc.bind(binding, mem.global(global));
      memory::State snapshot = a.mem;
      Term valid = t.boolean(true);
      for (Instruction *i : c.witness->instructions) {
        if (auto *load = dyn_cast<LoadInst>(i)) {
          Term p = enc.value(load->getPointerOperand());
          uint64_t n = mem.layout().getTypeStoreSize(load->getType()).getFixedValue();
          // Invalid witness reads refute the candidate, independently of
          // the property. They never prune a program path or add a program
          // violation. Require positive evidence of tracked, live storage.
          valid = t.land(valid, mem.readable(snapshot, p, n));
          valid = t.land(valid, mem.aligned(p, load->getAlign().value()));
          valid = t.land(valid, mem.isInitialised(snapshot, p, n));
          if (t.isFalse(valid))
            return valid;
          try {
            Term bits = mem.load(snapshot, p, load->getType());
            enc.bind(load, enc.fromBits(bits, load->getType()));
          } catch (const Unsupported &) {
            // A detached expression that the memory representation cannot
            // evaluate is unusable evidence, not a limitation of the program.
            return t.boolean(false);
          }
        } else
          enc.encode(*i);
      }
      Term result = enc.value(c.witness->result);
      if (c.witness->negate)
        result = t.lnot(result);
      if (c.witness->guard) {
        Term guard = enc.value(c.witness->guard);
        result = t.lor(c.witness->guardValue ? t.lnot(guard) : guard, result);
      }
      return t.land(valid, result);
    }
    if (c.positiveProduct) {
      auto [left, right] = *c.positiveProduct;
      Term x = enc.value(left), y = enc.value(right), zero = t.bv(0, x.width());
      return t.land(t.land(t.slt(zero, x), t.slt(zero, y)), t.lnot(t.smulo(x, y)));
    }
    // Evaluable has checked every width and named only values input knows.
    Term in = linearCandidateHolds(t, c, input);
    assert(in && "an evaluable linear candidate");
    if (c.ifSignedLE)
      in = t.lor(t.lnot(t.sle(input(c.ifSignedLE->first), input(c.ifSignedLE->second))), in);
    return in;
  }

  using HeaderIndex = DenseMap<const BasicBlock *, SmallVector<size_t, 4>>;
  HeaderIndex candidateHeaders, innerHeaders;

  ArrayRef<size_t> headerIndices(const BasicBlock *header, bool inner = false) {
    auto &map = inner ? innerHeaders : candidateHeaders;
    const auto &list = inner ? opts.candidates->innerBounds : opts.candidates->list;
    if (map.empty()) {
#ifndef NDEBUG
      DenseSet<uint64_t> ids;
#endif
      for (size_t i = 0; i < list.size(); ++i) {
        assert(ids.insert(list[i].id).second && "duplicate candidate id");
        map[list[i].header].push_back(i);
      }
    }
    auto it = map.find(header);
    return it == map.end() ? ArrayRef<size_t>() : ArrayRef<size_t>(it->second);
  }

  // The step's candidates on arrivals at l's header (Options::candidates):
  // checked where check is set, then assumed where assume is. Each check
  // takes the arrivals' guards before any candidate is assumed, so it rests
  // only on what came before. Checking the entry arrivals and the first
  // header after the havoc suffices: by induction, every header a run
  // reaches satisfies a candidate that passes both
  // (docs/survey/2026-12-07-interval-candidates.md).
  void candidates(Loop *l, FunctionInfo &fi, SmallVectorImpl<Arrival> &arrivals, bool check,
                  bool assume, bool inner = false) {
    if (!opts.candidates)
      return;
    bool base = !opts.induction && opts.candidates->observeBaseHeaders;
    auto *step = opts.candidateTransition;
    auto recordPhis = [&](const Arrival &a, Candidates::BaseVisit &visit) {
      unsigned n = 0;
      for (const PHINode &p : l->getHeader()->phis()) {
        auto term = a.phiValues[n++];
        if (p.getType()->isIntegerTy() && term)
          visit.values.try_emplace(&p, term);
      }
    };
    if (step && step->samples && opts.induction == 1 && check && !assume &&
        !arrivals.empty()) {
      // A header may have no candidates in the base walk. Seed proposals
      // from the first pre-havoc arrival and still check every entry.
      auto &entry = step->entryValues[l->getHeader()];
      unsigned n = 0;
      for (const PHINode &p : l->getHeader()->phis()) {
        auto term = arrivals.front().phiValues[n++];
        if (p.getType()->isIntegerTy() && term)
          if (auto *k = t.constant(term))
            entry.try_emplace(&p, *k);
      }
    }
    // Read only already bound terms. Re-encoding a value or loading a
    // memory cell here could introduce new symbols into the step.
    if (step && step->samples && opts.induction == 1 && assume && !check) {
      for (Arrival &a : arrivals) {
        CandidateTransition::Sample sample{{a.guard, {}}, a.mem.known};
        recordPhis(a, sample);
        // An enclosing induction variable can occur in a projected
        // relation even when the inner body never reads it directly.
        for (auto *outer = l->getParentLoop(); outer; outer = outer->getParentLoop())
          for (const auto &phi : outer->getHeader()->phis())
            if (phi.getType()->isIntegerTy())
              if (auto x = std::as_const(enc).bound(&phi))
                sample.values.try_emplace(&phi, x);
        for (const auto *block : l->blocks())
          for (const auto &inst : *block)
            for (const auto &arg : inst.operands())
              if (arg->getType()->isIntegerTy() && !isa<Constant>(arg) &&
                  l->isLoopInvariant(arg) && !sample.values.count(arg))
                if (auto x = std::as_const(enc).bound(arg))
                  sample.values.try_emplace(arg, x);
        (*step->samples)[l->getHeader()].push_back(std::move(sample));
      }
    }
    PhiPositions positions;
    if (base || (step && assume && opts.induction == 1 && opts.abstractInner.empty())) {
      auto &visits = base ? opts.candidates->baseVisits[l->getHeader()]
                          : (check ? step->goals : step->hypotheses)[l->getHeader()];
      if (base)
        visits.clear();
      for (Arrival &a : arrivals) {
        auto previousContext = mem.getContext();
        mem.setContext(a.guard);
        llvm::scope_exit restoreContext([&] { mem.setContext(previousContext); });
        Candidates::BaseVisit visit{a.guard, {}};
        analysis::CandidateValues constants;
        bool captureConstants = base && t.isTrue(a.guard) &&
                                !opts.candidates->entryValues.contains(l->getHeader());
        // Also retain phis without range candidates for the first
        // transition's sampled affine equations.
        if (step && step->samples && assume)
          recordPhis(a, visit);
        for (size_t n : headerIndices(l->getHeader())) {
          const auto &c = opts.candidates->list[n];
          if (!evaluable(c, l, fi))
            continue;
          for (const auto &[value, coefficient] : c.terms) {
            if (visit.values.contains(value))
              continue;
            Term x = arrivalValue(c, a, value, false, positions);
            if (x) {
              visit.values.try_emplace(value, x);
              if (captureConstants)
                if (const APInt *constant = t.constant(x))
                  constants.try_emplace(value, *constant);
            }
          }
        }
        if (captureConstants)
          opts.candidates->entryValues.try_emplace(l->getHeader(), std::move(constants));
        visits.push_back(std::move(visit));
      }
      if (base)
        opts.candidates->firstBaseVisits.try_emplace(l->getHeader(), visits);
    }
    if (!is_contained(opts.candidates->headers, l->getHeader()))
      opts.candidates->headers.push_back(l->getHeader());
    SmallVector<Term, 2> all(arrivals.size(), t.boolean(true));
    // All candidates see the same unmodified arrival until the final learn.
    SmallVector<ArrivalReads, 2> reads(arrivals.size());
    // Only the ordinary candidates keep evidence, for witness invariants.
    auto collect = [&](const auto &list, auto &indices,
                       decltype(opts.candidates->evidence) *evidence) {
      indices.resize(list.size(), SIZE_MAX);
      if (evidence)
        evidence->resize(list.size());
      for (size_t n : headerIndices(l->getHeader(), !evidence)) {
        if (!evaluable(list[n], l, fi))
          continue;
        Term violated = t.boolean(false);
        for (auto [a, h, cache] : zip(arrivals, all, reads)) {
          Term in = holds(list[n], a, positions, cache);
          violated = t.lor(violated, t.land(a.guard, t.lnot(in)));
          h = t.land(h, in);
        }
        if (!check)
          continue;
        // An earlier walk of this step proved its preservation under weaker
        // hypotheses (Candidates::preserved). Only assume it.
        if (evidence && opts.induction && opts.candidates->preserved.contains(list[n].id)) {
          (assume ? (*evidence)[n].stepChecked : (*evidence)[n].entryChecked) = true;
          continue;
        }
        // An ordinary check even in an assumed iteration.
        bool assuming = std::exchange(assumingIteration, false);
        indices[n] = claimCandidate(loopLocation(l), "loop invariant candidate", violated,
                                    list[n], l);
        assumingIteration = assuming;
        if (evidence) {
          if (!opts.induction)
            checks[indices[n]].baseCandidate = n;
          (assume ? (*evidence)[n].stepChecked : (*evidence)[n].entryChecked) = true;
        }
      }
    };
    collect(opts.candidates->list, opts.candidates->checks, &opts.candidates->evidence);
    // A callee may also run sequentially. Only innerTransition proves
    // the local hypotheses before assuming them.
    if (inner)
      collect(opts.candidates->innerBounds, opts.candidates->innerChecks, nullptr);
    if (assume)
      for (auto [a, h] : zip(arrivals, all)) {
        a.guard = t.land(a.guard, h);
        enc.learn(h, a.facts);
      }
  }

  // A summary skips header visits. A constant failed internal obligation
  // conservatively prevents exporting any prefix-only candidate evidence.
  void uncheckedCandidates(Loop *l) {
    if (opts.induction || !opts.candidates)
      return;
    auto &list = opts.candidates->list;
    for (size_t n : headerIndices(l->getHeader())) {
      unsigned idx = claimCandidate(loopLocation(l), "unchecked loop invariant candidate",
                                    t.boolean(true), list[n], l);
      checks[idx].baseCandidate = n;
    }
  }

  using BackedgeCheck = std::function<void(SmallVectorImpl<Arrival> &)>;

  // Snapshot each invocation separately. Equality establishes the bound on
  // entry. Every arbitrary visit used for exits must preserve it on all
  // back edges, even when its body is an induction hypothesis.
  BackedgeCheck entryBounds(Loop *l, FunctionInfo &fi, const memory::State &entry, Arrival &pre) {
    if (!opts.entryChecks || !opts.entryProbes || !opts.candidates || opts.uninitCheck)
      return {};
    auto load = [this](memory::State st, const GlobalVariable *g) {
      return mem.load(st, mem.global(g), g->getValueType());
    };
    auto previous = mem.getContext();
    llvm::scope_exit restore([&] { mem.setContext(previous); });
    mem.setContext(pre.guard);
    SmallVector<std::pair<const GlobalVariable *, Term>, 4> bounds;
    for (auto *root : headerEffects(fi, l).roots) {
      auto *g = dyn_cast<GlobalVariable>(root);
      if (!g || !g->getValueType()->isIntegerTy() || !g->hasInitializer() ||
          opts.candidates->rejectedEntryBounds.contains({l->getHeader(), g}))
        continue;
      Term initial = load(entry, g);
      Term bound = t.ule(initial, load(pre.mem, g));
      if (t.isTrue(bound))
        continue;
      if (!opts.candidates->entryGlobals.contains(g)) {
        opts.entryProbes->emplace_back(g, t.land(pre.guard, t.lnot(bound)));
        continue;
      }
      bounds.emplace_back(g, initial);
      pre.guard = t.land(pre.guard, bound);
    }
    if (bounds.empty())
      return {};
    return [this, l, bounds = std::move(bounds), load](SmallVectorImpl<Arrival> &back) {
      auto previous = mem.getContext();
      bool assuming = std::exchange(assumingIteration, false);
      for (auto [g, initial] : bounds) {
        Term bad = t.boolean(false);
        for (auto &a : back) {
          mem.setContext(a.guard);
          bad = t.lor(bad, t.land(a.guard, t.ult(load(a.mem, g), initial)));
        }
        if (t.isFalse(bad))
          continue;
        opts.entryChecks->emplace(checks.size(), Candidates::EntryBound{l->getHeader(), g});
        recordClaim(checks::Property::Assertion, loopLocation(l), "unsigned entry bound",
                    g->getName().str(), 0, bad, checks.size(), true);
      }
      assumingIteration = assuming;
      mem.setContext(previous);
    };
  }

  // For a nullable allocation propose its non-null object. The real
  // iteration still executes with the original pointer on both arms.
  Term prefixRoot(const Value *v) {
    Term p = enc.value(v), condition, yes, no;
    if (pointerChoice(p, condition, yes, no)) {
      if (auto *x = t.constant(yes); x && x->isZero())
        return no;
      if (auto *x = t.constant(no); x && x->isZero())
        return yes;
    }
    return p;
  }

  // What the written prefix claims of an arrival, and whether that fixes the
  // value of the element at start and of those the later iterations wrote
  // after it.
  struct WrittenClaim {
    std::function<Term(Arrival &)> holds;
    Term start;
    bool exact;
  };

  BackedgeCheck prefixes(const Frame &frame, FunctionInfo &fi, Loop *l,
                         SmallVectorImpl<Arrival> &entry, const memory::State &snapshot,
                         Arrival &pre) {
    std::optional<WrittenClaim> written;
    SmallVector<BackedgeCheck, 3> checks{writtenPrefix(l, entry, snapshot, pre, written),
                                         readPrefixes(frame, fi, l, entry, pre, written)};
    // The count describes the array as the claims above leave it.
    checks.push_back(predicateCount(frame, fi, l, entry, pre));
    erase_if(checks, [](const auto &check) { return !check; });
    if (checks.empty())
      return {};
    return [checks](SmallVectorImpl<Arrival> &back) {
      for (const auto &check : checks)
        check(back);
    };
  }

  // Claims a later comparison for every element the loop has read so far
  // (Candidate::ReadGoal). The hypothesis is about all of them, so it is put
  // in the array: an element that breaks the claim is replaced by one next
  // to the comparison's other operand. An array that satisfies the claim is
  // unchanged, so no state it describes is lost. The checks use one arbitrary
  // element and the array as it is.
  BackedgeCheck readPrefixes(const Frame &frame, FunctionInfo &fi, Loop *l,
                             SmallVectorImpl<Arrival> &entry, Arrival &pre,
                             const std::optional<WrittenClaim> &written) {
    if (!opts.induction || !opts.candidates || opts.uninitCheck)
      return {};
    // The later code reads start + stride * j for j = 0, 1, ..., and so does
    // the loop's load in iteration j - shift. count is the number of
    // iterations so far, symbol the j of the claim.
    struct Read {
      size_t n;
      Term start;
      uint64_t stride;
      int64_t shift;
      Term count, symbol;
      // The later loop's phis in its iteration number, a symbol of its own.
      std::vector<std::pair<const PHINode *, Term>> later;
    };
    struct Claim {
      Term holds, bound;
    };
    unsigned bits = mem.pointerBits();
    auto &list = opts.candidates->list;
    auto phiValue = [l](const Arrival &a, const PHINode *phi) {
      BasicBlock::const_iterator first = l->getHeader()->begin();
      return a.phiValues[std::distance(first, phi->getIterator())];
    };
    ScalarEvolution &se = loopsFor(fi, *l->getHeader()->getParent()).scev();
    Term iteration = enc.fresh(IntegerType::get(l->getHeader()->getContext(), bits),
                               "read.iteration");
    // The values of a loop's phis in that iteration, where SCEV has them.
    auto phisOf = [&](const Loop *loop) {
      bindInputs(fi, loop, se);
      std::vector<std::pair<const PHINode *, Term>> values;
      for (PHINode &phi : loop->getHeader()->phis())
        if (se.isSCEVable(phi.getType()))
          if (auto *r = dyn_cast<SCEVAddRecExpr>(se.getSCEV(&phi)); r && r->getLoop() == loop)
            if (Term v = evaluate(frame, fi, r, loop, iteration))
              values.push_back({&phi, v});
      return values;
    };
    // The claim at read.symbol, in the arrival's state. None if the memory
    // or the encoder cannot evaluate it.
    auto claimAt = [this, l, bits, phiValue, iteration](const Read &read,
                                                        Arrival &a) -> std::optional<Claim> {
      const auto &c = opts.candidates->list[read.n];
      const auto &goal = *c.readGoal;
      auto *cmp = cast<CmpInst>(const_cast<Value *>(c.prefixStore));
      Type *ty = goal.element->getType();
      unsigned bytes = ty->getIntegerBitWidth() / 8;
      std::swap(enc.facts, a.facts);
      Term context = mem.getContext();
      mem.setContext(a.guard);
      auto *outside = std::exchange(enc.outsideInputs, nullptr);
      auto mark = enc.markBindings();
      llvm::scope_exit restore([&] {
        enc.restoreBindings(mark);
        enc.outsideInputs = outside;
        mem.setContext(context);
        std::swap(enc.facts, a.facts);
      });
      try {
        memory::State state = a.mem;
        for (const PHINode &phi : l->getHeader()->phis())
          enc.bind(&phi, phiValue(a, &phi));
        for (auto [value, phi] : goal.updates)
          enc.bind(value, phiValue(a, phi));
        Term j = enc.resize(read.symbol, bits, false);
        for (auto [phi, value] : read.later)
          enc.bind(phi, t.substitute(value, iteration, j));
        if (goal.index)
          enc.bind(goal.index, enc.resize(j, goal.index->getType()->getIntegerBitWidth(), false));
        Claim claim;
        Term offset = t.mul(j, t.bv(read.stride, bits));
        enc.bind(goal.element, mem.load(state, mem.advance(read.start, offset), ty));
        for (Instruction *i : goal.instructions) {
          if (auto *phi = dyn_cast<PHINode>(i))
            enc.bind(phi, enc.value(phi->getIncomingValue(0)));
          else if (auto *load = dyn_cast<LoadInst>(i))
            enc.bind(load, mem.load(state, enc.value(load->getPointerOperand()), load->getType()));
          else
            enc.encode(*i);
        }
        enc.encode(*cmp);
        claim.holds = enc.value(cmp);
        if (goal.predicate != (goal.side ? cmp->getSwappedPredicate() : cmp->getPredicate()))
          claim.holds = t.lnot(claim.holds);
        for (auto [guard, truth] : goal.guards)
          claim.holds = t.lor(truth ? t.lnot(enc.value(guard)) : enc.value(guard), claim.holds);
        claim.bound = enc.value(cmp->getOperand(1 - goal.side));
        Term one = t.bv(1, claim.bound.width());
        if (goal.predicate == CmpInst::ICMP_NE || goal.predicate == CmpInst::ICMP_SGT ||
            goal.predicate == CmpInst::ICMP_UGT)
          claim.bound = t.add(claim.bound, one);
        else if (goal.predicate == CmpInst::ICMP_SLT || goal.predicate == CmpInst::ICMP_ULT)
          claim.bound = t.sub(claim.bound, one);
        claim.bound = enc.resize(claim.bound, bytes * 8, false);
        return claim;
      } catch (const Unsupported &) {
        return std::nullopt;
      }
    };
    // The elements that the later code reads and that lie before the one the
    // loop reads next.
    auto covered = [this, bits](const Read &read, const Term &count) {
      Term end = t.add(count, t.bv(APInt(bits, read.shift, /*isSigned=*/true)));
      return read.shift < 0 ? t.ite(t.ult(count, t.bv(-read.shift, bits)), t.bv(0, bits), end) : end;
    };
    std::swap(enc.facts, pre.facts);
    auto phis = phisOf(l);
    const SCEV *exit = se.getExitCount(l, l->getHeader());
    Term trips = isa<SCEVCouldNotCompute>(exit) ? Term() : evaluate(frame, fi, exit, l, {});
    std::swap(enc.facts, pre.facts);
    // Of an arrival after count iterations: the phis agree with the count,
    // which is at most the trip count and which the symbol can hold, and the
    // claim is true if j is covered.
    auto obligation = [this, bits, phiValue, claimAt, covered, phis, trips, iteration](
                          const Read &read, Arrival &a, Term count) -> std::optional<Term> {
      auto claim = claimAt(read, a);
      if (!claim)
        return std::nullopt;
      Term j = enc.resize(read.symbol, bits, false);
      Term end = covered(read, count), most = t.bv(APInt::getLowBitsSet(bits, read.symbol.width()));
      Term holds = t.land(t.land(t.ule(count, most), t.ule(end, most)),
                          t.lor(t.lnot(t.ult(j, end)), claim->holds));
      if (trips) {
        unsigned w = std::max(bits, trips.width());
        holds = t.land(holds, t.ule(enc.resize(count, w, false), enc.resize(trips, w, false)));
      }
      for (auto [phi, value] : phis)
        holds = t.land(holds, t.eq(phiValue(a, phi), t.substitute(value, iteration, count)));
      return holds;
    };
    auto check = [this, l, bits, obligation](ArrayRef<Read> reads,
                                             SmallVectorImpl<Arrival> &arrivals, bool back) {
      auto &cs = *opts.candidates;
      cs.checks.resize(cs.list.size(), SIZE_MAX);
      bool was = std::exchange(assumingIteration, false);
      for (const Read &read : reads) {
        Term bad = t.boolean(false);
        Term count = back ? t.add(read.count, t.bv(1, bits)) : t.bv(0, bits);
        for (Arrival &a : arrivals) {
          auto holds = obligation(read, a, count);
          bad = t.lor(bad, holds ? t.land(a.guard, t.lnot(*holds)) : a.guard);
        }
        cs.checks[read.n] = claimCandidate(loopLocation(l), "read prefix", bad, cs.list[read.n], l);
      }
      assumingIteration = was;
    };

    SmallVector<Read, 2> reads;
    for (size_t n : headerIndices(l->getHeader())) {
      const auto &goal = list[n].readGoal;
      if (!goal)
        continue;
      unsigned bytes = goal->element->getType()->getIntegerBitWidth() / 8;
      auto *address = dyn_cast<SCEVAddRecExpr>(
          analysis::addressOf(se, goal->read->getPointerOperand()));
      auto *stride = address && address->isAffine() && address->getLoop() == l
                         ? dyn_cast<SCEVConstant>(address->getStepRecurrence(se)) : nullptr;
      auto *root = address ? dyn_cast<SCEVUnknown>(se.getPointerBase(address)) : nullptr;
      if (!stride || !root)
        continue;
      Read read{n, {}, stride->getAPInt().getZExtValue(), goal->shift, {}, {}, {}};
      std::swap(enc.facts, pre.facts);
      bindInputs(fi, l, se);
      if (Term offset = evaluate(frame, fi, se.removePointerBase(address->getStart()), l, {}))
        read.start = mem.advance(prefixRoot(root->getValue()),
            t.sub(enc.resize(offset, bits, true),
                  t.bv(APInt(bits, read.shift * read.stride, /*isSigned=*/true,
                             /*implicitTrunc=*/true))));
      // Neither the count nor what the later code makes of it wraps, whichever
      // way that code extends it.
      unsigned width = bits - Log2_64_Ceil(read.stride);
      auto fit = [&](const Value *v) {
        if (v->getType()->isIntegerTy())
          width = std::min(width, v->getType()->getIntegerBitWidth());
      };
      if (goal->index)
        fit(goal->index);
      if (goal->later) {
        read.later = phisOf(fi.li.getLoopFor(goal->later));
        for (auto [phi, value] : read.later)
          fit(phi);
      }
      std::swap(enc.facts, pre.facts);
      if (!read.start || --width == 0)
        continue;
      auto *index = IntegerType::get(l->getHeader()->getContext(), width);
      read.count = enc.resize(enc.fresh(index, "read.count"), bits, false);
      read.symbol = enc.fresh(index, "read.index");
      Term end = covered(read, read.count);
      Term array = mem.prefixElements(pre.mem, read.start, read.stride, end, bytes);
      if (!array)
        continue;
      // Exact elements already decide a claim about nothing else that the
      // loop changes.
      auto changes = [l](const Instruction *i) {
        return isa<LoadInst>(i) || any_of(i->operands(), [l](const Use &use) {
          auto *v = dyn_cast<Instruction>(use);
          return v && l->contains(v);
        });
      };
      auto *cmp = cast<Instruction>(list[n].prefixStore);
      if (written && written->exact && written->start == read.start && read.stride == bytes &&
          !changes(cmp) && none_of(goal->instructions, changes))
        continue;
      Read other = read;
      other.symbol = enc.fresh(index, "read.index");
      auto claim = claimAt(read, pre), again = claimAt(other, pre);
      // The array below needs the claim at every index. Substitution does not
      // enter floating-point terms, and an unknown value differs at each
      // evaluation, so accept only a claim that it moves to another index.
      if (!claim || !again ||
          t.substitute(claim->holds, read.symbol, other.symbol) != again->holds ||
          t.substitute(claim->bound, read.symbol, other.symbol) != again->bound)
        continue;
      auto state = pre.mem;
      mem.summarise(state, read.start, read.stride,
                    IntegerType::get(l->getHeader()->getContext(), bytes * 8), end,
                    [&t = t, symbol = read.symbol, width,
                     claim = *claim](const Term &j) {
        auto move = [&](Term x) { return t.substitute(x, symbol, t.extract(j, width - 1, 0)); };
        return std::make_pair(t.lnot(move(claim.holds)), move(claim.bound));
      });
      mem.prefixData(pre.mem, state, array);
      reads.push_back(std::move(read));
    }
    if (reads.empty())
      return {};
    check(reads, entry, false);
    // Two claims about one element can undo each other's replacement. State
    // them again for the element the checks use and for the first one. Without
    // this, a false claim here would also refute a true written prefix.
    Term facts = written ? written->holds(pre) : t.boolean(true);
    for (const Read &read : reads)
      if (auto holds = obligation(read, pre, read.count))
        facts = t.land(facts, t.land(*holds, t.substitute(*holds, read.symbol,
            t.bv(0, read.symbol.width()))));
    pre.guard = t.land(pre.guard, facts);
    return [check, reads](SmallVectorImpl<Arrival> &back) { check(reads, back, true); };
  }

  // Each use gets its own entry snapshot and checks, even in a transition
  // through a writer that the base case already finished. Only data changes.
  // Equality claims also check the frame, including the unwritten suffix,
  // so a same-index update can use the element as it was on entry.
  BackedgeCheck writtenPrefix(Loop *l, SmallVectorImpl<Arrival> &entry,
                            memory::State snapshot, Arrival &pre,
                            std::optional<WrittenClaim> &claim) {
    if (!opts.induction || !opts.candidates || opts.uninitCheck)
      return {};
    auto &list = opts.candidates->list;
    auto it = find_if(list, [&](const auto &c) {
      return c.header == l->getHeader() && isa_and_nonnull<StoreInst>(c.prefixStore) &&
             !c.predicateCounter;
    });
    if (it == list.end())
      return {};
    auto *store = cast<StoreInst>(it->prefixStore);
    auto *gep = cast<GetElementPtrInst>(store->getPointerOperand());
    auto *phi = &*l->getHeader()->phis().begin();
    Type *ty = store->getValueOperand()->getType();
    unsigned bytes = ty->getIntegerBitWidth() / 8, bits = mem.pointerBits();
    unsigned width = phi->getType()->getIntegerBitWidth();
    Term lo = entry.front().phiValues.front();
    if (!t.constant(lo) || t.constant(lo)->isNegative())
      return {};
    auto saved = std::exchange(enc.facts, pre.facts);
    llvm::scope_exit restore([&] { enc.facts = std::move(saved); });
    Term base = prefixRoot(gep->getPointerOperand());
    if (!mem.prefixObject(pre.mem, base, bytes))
      return {};

    // Evaluate the proposal once at a fresh index. Loads are from the
    // immutable snapshot, never the assumed lambda or a previous iteration.
    unsigned indexWidth = std::min(width, bits - Log2_32(bytes));
    Term indexSymbol = enc.fresh(IntegerType::get(ty->getContext(), indexWidth), "prefix.index");
    Term j = enc.resize(indexSymbol, width, false);
    Term off = t.mul(enc.resize(j, bits, false), t.bv(bytes, bits));
    DenseMap<const Value *, Term> values;
    values[phi] = j;
    std::function<Term(const Value *)> rhs = [&](const Value *v) -> Term {
      if (auto found = values.find(v); found != values.end())
        return found->second;
      auto *i = dyn_cast<Instruction>(v);
      Term result;
      if (isa<ConstantInt, Argument>(v) || (i && !l->contains(i))) {
        result = enc.value(v);
      } else if (auto *load = dyn_cast_or_null<LoadInst>(i)) {
        auto *at = dyn_cast<GetElementPtrInst>(load->getPointerOperand());
        if (!load->isSimple() || load->getType() != ty || !at ||
            at->getNumIndices() != 1 ||
            !l->isLoopInvariant(at->getPointerOperand()))
          return {};
        const Value *index = at->getOperand(1);
        if (isa<TruncInst, SExtInst, ZExtInst>(index))
          index = cast<Instruction>(index)->getOperand(0);
        if (index != phi)
          return {};
        Term p = prefixRoot(at->getPointerOperand());
        if (!mem.prefixObject(snapshot, p, bytes))
          return {};
        result = mem.load(snapshot, mem.ptr(mem.object(p), off), ty);
      } else if (i && (i->getOpcode() == Instruction::Add ||
                       i->getOpcode() == Instruction::Sub ||
                       i->getOpcode() == Instruction::Mul)) {
        Term x = rhs(i->getOperand(0)), y = rhs(i->getOperand(1));
        if (!x || !y)
          return {};
        result = i->getOpcode() == Instruction::Add ? t.add(x, y)
               : i->getOpcode() == Instruction::Sub ? t.sub(x, y) : t.mul(x, y);
      } else {
        return {};
      }
      values[v] = result;
      return result;
    };
    // A masked nondeterministic store has no single expected value. AND
    // proposes an unsigned upper bound, OR a lower bound. Clamp independent
    // fresh elements to that interval for the hypothesis. Every admissible
    // array is a fixed point of this mapping.
    Term limit, value;
    bool upper = false;
    if (auto *op = dyn_cast<BinaryOperator>(store->getValueOperand());
        op && (op->getOpcode() == Instruction::And || op->getOpcode() == Instruction::Or))
      if (auto *mask = dyn_cast<ConstantInt>(op->getOperand(1))) {
        upper = op->getOpcode() == Instruction::And;
        Term c = t.bv(mask->getValue());
        // Retain the exact relation when possible (e.g. i % 2 becomes i & 1).
        if (Term x = rhs(op->getOperand(0)))
          value = upper ? t.bvand(x, c) : t.bvor(x, c);
        else
          limit = c;
      }
    if (!limit && !value)
      value = rhs(store->getValueOperand());
    // A consumer's predicate also applies when no precise RHS exists.
    // Clamping to a member of the proposed range represents every array
    // satisfying it. Reads at other indices (including a predecessor) see
    // the same array with the same domain guard.
    std::optional<ConstantRange> goal;
    Term first = lo;
    const auto &property = it->elementGoal;
    if (property && ((!limit && !value) || property->multipleWriters)) {
      // A single RHS cannot describe alternative writers.
      if (property->equalsIndex) {
        limit = {};
        value = enc.resize(j, bytes * 8, false);
      } else {
        value = {};
        goal = property->range;
        limit = t.bv(goal->getLower());
        // A predecessor can read the seed before lo. The entry obligation
        // must prove its property from the actual initial memory.
        if (property->includeSeed)
          first = t.bv(0, width);
      }
    }
    if (!limit && !value)
      return {};
    if (value)
      value = t.pointwisePolynomial(value);
    auto allowed = [&t = t, upper, limit, goal](Term x) {
      if (goal)
        return candidateInRange(t, x, *goal);
      return upper ? t.ule(x, limit) : t.ule(limit, x);
    };

    // No signed counter wrap or address truncation within the prefix.
    unsigned capacity = bits - Log2_32(bytes);
    APInt maximum = APInt::getSignedMaxValue(width);
    if (capacity < width - 1)
      maximum = APInt::getOneBitSet(width, capacity);
    auto bounds = [this, lo, maximum](Term cur) {
      return t.land(t.ule(lo, cur), t.ule(cur, t.bv(maximum)));
    };
    auto expected = [=, this](Term cur) {
      memory::State state = snapshot;
      mem.summarise(state, base, bytes, ty, enc.resize(cur, bits, false),
                    [&t = t, indexSymbol, indexWidth, lo, value, bits, width](const Term &n) {
        Term index = width < bits ? t.extract(n, width - 1, 0)
                   : width > bits ? t.zext(n, width - bits) : n;
        return std::make_pair(t.ule(lo, index), t.substitute(value, indexSymbol, t.extract(index, indexWidth - 1, 0)));
      });
      return state;
    };
    size_t n = it - list.begin();
    Term offset = enc.fresh(IntegerType::get(ty->getContext(), bits), "prefix.offset");
    auto holdsAt = [=, this](Arrival &a) {
      Term cur = a.phiValues.front();
      Term holds;
      if (limit) {
        Term in = t.land(t.ule(first, j), t.ult(j, cur));
        auto context = mem.getContext();
        mem.setContext(a.guard);
        auto copy = a.mem;
        Term x = mem.load(copy, mem.ptr(mem.object(base), off), ty);
        mem.setContext(context);
        holds = t.lor(t.lnot(in), allowed(x));
      } else {
        auto state = expected(cur);
        holds = mem.prefixData(a.mem, state, base, offset);
      }
      return t.land(bounds(cur), holds);
    };
    auto check = [=, this](SmallVectorImpl<Arrival> &arrivals) {
      Term bad = t.boolean(false);
      for (Arrival &a : arrivals)
        bad = t.lor(bad, t.land(a.guard, t.lnot(holdsAt(a))));
      auto &cs = *opts.candidates;
      cs.checks.resize(cs.list.size(), SIZE_MAX);
      bool was = std::exchange(assumingIteration, false);
      cs.checks[n] = claimCandidate(loopLocation(l), "written prefix", bad, cs.list[n], l);
      assumingIteration = was;
    };
    check(entry);
    Term cur = pre.phiValues.front();
    auto state = limit ? pre.mem : expected(cur);
    if (limit) {
      Term data = t.symbol("prefix.data#" + std::to_string(prefixCount++),
                           s.mkArraySort(s.mkBVSort(bits), s.mkBVSort(bytes * 8)));
      mem.summarise(state, base, bytes, ty, enc.resize(cur, bits, false),
                    [&t = t, data, allowed, limit, lower = enc.resize(first, bits, false)](Term n) {
        Term x = t.select(data, n);
        return std::make_pair(t.ule(lower, n), t.ite(allowed(x), x, limit));
      });
    }
    pre.guard = t.land(pre.guard, bounds(cur));
    mem.prefixData(pre.mem, state, base);
    claim = {holdsAt, mem.advance(base, t.mul(enc.resize(lo, bits, false), t.bv(bytes, bits))),
             !limit};
    return check;
  }

  // This is an ordinary candidate obligation, like writtenPrefix. Ghost
  // arithmetic is exact for stores to a contiguous whole-element prefix;
  // it never asserts a relation between arbitrary memory and a scalar.
  BackedgeCheck predicateCount(const Frame &frame, FunctionInfo &fi, Loop *l,
                               SmallVectorImpl<Arrival> &entry, Arrival &pre) {
    if (!opts.induction || !opts.candidates || opts.uninitCheck || threads) return {};
    auto &list = opts.candidates->list;
    if (entry.empty()) return {};
    Term element, weight;
    auto it = find_if(list, [&](const auto &c) {
      if (c.header != l->getHeader() || !c.predicateCounter) return false;
      auto *ty = cast<StoreInst>(c.prefixStore)->getValueOperand()->getType();
      element = t.symbol("ghost.element#" + std::to_string(ty->getIntegerBitWidth()),
                         s.mkBVSort(ty->getIntegerBitWidth()));
      weight = foldWeight(*c.predicateFold, element);
      return bool(weight);
    });
    if (it == list.end()) return {};
    const auto &c = *it;
    auto *store = cast<StoreInst>(c.prefixStore);
    auto *gep = cast<GetElementPtrInst>(store->getPointerOperand());
    Type *ty = store->getValueOperand()->getType();
    unsigned bits = mem.pointerBits(), bytes = ty->getIntegerBitWidth()/8;
    unsigned iw = c.predicateIndex->getType()->getIntegerBitWidth();
    if (iw > bits) return {};
    auto position = [&](const PHINode *p) {
      unsigned n = 0;
      for (const auto &phi : l->getHeader()->phis()) {
        if (&phi == p) return n;
        ++n;
      }
      llvm_unreachable("candidate phi belongs to header");
    };
    unsigned ip = position(c.predicateIndex), cp = position(c.predicateCounter);
    Term base = enc.value(gep->getPointerOperand());
    if (!mem.prefixObject(pre.mem, base, bytes)) return {};
    auto end = [=, this](Term i) {
      return t.mul(enc.resize(i, bits, false), t.bv(bytes, bits));
    };
    // The index counts the visits to the header, so it never passes the
    // trip count. At the exit it then equals the count.
    ScalarEvolution &se = loopsFor(fi, *l->getHeader()->getParent()).scev();
    bindInputs(fi, l, se);
    const SCEV *count = se.getExitCount(l, l->getHeader());
    Term trips = isa<SCEVCouldNotCompute>(count) ? Term() : evaluate(frame, fi, count, l, {});
    auto range = [=, this](Term i) {
      Term fits = t.ule(enc.resize(i, bits, false),
                        t.bv(APInt::getMaxValue(bits).udiv(APInt(bits, bytes))));
      if (!trips)
        return fits;
      unsigned w = std::max(iw, trips.width());
      return t.land(fits, t.ule(enc.resize(i, w, false), enc.resize(trips, w, false)));
    };
    std::vector<uint64_t> owners;
    for (BasicBlock *bb : l->blocks())
      for (Instruction &inst : *bb)
        if (auto *w = dyn_cast<StoreInst>(&inst); w && w->isSimple() &&
            w->getValueOperand()->getType() == ty) {
          auto *at = dyn_cast<GetElementPtrInst>(w->getPointerOperand());
          Value *index = at && at->getNumIndices() == 1 ? at->getOperand(1) : nullptr;
          if (index && isa<SExtInst, ZExtInst>(index))
            index = cast<Instruction>(index)->getOperand(0);
          if (at && at->getPointerOperand() == gep->getPointerOperand() &&
              index == c.predicateIndex)
            owners.push_back(reinterpret_cast<uintptr_t>(w));
        }
    // The empty prefix is the only entry that can be created without an
    // existing count certificate. No uninitialized old element is counted.
    Term entryBad = t.boolean(false);
    for (auto &a : entry) {
      Term empty = t.land(t.eq(a.phiValues[ip], t.bv(0, iw)),
                         t.eq(a.phiValues[cp], t.bv(0, a.phiValues[cp].width())));
      entryBad = t.lor(entryBad, t.land(a.guard, t.lnot(empty)));
    }
    size_t n = it - list.begin();
    auto claim = [=, this](Term bad) {
      auto &cs = *opts.candidates;
      cs.checks.resize(cs.list.size(), SIZE_MAX);
      bool was = std::exchange(assumingIteration, false);
      cs.checks[n] = claimCandidate(loopLocation(l), "ghost predicate count", bad, cs.list[n], l);
      assumingIteration = was;
    };
    claim(entryBad);
    memory::State::PredicateCount g{c.id, base, end(pre.phiValues[ip]),
                                  pre.phiValues[cp], t.boolean(true), ty, owners,
                                  element, weight};
    g.refresh(pre.mem);
    pre.mem.predicateCounts.push_back(std::move(g));
    pre.guard = t.land(pre.guard, range(pre.phiValues[ip]));
    return [=, this](SmallVectorImpl<Arrival> &arrivals) {
      Term bad = t.boolean(false);
      for (auto &a : arrivals) {
        Term holds = t.boolean(false);
        for (const auto &g : a.mem.predicateCounts)
          if (g.id == c.id && g.matches(a.mem))
            holds = t.land(range(a.phiValues[ip]), t.land(g.valid,
                      t.land(t.eq(g.end, end(a.phiValues[ip])),
                             t.eq(g.count, a.phiValues[cp]))));
        bad = t.lor(bad, t.land(a.guard, t.lnot(holds)));
      }
      claim(bad);
    };
  }

  void induct(Frame &frame, FunctionInfo &fi, Loop *l, unsigned start, bool firstOnly = false) {
    BasicBlock *header = l->getHeader();
    auto in = frame.arrivals.find(header);
    if (in == frame.arrivals.end() || in->second.empty())
      return;
    checkInductionStorage(frame, l);
    BackedgeCheck prefix, bounds;
    if (!start) {
      auto arrivals = std::move(in->second);
      frame.arrivals.erase(in);
      candidates(l, fi, arrivals, true, false);
      Term guard = anyGuard(arrivals);
      memory::State st = merged(arrivals, guard);
      mem.setContext(guard);
      auto snapshot = st;
      auto pre = headerState(fi, l, st);
      // The arbitrary header assumes every active candidate below. For a
      // pointer-set hypothesis, enumerate its values with fresh choices
      // instead of selecting arbitrary bytes at a symbolic pointer and
      // constraining the address afterwards. Entry and preservation still
      // use the actual pointer. Rejecting a candidate rebuilds the step.
      if (opts.candidates)
        for (const auto &c : opts.candidates->list) {
          if (!c.pointer || c.objectsOnly || c.header != header || !isa<PHINode>(c.pointer))
            continue;
          auto *phi = cast<PHINode>(c.pointer);
          if (phi->getParent() != header || !c.addresses || c.addresses->empty())
            continue;
          Term choice = enc.value(c.addresses->back());
          for (auto *v : ArrayRef(*c.addresses).drop_back())
            choice = t.ite(enc.fresh(Type::getInt1Ty(header->getContext()), "pre.member"),
                           enc.value(v), choice);
          unsigned index = 0;
          for (auto &p : header->phis()) {
            if (&p == phi)
              break;
            ++index;
          }
          pre[index] = choice;
        }
      frame.arrivals[header].push_back({guard, pre, st, common(arrivals)});
      prefix = prefixes(frame, fi, l, arrivals, snapshot, frame.arrivals[header].front());
      bounds = entryBounds(l, fi, snapshot, frame.arrivals[header].front());
    }
    Transition iteration;
    bool simple = opts.simplePath && opts.property == Property::UnreachCall &&
                  !opts.inductionHeader && inductionInnerLoops.empty() &&
                  stack.size() == 1 && !opts.multiProperty;
    if (simple && !recurrentAudit) {
      DenseMap<Function *, bool> audited;
      recurrentAudit = recurrentFunction(*stack.front(), audited) &&
                       ir::recurrentMemory(*stack.front(), audited, true, recurrentPlan);
    }
    // Also disables optimisations that assume an iteration starts at entry.
    iterating = &iteration;
    for (unsigned i = start; i <= opts.induction; ++i) {
      if (!frame.arrivals[header].empty()) checkInductionStorage(frame, l);
      // Retain the hypotheses and havoc, but replay this checked iteration as
      // a hypothesis at the next bound. The ordinary checkpoint machinery
      // restores its checks, bindings, memory and trace before that replay.
      if (!opts.inductionHeader && i == opts.induction &&
          canCheckpoint(anyGuard(frame.arrivals[header])))
        checkpoint(frame, l, i);
      candidates(l, fi, frame.arrivals[header], i == 1, true);
      // A shortest path to an error cannot repeat a header state. Splice
      // out the cycle and choose the same remaining nondeterministic inputs.
      // Keep candidate preservation above unconditional on distinctness.
      // The checkpoint precedes this visit, so replay compares against
      // exactly the earlier snapshots, never against itself.
      if (simple && *recurrentAudit) {
        auto &arrivals = frame.arrivals[header];
        std::vector<Term> equalities;
        recurrentVisit(frame, l, i, arrivals, &equalities);
        Term distinct = t.boolean(true);
        for (Term repeats : equalities)
          distinct = t.land(distinct, t.lnot(repeats));
        for (Arrival &a : arrivals)
          a.guard = t.land(a.guard, distinct);
      }
      assumingIteration = i < opts.induction;
      assumedViolations = t.boolean(false);
      size_t depth = callStack.size();
      region(frame, fi, l);
      drive(frame, l, depth);
      // Walk exits now, including assertion-failure blocks outside LoopInfo
      // and code after the loop. Their checks belong to this iteration too.
      // Keep the back edge aside while walking the function's suffix.
      SmallVector<Arrival, 2> back = std::move(frame.arrivals[header]);
      frame.arrivals.erase(header);
      if (!i && bounds)
        bounds(back);
      if (!i && prefix)
        prefix(back);
      size_t returns = frame.returns.size();
      region(frame, fi, nullptr, header);
      drive(frame, nullptr, depth);
      if (assumingIteration) {
        if (opts.induction == 1 && opts.candidateTransition)
          opts.candidateTransition->violation = assumedViolations;
        for (Arrival &a : back)
          a.guard = t.land(a.guard, t.lnot(assumedViolations));
        // A path that leaves the loop in an assumed iteration ends where its
        // function returns: the code after the call, in a loop in a callee,
        // would otherwise check what this iteration only assumes.
        frame.returns.truncate(returns);
      }
      // No outer unwinding obligation: the final back edge ends the step.
      // Cuts in calls remain ordinary checks, even in assumed iterations.
      if (firstOnly || i == opts.induction || back.empty())
        break;
      frame.arrivals[header] = std::move(back);
    }
    assumingIteration = false;
    iterating = nullptr;
  }

  // Check early iterations from entry before the arbitrary-header step.
  // Inner abstraction needs this even without preceding sequential loops:
  // bounded BMC may not yet have reached the first inner loop's exit.
  // Retain this prefix; on resume the arbitrary-header obligation is rebuilt.
  void sequentialInduct(Frame &frame, FunctionInfo &fi, Loop *l, unsigned start) {
    BasicBlock *header = l->getHeader();
    if (!start) {
      inductionEntry = frame.arrivals[header];
      // A preceding loop's transition may have no path to this header.
      if (inductionEntry.empty())
        return;
    }
    checkingInduction = true;
    assumingIteration = false;
    Transition iteration;
    iterating = &iteration;
    // Coverage discharges only the exact visits. The arbitrary step
    // below still checks candidate initiation and preservation.
    unsigned visits = opts.coveredEntry ? 0 : opts.induction;
    for (unsigned i = start; i < visits; ++i) {
      if (frame.arrivals[header].empty())
        break;
      checkInductionStorage(frame, l);
      if (i + 1 == opts.induction && canCheckpoint(anyGuard(frame.arrivals[header])))
        checkpoint(frame, l, i);
      size_t depth = callStack.size();
      region(frame, fi, l);
      drive(frame, l, depth);
      auto back = std::move(frame.arrivals[header]);
      frame.arrivals.erase(header);
      region(frame, fi, nullptr, header);
      drive(frame, nullptr, depth);
      frame.arrivals[header] = std::move(back);
    }
    iterating = nullptr;
    frame.arrivals[header] = inductionEntry;
    enc.facts = common(inductionEntry);
    induct(frame, fi, l, 0);
  }

  // Include the cut itself. At bound one the backedge is often the only
  // observation different from the initializer. Never learn these hulls as
  // facts, since a later iteration may leave them.
  void observeRanges(Loop &loop, FunctionInfo &fi, MutableArrayRef<Arrival> arrivals) {
    auto *header = loop.getHeader();
    auto [it, inserted] = opts.witnessRanges->try_emplace(header);
    auto &ranges = it->second;
    if (inserted)
      ranges = analysis::witnessInputs(loop, fi.dt);
    for (Arrival &a : arrivals) {
      std::swap(enc.facts, a.facts);
      llvm::scope_exit restoreFacts([&] { std::swap(enc.facts, a.facts); });
      auto previous = mem.getContext();
      mem.setContext(a.guard);
      llvm::scope_exit restore([&] { mem.setContext(previous); });
      auto input = [&](const Value *v) {
        Term x;
        if (auto *g = dyn_cast<GlobalVariable>(v)) {
          memory::State st = a.mem;
          x = mem.load(st, mem.global(g), g->getValueType());
        } else if (auto *phi = dyn_cast<PHINode>(v); phi && phi->getParent() == header) {
          x = a.phiValues[std::distance(std::as_const(*header).begin(), phi->getIterator())];
        } else {
          x = std::as_const(enc).bound(v);
        }
        return x;
      };
      auto observed = [&](Term x, unsigned w) {
        if (!x || !x.isBV() || x.width() != w)
          return ConstantRange::getFull(w);
        auto r = t.range(x, [&](const Term &term) { return enc.known(enc.facts, term); });
        return r ? ConstantRange::getNonEmpty(APInt(w, r->lo), APInt(w, r->hi) + 1)
                 : ConstantRange::getFull(w);
      };
      DenseMap<const Value *, Term> values;
      for (auto &[v, hull] : ranges) {
        Term x = input(v);
        values[v] = x;
        hull = hull.unionWith(observed(x, hull.getBitWidth()), ConstantRange::Unsigned);
      }
      for (auto &difference : ranges.differences) {
        Term x = values.lookup(difference.left), y = values.lookup(difference.right);
        unsigned w = std::max(ranges.find(difference.left)->second.getBitWidth(),
                              ranges.find(difference.right)->second.getBitWidth());
        auto range = observed(x && y ? t.sub(enc.resize(x, w, false), enc.resize(y, w, false))
                                     : Term(), w);
        bool fresh = range.isSingleElement() && w <= 32
                         ? difference.singletons.insert((uint64_t(w) << 32) |
                                                        range.getLower().getZExtValue()).second
                         : difference.observed.insert({range.getLower(), range.getUpper()}).second;
        if (fresh) {
          difference.append(range);
          ++rangeObservations;
        }
      }
    }
  }

  // With no header phis or memory effects, every visit starts with the
  // same state. Fresh inputs can reproduce any later visit on the first.
  // Inspect defined callees too, including calls containing other loops.
  bool registerNest(Loop *l) {
    if (opts.property != Property::UnreachCall || threads || !opts.candidates)
      return false;
    SmallVector<BasicBlock *, 16> blocks(l->block_begin(), l->block_end());
    SmallPtrSet<Function *, 8> seen;
    bool nested = l->getParentLoop() || !l->getSubLoops().empty();
    while (!blocks.empty())
      for (Instruction &i : *blocks.pop_back_val()) {
        auto *call = dyn_cast<CallInst>(&i);
        if (!call) {
          if (isa<AllocaInst, CallBase>(i) || i.mayReadOrWriteMemory())
            return false;
          continue;
        }
        Function *f = ir::calledFunction(*call);
        if (!f || call->hasOperandBundles() || f->isVarArg())
          return false;
        if (f->getName() == "reach_error")
          continue;
        if (f->isDeclaration()) {
          if (!f->getName().starts_with("__VERIFIER_nondet_") ||
              !call->arg_empty() || !call->getType()->isIntegerTy())
            return false;
          continue;
        }
        if (call->getCalledFunction() != f || call->getFunctionType() != f->getFunctionType())
          return false;
        for (unsigned a = 0; a < call->arg_size(); ++a)
          if (!call->getArgOperand(a)->getType()->isIntegerTy())
            return false;
        if (!seen.insert(f).second)
          continue;
        nested |= !info(*f).li.empty();
        for (BasicBlock &bb : *f)
          blocks.push_back(&bb);
      }
    return nested;
  }

  // LoopInfo describes a static header. Its role in this walk also depends
  // on the active calls: the same header can be sequential here and nested
  // at another invocation. A caller suspended at a loop-body call keeps that
  // context until the callee returns, including through loop-free wrappers.
  bool innerInvocation(const Loop *l) {
    if (l->getParentLoop())
      return true;
    return llvm::any_of(callStack, [&](const Caller &caller) {
      CallBase *call = caller.state.call;
      return info(*call->getFunction()).li.getLoopFor(call->getParent()) != nullptr;
    });
  }

  // Exact state repetition returns to the ordinary schedule; it creates no
  // proof or assumed exit. Ordinary loads and stores are allowed only with
  // a matching memory snapshot. Exclude external observations/fresh choices.
  bool stateCycle(Loop *l) {
    if (threads || mutexOnly)
      return false;
    auto [cached, fresh] = stateCycles.try_emplace(l, false);
    if (!fresh)
      return cached->second;
    SmallVector<BasicBlock *, 16> blocks(l->block_begin(), l->block_end());
    SmallPtrSet<Function *, 8> functions;
    while (!blocks.empty())
      for (Instruction &inst : *blocks.pop_back_val()) {
        if (auto *call = dyn_cast<CallBase>(&inst)) {
          Function *f = ir::calledFunction(*call);
          if (!f)
            return false;
          if (!f->isDeclaration()) {
            if (functions.insert(f).second)
              for (BasicBlock &bb : *f)
                blocks.push_back(&bb);
            continue;
          }
          if (auto *intrinsic = dyn_cast<MemIntrinsic>(call); intrinsic && intrinsic->isVolatile())
            return false;
          StringRef name = f->getName();
          bool memory = name.starts_with("llvm.memcpy") || name.starts_with("llvm.memmove") ||
                        name.starts_with("llvm.memset") || name.starts_with("llvm.lifetime.") ||
                        is_contained<StringRef>({"memcpy", "memmove", "memset"}, name);
          bool check = is_contained<StringRef>({"reach_error", "__VERIFIER_error",
                                               "__VERIFIER_assert", "__VERIFIER_assume",
                                               "llvm.assume"}, name);
          if (name.starts_with("__VERIFIER_nondet_") ||
              (!memory && !check && call->mayHaveSideEffects()))
            return false;
        } else if (auto *load = dyn_cast<LoadInst>(&inst)) {
          if (load->isAtomic() || load->isVolatile())
            return false;
        } else if (auto *store = dyn_cast<StoreInst>(&inst)) {
          if (store->isAtomic() || store->isVolatile())
            return false;
        } else if (inst.mayReadOrWriteMemory() || isa<AllocaInst, FenceInst>(inst))
          return false;
      }
    cached->second = true;
    return true;
  }

  static bool sameCycleMemory(const memory::State &a, const memory::State &b) {
    // Repeated writes can rebuild trie paths without changing any byte.
    // Compare only changed subtrees, not the identity of their root nodes.
    auto same = []<class C>(const memory::Trie<C> &left, const memory::Trie<C> &right) {
      bool equal = true;
      memory::Trie<C>::diff(left, right, [&](auto, const C *, const C *) { equal = false; });
      return equal;
    };
    return a.data == b.data && a.prov == b.prov && same(a.known, b.known) &&
           same(a.separate, b.separate) && a.init == b.init &&
           same(a.knownInit, b.knownInit) && same(a.objInit, b.objInit) &&
           same(a.initFlushed, b.initFlushed) && a.dead == b.dead &&
           a.deadThrough == b.deadThrough && a.heapFreed == b.heapFreed;
  }

  bool stateless(Loop *l) {
    return l->getHeader()->phis().empty() && registerNest(l);
  }

  // Recomputing a constant displacement from the same frame argument or
  // storage object after waking preserves the address. A reloaded pointer
  // or a changing subscript would require a separate invariant.
  static Value *waitBase(Value *p) {
    while (auto *gep = dyn_cast<GEPOperator>(p)) {
      if (!gep->hasAllConstantIndices()) return nullptr;
      p = gep->getPointerOperand();
    }
    if (isa<GlobalVariable, Argument>(p)) return p;
    auto *local = dyn_cast<AllocaInst>(p);
    return local && local->isStaticAlloca() ? local : nullptr;
  }

  // A wrapper may construct a private deadline and check the return
  // value. Its calls must have no observable effect except the wait and
  // checks, and every return must follow the wait. One invocation then
  // covers every choice of timeout or spurious return, including errors.
  Value *transparentWaitMutex(Loop *l, CallBase &site) {
    // The direct wait has no deadline or wrapper assertions. Both
    // addresses still undergo ordinary synchronization admission.
    Function &callee = *site.getCalledFunction();
    if (threads && callee.getMetadata("vereda.linked.model") &&
        callee.getName() == "pthread_cond_wait" && site.arg_size() == 2)
      return waitBase(site.getArgOperand(0)) ? waitBase(site.getArgOperand(1)) : nullptr;
    // An argument derived from a fresh predicate read could change a
    // helper's assertion on a later failed test.
    for (Value *arg : site.args())
      if (!l->isLoopInvariant(arg))
        return nullptr;
    auto model = [](CallBase &call) {
      Function *f = call.getCalledFunction();
      return f && f->getMetadata("vereda.linked.model") &&
             (f->getName() == "pthread_cond_wait" || f->getName() == "pthread_cond_timedwait");
    };
    CallBase *wait = &site;
    if (!model(site)) {
      Function &f = *site.getCalledFunction();
      if (f.isDeclaration())
        return nullptr;
      wait = nullptr;
      for (Instruction &i : instructions(f)) {
        if (isa<ReturnInst, UncondBrInst, CondBrInst, ICmpInst, PHINode, CastInst, AllocaInst,
                GetElementPtrInst>(&i))
          continue;
        if (auto *store = dyn_cast<StoreInst>(&i)) {
          // IR preparation also marks possibly captured deadline stores
          // volatile. The SC walker still models private locals as ordinary
          // memory. A shared stack store would be observable at each wait.
          auto *a = dyn_cast<AllocaInst>(getUnderlyingObject(store->getPointerOperand()));
          if (store->isAtomic() || !a || sharedSites.contains(a))
            return nullptr;
          continue;
        }
        auto *call = dyn_cast<CallInst>(&i);
        if (!call || !call->getCalledFunction())
          return nullptr;
        Function &target = *call->getCalledFunction();
        if (call->isLifetimeStartOrEnd() &&
            isa<AllocaInst>(getUnderlyingObject(call->getArgOperand(0))))
          continue;
        if (target.isDeclaration() && (target.getName() == "reach_error" ||
                                       call->getMetadata("vereda.uninitialised")))
          continue;
        if (wait || !model(*call) || call->getParent() != &f.getEntryBlock())
          return nullptr;
        wait = call;
      }
      if (!wait || !info(f).li.empty())
        return nullptr;
    }
    auto actual = [&](unsigned n) -> GlobalVariable * {
      Value *arg = wait->getArgOperand(n);
      if (wait != &site)
        if (auto *formal = dyn_cast<Argument>(arg))
          arg = site.getArgOperand(formal->getArgNo());
      return dyn_cast<GlobalVariable>(arg);
    };
    return actual(0) ? actual(1) : nullptr;
  }

  // A probe may distinguish busy/free/busy/free across two failed
  // tests. Inspect the whole module independently of thread walk order.
  // Only direct probes on distinct global objects are disjoint. An
  // address-taken probe or an unresolved mutex may observe this lock.
  static bool hasMutexProbe(Module &module, Value *base) {
    auto *mutex = dyn_cast<GlobalVariable>(base);
    for (StringRef name : {"pthread_mutex_trylock", "pthread_mutex_timedlock"})
      if (auto *probe = module.getNamedValue(name))
        for (const Use &use : probe->uses()) {
          auto *call = dyn_cast<CallBase>(use.getUser());
          if (!call || !call->isCallee(&use) || call->arg_empty())
            return true;
          auto *other = dyn_cast<GlobalVariable>(call->getArgOperand(0));
          if (!mutex || !other || other == mutex || other->isDeclaration() || mutex->isDeclaration())
            return true;
        }
    return false;
  }

  // A deliberately syntactic certificate: all failing paths preserve memory
  // and header registers. Direct scalar globals have stable storage even when
  // another thread changes their values. No potentially failing body operation
  // is admitted unless its failure path preserves memory and lock ownership.
  unsigned noTraceReads(Loop *l, bool &observableAwait) {
    if (!l->getSubLoops().empty())
      return false;
    for (PHINode &phi : l->getHeader()->phis())
      for (unsigned n = 0; n < phi.getNumIncomingValues(); ++n)
        if (l->contains(phi.getIncomingBlock(n)) && phi.getIncomingValue(n) != &phi)
          return false;
    bool reads = false;
    BasicBlock *latch = l->getLoopLatch();
    bool readsInLatch = false, onlySCLoads = true, fields = false;
    SmallVector<CallBase *, 2> sync;
    AtomicCmpXchgInst *cas = nullptr;
    for (BasicBlock *bb : l->blocks())
      for (Instruction &i : *bb) {
        if (auto *load = dyn_cast<LoadInst>(&i)) {
          reads = true;
          onlySCLoads &= load->getOrdering() == AtomicOrdering::SequentiallyConsistent &&
                         load->getSyncScopeID() == SyncScope::System;
          readsInLatch |= bb == latch;
          auto *global = dyn_cast<GlobalVariable>(load->getPointerOperand());
          if (!global || !global->hasInitializer() ||
              !global->getValueType()->isIntegerTy() ||
              load->getType() != global->getValueType() ||
              !isa<ConstantInt>(global->getInitializer())) {
            if (!load->getType()->isIntegerTy() || !waitBase(load->getPointerOperand()))
              return false;
            fields = true;
          }
        } else if (auto *gep = dyn_cast<GetElementPtrInst>(&i)) {
          if (!waitBase(gep)) return 0;
          fields = true;
        } else if (auto *call = dyn_cast<CallBase>(&i)) {
          if (!call->use_empty() || !call->getCalledFunction() ||
              bb == l->getHeader() || bb != latch ||
              !isa<UncondBrInst>(bb->getTerminator()))
            return 0;
          sync.push_back(call);
        } else if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&i)) {
          auto *g = dyn_cast<GlobalVariable>(cx->getPointerOperand());
          if (cas || cx->isVolatile() || !g || !g->hasInitializer() ||
              !isa<ConstantInt>(g->getInitializer()) ||
              !g->getValueType()->isIntegerTy() ||
              cx->getCompareOperand()->getType() != g->getValueType())
            return 0;
          cas = cx;
          reads = true;
        } else if (auto *extract = dyn_cast<ExtractValueInst>(&i)) {
          if (!isa<AtomicCmpXchgInst>(extract->getAggregateOperand()) ||
              extract->getNumIndices() != 1 || *extract->idx_begin() != 1)
            return 0;
        } else if (auto *bin = dyn_cast<BinaryOperator>(&i)) {
          if (!bin->getType()->isIntegerTy() ||
              !is_contained({Instruction::And, Instruction::Or, Instruction::Xor},
                            bin->getOpcode()))
            return false;
        } else if (!isa<PHINode, ICmpInst, UncondBrInst, CondBrInst, CastInst, FreezeInst>(&i)) {
          return false;
        }
      }
    // Only a condition wait retains the complete predicate recheck.
    if (fields && (!threads || sync.size() != 1))
      return 0;
    // For a read-only SC poll, the first traversal keeps every
    // short-circuit exit and the schedule between its loads. A failed
    // traversal changes no state, so other threads can take the same
    // steps before the retained test. A CAS still needs its success
    // edge to leave directly from the header.
    if (sync.empty() && l->getExitingBlock() != l->getHeader() &&
        !(threads && reads && onlySCLoads && !cas))
      return 0;
    if (cas) {
      auto *br = dyn_cast<CondBrInst>(l->getHeader()->getTerminator());
      auto *success = br ? dyn_cast<ExtractValueInst>(br->getCondition()) : nullptr;
      if (!success || success->getAggregateOperand() != cas ||
          l->contains(br->getSuccessor(0)) || !l->contains(br->getSuccessor(1)))
        return 0;
    }
    if (!sync.empty()) {
      // A recursive unlock need not release the mutex, and an
      // error-checking unlock can fail. Walk these loops normally.
      if (cas || readsInLatch || sync.front()->getModule()->getFunction("pthread_mutexattr_settype")) return 0;
      auto name = [](CallBase *c) { return c->getCalledFunction()->getName(); };
      Value *mutex = nullptr;
      if (sync.size() == 1)
        mutex = transparentWaitMutex(l, *sync[0]);
      else if (sync.size() == 2 && name(sync[0]) == "pthread_mutex_unlock" &&
               name(sync[1]) == "pthread_mutex_lock" && !sync[0]->arg_empty() &&
               !sync[1]->arg_empty() && sync[0]->getArgOperand(0) == sync[1]->getArgOperand(0))
        mutex = dyn_cast<GlobalVariable>(sync[0]->getArgOperand(0));
      if (!mutex || !reads)
        return 0;
      observableAwait = hasMutexProbe(*sync[0]->getModule(), mutex);
      return 2;
    }
    return reads ? 1 : 0;
  }

  // The syntactic read check depends on this walk's thread mode.
  struct LoopFacts {
    bool closed = false, observable = false;
    std::optional<unsigned> reads;
  };
  DenseMap<const Loop *, LoopFacts> loopFacts;

  bool staticallyClosed(Loop *l) {
    // If every CFG exit is statically untaken, this loop cannot finish,
    // regardless of changing registers, memory, or call results. Extra
    // folding cannot complete it; keep the ordinary bound schedule, which
    // still visits its checks and effects. Unlike endless(), this does not
    // discard the path and therefore needs no audit of the body.
    for (BasicBlock *bb : l->blocks()) {
      for (BasicBlock *succ : successors(bb)) {
        if (l->contains(succ))
          continue;
        auto *br = dyn_cast<CondBrInst>(bb->getTerminator());
        Constant *condition = br ? dyn_cast<Constant>(br->getCondition()) : nullptr;
        if (br && !condition)
          if (auto *inst = dyn_cast<Instruction>(br->getCondition()))
            condition = ConstantFoldInstruction(inst, mem.layout());
        auto *c = dyn_cast_or_null<ConstantInt>(condition);
        if (!c || !l->contains(br->getSuccessor(c->isZero())))
          return false;
      }
    }
    return true;
  }

  void loop(Frame &frame, FunctionInfo &fi, Loop *l, unsigned start = 0) {
    BasicBlock *header = l->getHeader();
    if (opts.reachedHeaders && !start && !summary && !iterating) {
      Term guard = anyGuard(frame.arrivals[header]);
      auto [it, inserted] = opts.reachedHeaders->try_emplace(header, guard);
      if (!inserted)
        it->second = t.lor(it->second, guard);
    }
    bool selected = opts.induction && l == inductionLoop && !innerInvocation(l) &&
        (opts.inductionPath.empty() ||
         llvm::equal(opts.inductionPath, map_range(reverse(callStack),
             [](const Caller &caller) { return caller.state.call; })));
    if (opts.inductionHeader && !start &&
        (exactNest || (!checkingInduction && !innerInvocation(l)))) {
      // Prefer the exact joint exit state for filtered, short
      // finite loops. SCEV only budgets this work. Every back edge must
      // disappear under ordinary guarded execution.
      uint64_t work = 0;
      uint64_t limit = boundedBackedges(fi, l, SmallConstantLoop, work);
      // The base case ran this loop and its children to their ends from
      // the same exact prefix. It passes its bound only for a count SCEV
      // knows, so the larger of the two serves here.
      uint64_t finished = finishedNest;
      if (opts.finishedBounds)
        if (auto it = opts.finishedBounds->find(header); it != opts.finishedBounds->end())
          finished = it->second;
      if (!limit && finished) {
        limit = finished;
        if (auto *n = dyn_cast<SCEVConstant>(loopsFor(fi, *header->getParent())
                                                 .scev().getConstantMaxBackedgeTakenCount(l)))
          limit = std::max(limit, n->getAPInt().getLimitedValue());
      }
      // The base still visits the original checks and records witness
      // inputs. The induction prefix only needs the completed effect.
      if (!selected && !checkingInduction && !innerInvocation(l) &&
          opts.induction && opts.summarise && !opts.uninitCheck &&
          !opts.inputProbe && opts.cycleInputs.empty()) {
        auto domain = loopsFor(fi, *header->getParent()).writerDomain(l);
        // A filtered summary can admit extra values at an index where
        // its replacement tuple fails the assumption. Keep the exact
        // joint state whenever the original replay can construct it.
        if (domain && !(limit && domain->effect.filtered) &&
            summarise(frame, fi, l, start, false, nullptr, &*domain))
          return;
      }
      if (limit) {
        if (selected) {
          checkingInduction = true;
          assumingIteration = false;
        }
        bool outer = std::exchange(exactNest, true);
        uint64_t outerFinished = std::exchange(finishedNest, finished);
        size_t depth = callStack.size();
        for (uint64_t i = 0; !frame.arrivals[header].empty(); ++i) {
          checkInductionStorage(frame, l);
          if (i > limit)
            throw Unsupported("finite induction loop still has a back edge");
          if (selected)
            candidates(l, fi, frame.arrivals[header], true, false);
          region(frame, fi, l);
          drive(frame, l, depth);
        }
        exactNest = outer;
        finishedNest = outerFinished;
        return;
      }
    }
    // A completed prefix feeds the selected header. A nested loop feeds
    // the rest of its enclosing iteration. Leave later sequential loops
    // to their own steps instead of replaying them at every selected exit.
    // Only a read-only fold can replace the selected obligation itself.
    bool writer = opts.induction && opts.summarise && !selected &&
                  (!checkingInduction || innerInvocation(l));
    // A constant written-prefix candidate already supplies the writer's
    // pointwise value at its exit. Keep its ordinary transition so that
    // candidate preservation is checked, rather than replacing it with a
    // second array encoding of the same constant stores.
    if (writer && !innerInvocation(l) && opts.candidates &&
        any_of(headerIndices(header), [&](size_t n) {
          const auto &c = opts.candidates->list[n];
          auto *store = dyn_cast_or_null<StoreInst>(c.prefixStore);
          return store && isa<ConstantInt>(store->getValueOperand());
        }))
      writer = false;
    if (opts.induction && !start && !opts.uninitCheck && (!iterating || writer) &&
        !getOptionalIntLoopAttribute(l, "llvm.loop.unroll.count") &&
        !getBooleanLoopAttribute(l, "llvm.loop.unroll.enable")) {
      const auto *candidate = loopsFor(fi, *header->getParent()).summary(l);
      if (candidate && ((!iterating && candidate->fold) || (writer && candidate->element))) {
        bool wasChecking = checkingInduction, wasAssuming = assumingIteration;
        // The selected loop and its suffix are obligations. Leaving the
        // prefix's assumption mode active would assume the final assertion.
        if (selected) {
          checkingInduction = true;
          assumingIteration = false;
        }
        if (summarise(frame, fi, l, start, selected)) {
          uncheckedCandidates(l);
          return;
        }
        checkingInduction = wasChecking;
        assumingIteration = wasAssuming;
      }
    }
    // Other invocations of the same IR loop are ordinary sequential loops.
    // Their exits feed the selected call, or end the path after its step.
    if (selected) {
      if (stateless(l)) {
        if (frame.arrivals[header].empty())
          return;
        checkingInduction = true;
        assumingIteration = false;
        candidates(l, fi, frame.arrivals[header], true, false);
        Transition iteration;
        iterating = &iteration;
        size_t depth = callStack.size();
        region(frame, fi, l);
        drive(frame, l, depth);
        frame.arrivals.erase(header);
        iterating = nullptr;
        return;
      }
      // Even an assumed outer visit checks the inner transition. Its first
      // arbitrary visit is therefore a necessary part of the full retry.
      if (opts.inductInner && opts.partialInner && registerNest(l)) {
        *opts.partialInner = true;
        checkingInduction = true;
        induct(frame, fi, l, 0, /*firstOnly=*/true);
        return;
      }
      if (opts.inductionHeader || !opts.abstractInner.empty())
        sequentialInduct(frame, fi, l, start);
      else
        induct(frame, fi, l, start);
      return;
    }
    // Every child is itself a separate termination obligation. For its
    // effect on this rank, cover every finite exit, including those after
    // arbitrarily many iterations. Never take a truncated unrolling.
    if (rankingLoop && rankingLoop->contains(l) && l != rankingLoop) {
      innerTransition(frame, fi, l);
      return;
    }
    if (opts.induction && innerInvocation(l) &&
        is_contained(opts.abstractInner, header)) {
      innerTransition(frame, fi, l);
      return;
    }
    if (opts.inductionHeader && !innerInvocation(l)) {
      if (checkingInduction) {
        frame.arrivals.erase(header);
        return;
      }
      // In an overflow step a preceding allocation loop can supply the
      // selected loop's data. Keep its generations distinct by executing
      // the prefix below. Any open back edge remains a mandatory claim
      // even while preceding safety properties are assumed.
      if (opts.property != Property::NoOverflow || !opts.unwindingAssertions ||
          headerEffects(fi, l).sites.empty()) {
        std::vector<Transition> out;
        transitions = &out;
        transition(frame, fi, l);
        transitions = nullptr;
        return;
      }
    }
    if (header == iterated) {
      transition(frame, fi, l);
      return;
    }
    // The paths that reach an endless loop end there, as at unreachable,
    // and its header keeps the IR, debug info and loop numbers as they were.
    // Under termination such a path is the violation, so the loop unrolls
    // and the bound's unwinding check reports it.
    if (opts.property != Property::Termination &&
        !(opts.induction && innerInvocation(l)) && !threads && endless(fi, l)) {
      frame.arrivals.erase(header);
      return;
    }
    // #pragma unroll N (ESBMC's __ESBMC_unroll(N - 1)) bounds the loop as
    // ESBMC's --unwindset does, over --unwindsetname and --unwind, and a bare
    // #pragma unroll lifts the bound; ESBMC unrolls such a loop, it does not
    // summarise it (#74). Not under --incremental-bmc (opts.pragmaBounds).
    std::optional<int> pragma;
    if (opts.pragmaBounds) {
      pragma = getOptionalIntLoopAttribute(l, "llvm.loop.unroll.count");
      if (!pragma && getBooleanLoopAttribute(l, "llvm.loop.unroll.enable"))
        pragma = 0;
    }
    uint64_t maxBackedges = 0;
    bool inner = opts.induction && innerInvocation(l);
    if (opts.maxBoundedUnroll && !start && (!opts.induction || inner)) {
      uint64_t work = 0;
      maxBackedges = boundedBackedges(fi, l, opts.maxBoundedUnroll, work);
    }
    // Only explicit header visits supply base candidate evidence.
    bool baseCandidates = !opts.induction && opts.candidates &&
        !headerIndices(header).empty();
    bool deferredNondetSummary = false;
    if (!pragma && opts.summarise && !opts.uninitCheck && !opts.induction &&
        summarise(frame, fi, l, start, /*selected=*/false, &deferredNondetSummary)) {
      uncheckedCandidates(l);
      return;
    }
    auto [cached, fresh] = loopFacts.try_emplace(l);
    auto &facts = cached->second;
    if (fresh)
      facts.closed = staticallyClosed(l);
    bool closed = facts.closed;
    unsigned awaitReads = 0;
    bool observableAwait = false;
    if (!opts.deadlockCheck && !opts.induction && !summary && !iterating) {
      if (!facts.reads)
        facts.reads = noTraceReads(l, facts.observable);
      awaitReads = *facts.reads;
      observableAwait = facts.observable;
    }
    unsigned number = fi.loopNumber.lookup(l);
    auto set = opts.loopBounds.find(
        {ir::functionAt(l->getStartLoc(), header->getParent()->getName()).str(), number});
    unsigned unwind = pragma                         ? *pragma
                      : set != opts.loopBounds.end() ? set->second
                                                     : opts.unwind;
    // When SCEV knows the loop takes its back edge a small constant number of
    // times, folding alone normally ends the unrolling; asking the solver on
    // each iteration up to that bound only wastes queries when the entry guard
    // is symbolic. Past the bound, unreachable() still runs in case folding
    // did not settle the exit condition.
    uint64_t knownBackedges = 0;
    bool setup = threads && opts.nextBound && workers.empty();
    bool allowExact = (incremental || setup) && !opts.induction && !closed && !pragma &&
                      set == opts.loopBounds.end() && (foldBudget || prefixBudget);
    if (!unwind || allowExact)
      if (auto *n = dyn_cast<SCEVConstant>(
              loopsFor(fi, *header->getParent()).scev().getBackedgeTakenCount(l)))
        if (n->getAPInt().ule(SmallConstantLoop))
          knownBackedges = n->getAPInt().getZExtValue();
    // A finite tail fitting the next scheduled window belongs to this step.
    // A maximum authorizes ordinary guarded execution, never an assumed exit.
    // Calls and nested cuts retain their ordinary checks and checkpoints.
    // Candidate-collecting bases cannot use this separate window.
    const SCEVConstant *finiteBackedges = nullptr;
    if (incremental && !opts.induction && !opts.candidates && !closed && !pragma &&
        set == opts.loopBounds.end())
      finiteBackedges = dyn_cast<SCEVConstant>(
          loopsFor(fi, *header->getParent()).scev().getConstantMaxBackedgeTakenCount(l));
    unsigned finiteWindow = opts.nextBound ? opts.nextBound(unwind) : 0;
    std::string locDisplay;
    if (opts.showIterations)
      locDisplay = loopLocation(l).display();
    // Retained storage can decline extensions, never ordinary scheduled rounds.
    // Normalize by the instructions actually visited in an iteration, including
    // its taken call paths, rather than every block of every possible callee.
    // Termination inputs are assumed UB-free (2026-12-07 policy), including
    // source UB erased by clang. The proof still rejects partial operations.
    bool recurrent = opts.property == Property::Termination && recurrentRegisters(l);
    bool cycleState = incremental && stateCycle(l);
    Term entryGuard = t.boolean(false);
    uint64_t nextQuery = 0;
    // A path a cut stops inside the body (an inner loop's or a callee's)
    // never takes the back edge either. A header no path reaches again then
    // says nothing about the loop finishing (#1658).
    // A call suspends loop() and resumes it at the next iteration. A cut
    // in the callee still belongs to this invocation of the enclosing loop.
    uint64_t cutsAtEntry = start ? frame.unrolled.lookup(l).cutsAtEntry : pathCuts;
    auto blockedAwait = [&](Term reached) {
      if (!threads && opts.property == Property::Termination) {
        static const char awaitClaim = 0;
        claim(checks::Property::NonTermination, loopLocation(l),
              "no-trace loop remains blocked", "", 0, reached, {l, &awaitClaim});
      }
    };
    for (unsigned i = start;; ++i) {
      auto it = frame.arrivals.find(header);
      if (it == frame.arrivals.end() || it->second.empty()) {
        // This iteration reached the cut after the last back edge vanished.
        // An unvisited loop (i == 0) supplies no completion evidence.
        if (i > 0 && unwind && i >= unwind && pathCuts == cutsAtEntry && opts.finishedLoops)
          opts.finishedLoops->insert(header);
        return;
      }
      if (opts.witnessRanges && !l->getParentLoop() && !summary && !iterating)
        observeRanges(*l, fi, it->second);
      if (baseCandidates)
        candidates(l, fi, it->second, true, false);
      if (recurrent)
        recurrentVisit(frame, l, i, it->second);
      if (i == start)
        entryGuard = anyGuard(it->second);
      if (i == 0) {
        uint64_t ownInstructions = frame.unrolled[l].instructions;
        frame.unrolled[l] = {entryGuard, openClaims, cutsAtEntry, t.symbolCount()};
        frame.unrolled[l].instructions = ownInstructions;
        frame.unrolled[l].storageAtEntry = retainedSize();
        frame.unrolled[l].instructionsAtHeader = frame.unrolled[l].instructions;
      } else if (frame.unrolled[l].extending || opts.inductionStorageStop) {
        auto &progress = frame.unrolled[l];
        progress.maxIterationInstructions = std::max(progress.maxIterationInstructions,
            progress.instructions - progress.instructionsAtHeader);
        progress.instructionsAtHeader = progress.instructions;
      }
      if (cycleState && i >= unwind && (!prefixBudget || i >= opts.maxBoundedUnroll) &&
          it->second.size() == 1) {
        auto &progress = frame.unrolled[l];
        const Arrival &arrival = it->second.front();
        if (progress.cycleGuard && progress.cycleSymbols == t.symbolCount()) {
          progress.cycles |= progress.cycleGuard == arrival.guard &&
                             progress.cyclePhis == arrival.phiValues &&
                             sameCycleMemory(*progress.cycleMemory, arrival.mem);
          ++progress.cycleSpan;
        }
        // Brent's power-of-two checkpoints detect an exact state cycle
        // with one snapshot, without retaining every concrete iteration.
        if (!progress.cycleGuard || progress.cycleSymbols != t.symbolCount() ||
            progress.cycleSpan == progress.cyclePower) {
          if (progress.cycleGuard && progress.cycleSymbols == t.symbolCount())
            progress.cyclePower *= 2;
          else
            progress.cyclePower = 1;
          progress.cycleGuard = arrival.guard;
          progress.cyclePhis = arrival.phiValues;
          progress.cycleMemory = arrival.mem;
          progress.cycleSymbols = t.symbolCount();
          progress.cycleSpan = 0;
        }
      }
      if (i == 1 && awaitReads == 2 && !observableAwait) {
        // Header registers and lock ownership are restored, but shared
        // reads must be fresh. Replay the entire predicate in CFG order,
        // retaining every exit, including short-circuit exits. Only the
        // unique latch performs synchronization. A path back to it can
        // remain blocked or defer this wakeup until the last successful
        // test, with the same environment prefix while unlocked.
        frame.iteration[l] = i;
        BasicBlock *latch = l->getLoopLatch();
        for (BasicBlock *bb : fi.regionBlocks.find(l)->second)
          if (bb != latch)
            block(frame, *bb);
        blockedAwait(anyGuard(frame.arrivals[latch]));
        frame.arrivals.erase(latch);
        return;
      }
      if (i > 0) {
        Term reached = anyGuard(it->second);
        frame.unrolled[l].extending = false;
        bool storageAvailable = false;
        if (unwind && i >= unwind && foldBudget) {
          const uint64_t retained = retainedSize();
          const auto &progress = frame.unrolled[l];
          const uint64_t storageLimit = storageAllowance(progress.maxIterationInstructions);
          if (!storageWindow) storageWindow = retained;
          storageWindowInstructions = std::max(storageWindowInstructions,
                                               progress.maxIterationInstructions);
          const bool windowAvailable = retained <= *storageWindow ||
              retained - *storageWindow < storageAllowance(storageWindowInstructions);
          storageAvailable = windowAvailable &&
              (retained <= progress.storageAtEntry || retained - progress.storageAtEntry < storageLimit);
        }
        if (opts.induction)
          checkInductionStorage(frame, l);
        if (observableAwait && i >= awaitReads && i >= unwind) {
          // Keep the recheck and its real release/reacquisition, including
          // any counterexamples in that prefix. Further cycles are visible,
          // so a reachable continuation must prevent a safety proof.
          unwound(Unwound::Loop, number, loopLocation(l), reached, l, true);
          it->second.clear();
          return;
        }
        if (!observableAwait && awaitReads && i >= awaitReads) {
          // The first visit retains the load checks and every finite exit.
          // A failed visit has no effects, so additional failed visits cannot
          // enable a new safety violation. In a sequential program the same
          // state repeats forever; concurrency permits this thread to block.
          blockedAwait(reached);
          it->second.clear();
          return;
        }
        if (!awaitReads && i == 1 && stateless(l)) {
          // Keep the reachable cut. This reduction cannot discharge an
          // unwinding assertion or certify a finite trip count.
          unwound(Unwound::Loop, number, loopLocation(l), reached, l);
          it->second.clear();
          return;
        }
        // Folded iterations remain exact beyond the scheduled bound. Charge
        // new nonconstant expressions and symbols, rather than iterations:
        // constant computation can finish without enlarging the formula.
        // Explicit per-loop bounds remain hard caps.
        auto &progress = frame.unrolled.find(l)->second;
        bool prefixFold = incremental && !closed && set == opts.loopBounds.end() &&
                          prefixBudget && i < opts.maxBoundedUnroll &&
                          reached == progress.entered && !deferredNondetSummary &&
                          (!threads || !progress.symbolicControl) &&
                          openClaims == progress.claimsBefore;
        if (opts.induction)
          prefixFold &= inner && i <= maxBackedges;
        bool prefixExact = allowExact && prefixBudget && pathCuts == cutsAtEntry &&
            (setup ? workers.empty() : t.symbolCount() == progress.symbolsAtEntry) &&
            i <= knownBackedges && knownBackedges < opts.maxBoundedUnroll &&
            knownBackedges - i < prefixBudget;
        const bool prefix = prefixFold || prefixExact;
        bool folded = incremental && !closed && set == opts.loopBounds.end() &&
                      foldBudget && !opaquePublicAddress && storageAvailable &&
                      !deferredNondetSummary && !progress.cycles &&
                      (!opts.checkedLassoCandidates || opts.checkedLassoCandidates->empty()) &&
                      !progress.symbolicExit && !progress.symbolicControl &&
                      openClaims == progress.claimsBefore;
        // A folded inner visit keeps the exact entry state and all effects.
        // Never extend the induction hypothesis or assume a loop finishes.
        // A symbolic exit retains the ordinary schedule even when path facts
        // settle it on later visits. Open claims also stop the extension.
        if (opts.induction)
          folded &= inner && i <= maxBackedges;
        // Keep every check and path guard, even when an assertion aborts.
        // Rounds inside the finite window do not use the folding allowance.
        // Include the final header test. This uses the driver's existing
        // next bound, not a separate loop-size or shared-work allowance.
        bool guarded = finiteBackedges && finiteWindow &&
                       finiteBackedges->getAPInt().uge(i) &&
                       finiteBackedges->getAPInt().ult(finiteWindow);
        // A small exact count permits extension despite symbolic checks or
        // a changed guard, subject to both resource allowances. Keep each round,
        // including its checks, and cut normally if nested work exhausts it.
        // A nested cut can become a suffix summary on resume at a larger
        // bound. Keep its checkpoint. With fresh symbolic inputs each round
        // the search space can grow with the count, so keep the normal
        // bound schedule and give induction a chance to run.
        // Before publication a small setup loop can force every worker
        // loop to start at a deep bound. Keep all SC events and checks
        // even when they introduce symbols. Stop extending as soon as a
        // worker is created, including by a nested call.
        bool exact = allowExact && pathCuts == cutsAtEntry &&
                     (setup ? workers.empty() : t.symbolCount() == progress.symbolsAtEntry) &&
                     i <= knownBackedges && knownBackedges < opts.maxBoundedUnroll &&
                     foldBudget && !opaquePublicAddress && storageAvailable;
        folded |= prefixFold;
        exact |= prefixExact;
        if (unwind && i >= unwind && (folded || exact) && !guarded) {
          if (onFold)
            onFold(i);
          // Main's prefix remains available even after growth is exhausted,
          // but its terms must consume the later allowance: discarding them
          // would grant a second growing prefix after main would stop.
          if (prefix)
            --prefixBudget;
          // Include scalar observations since the last extension and logical
          // state carried at this back edge, rather than byte-array lowering.
          // New dependencies are traversed once across nested extensions.
          size_t cost = pendingGrowth + t.symbolCount() - chargedSymbols;
          pendingGrowth = 0;
          chargedSymbols = t.symbolCount();
          if (cost < foldBudget)
            cost += enc.chargeGrowth(reached, growthTerms, foldBudget - cost);
          for (const Arrival &arrival : it->second)
            for (Term value : arrival.phiValues)
              if (cost < foldBudget)
                cost += enc.chargeGrowth(value, growthTerms, foldBudget - cost);
          foldBudget -= std::min(size_t(foldBudget), cost);
          progress.extending = true;
          frame.metered = true;
          if (!progress.growthSeeded) {
            // Existing state is the baseline when observation first starts.
            progress.growthSeeded = true;
            enc.chargeGrowth(reached, growthTerms, foldBudget);
            for (const Arrival &arrival : it->second)
              for (Term value : arrival.phiValues)
                enc.chargeGrowth(value, growthTerms, foldBudget);
          }
        }
        if (!awaitReads && ((unwind && i >= unwind && !folded && !exact && !guarded) ||
            (!unwind && conditionWaitLoops.contains(l)))) {
          if (!threads && iterateRest(frame, fi, l, i)) {
            uncheckedCandidates(l);
            return;
          }
          if (BasicBlock *body = incremental ? testedBody(l) : nullptr) {
            // Save the state before the header: a deeper bound replays it
            // from the same memory and bindings. At this bound its exit paths
            // and effects remain, but region() cuts the test continuation.
            // The marker stays in the frame across suspended test calls.
            bool checkpointed = canCheckpoint(reached);
            if (checkpointed)
              checkpoint(frame, l, i, nullptr, reached);
            else if (!stopped && !t.isFalse(reached))
              truncatedInner = true;
            frame.iteration[l] = i;
            frame.cutAfterTests[l] = {body, checkpointed};
            block(frame, *header);
            if (pendingCall || (stopped && stopped->immediate))
              return;
            region(frame, fi, l, header);
            return;
          }
          size_t beforeChecks = checks.size(), beforeTrace = trace.size();
          bool checkpointable = canCheckpoint(reached);
          bool immediateCheckpoint = checkpointable && stack.size() == 1 &&
                                     frame.arrivals.size() == 1 &&
                                     frame.returns.empty() && t.isTrue(reached);
          // Snapshot before unwound() when the suffix still needs to run (symbolic
          // exits, early returns, or sibling arrivals): the next bound rolls back
          // the suffix and extends this loop from iteration i.
          if (checkpointable && !immediateCheckpoint) {
            checkpoint(frame, l, i);
          } else if (!checkpointable && !stopped && !t.isFalse(reached)) {
            truncatedInner = true;
          }
          if (t.isFalse(reached) && pathCuts == cutsAtEntry && opts.finishedLoops)
            opts.finishedLoops->insert(header);
          uint64_t cutsBefore = pathCuts;
          unwound(Unwound::Loop, number, loopLocation(l), reached, l);
          // Even when the loop has symbolic early exits, a constant SCEV max
          // backedge-taken count bounds how far incremental BMC needs to grow
          // k, allowing exponential doubling instead of stepping linearly.
          boundUnwinding(fi, l);
          // Fast path: nothing after this prefix is reachable yet.
          if (immediateCheckpoint && checks.size() == beforeChecks + 1) {
            Stopped cp;
            cp.frame = std::move(frame);
            cp.loop = l;
            cp.iteration = i;
            cp.pathCuts = cutsBefore;
            cp.checks = beforeChecks;
            cp.trace = beforeTrace;
            cp.violated.reserve(beforeChecks);
            for (size_t j = 0; j < beforeChecks; ++j)
              cp.violated.push_back(checks[j].violated);
            cp.immediate = true;
            stopped = std::move(cp);
            return;
          }
          // No checkpoint was saved: the loop's unwinding claim already existed,
          // so a deeper bound cannot resume here and must walk afresh.
          if (immediateCheckpoint)
            truncatedInner = true;
          it->second.clear();
          return;
        }
        // Without --unwind, whether another iteration is reachable; term
        // folding settles most of these without the solver.
        // Parameter-bound loops can fold at the call site even when SCEV
        // cannot count them. Defer repeated queries on their unchanged guard.
        bool unchanged = i <= SmallConstantLoop && reached == entryGuard;
        bool withinBounded = maxBackedges && i <= maxBackedges;
        // Each query costs the solver the whole guard, which grows with i, so
        // one per iteration is quadratic (#1345). Past 16 iterations ask at
        // steps of i / 16: an iteration is reachable only if the one before
        // is, so the first query after the loop's end still stops it, at most
        // a sixteenth later, and the iterations walked meanwhile add only
        // paths no model takes.
        if (!unwind && i > knownBackedges && !unchanged && !withinBounded && i >= nextQuery) {
          nextQuery = i + 1 + i / 16;
          if (unreachable(reached)) {
            it->second.clear();
            return;
          }
        }
        if (opts.showIterations) {
          unsigned &shown = shownIterations[l];
          if (i > shown && (i <= 1024 || isPowerOf2_32(i))) {
            util::progress(Twine("Unwinding loop ") + Twine(number) + " iteration " + Twine(i) +
                           "   " + locDisplay);
            shown = i;
          }
        }
      }
      frame.iteration[l] = i;
      frame.unrolled[l].claimsBefore = openClaims;
      // Body exits can settle as constant memory is initialized. Header and
      // latch control stay sticky; storage and logical growth remain bounded.
      frame.unrolled[l].symbolicExit = frame.unrolled[l].symbolicControl;

      region(frame, fi, l);
      if (pendingCall || (stopped && stopped->immediate))
        return;
      frame.iteration.erase(l);
      // Iteration indices in checkpoints and traces use unsigned. Never wrap
      // one into an earlier round if an input exceeds that representation.
      if (i == std::numeric_limits<unsigned>::max())
        throw Unsupported("loop iteration index exceeds its representation");
    }
  }

  struct Access {
    Term guard, address;
    uint64_t bytes;
    bool store;
    const Instruction *site;
    Term value{};
  };
  SmallVector<Access, 8> *accesses = nullptr;

  using ClaimKey = std::pair<const void *, const void *>;
  struct Visit {
    SmallVector<Arrival, 2> back;
    DenseMap<ClaimKey, Term> hits;
    Term failed;
  };

  bool probeIteration(FunctionInfo &fi, Loop *l, const Arrival &entry, Term k,
                      SmallVector<Access, 8> &effects, StoreInst *store = nullptr,
                      Term *result = nullptr, Arrival *transition = nullptr, bool full = false,
                      Visit *visit = nullptr) {
    // Probe with private arrivals, trace, claims and candidate state.
    // The effect audit prohibits allocations, lifetime changes and opaque
    // calls. A visit proof also has to account for every stopped path.
    auto mark = enc.markBindings();
    auto facts = enc.facts;
    Term context = mem.getContext();
    auto restore = scope_exit([&] {
      enc.restoreBindings(mark);
      enc.facts = facts;
      mem.setContext(context);
    });
    checks::Checks scratch;
    Trace ignored;
    Function *f = l->getHeader()->getParent();
    Walk trial(*f->getParent(), opts, enc, mem, scratch, ignored, incremental);
    // The entry guard already carries the step context. Walk the body
    // concretely, without selecting a header or publishing inner cuts.
    trial.opts.induction = 0;
    trial.opts.inductionHeader = nullptr;
    trial.opts.abstractInner.clear();
    trial.opts.innerCuts = nullptr;
    trial.opts.partialInner = nullptr;
    trial.opts.boundedReduction = nullptr;
    trial.opts.witnessRanges = nullptr;
    trial.opts.showIterations = false;
    trial.opts.candidates = nullptr;
    trial.opts.candidateTransition = nullptr;
    trial.opts.reachedHeaders = nullptr;
    trial.opts.finishedLoops = nullptr;
    trial.opts.incomplete = nullptr;
    trial.proofFunction = f;
    trial.proofInfo = &fi;
    trial.stack.push_back(f);
    trial.summaryCount = summaryCount;
    trial.summary = Summarising{k};
    trial.accesses = &effects;
    Frame frame;
    frame.arrivals[l->getHeader()].push_back(entry);
    auto symbols = t.symbolCount(), objects = mem.objectCount();
    auto constraints = t.constraintsEpoch();
    trial.region(frame, fi, l);
    trial.drive(frame, l, 0);
    if (trial.pathCuts || trial.truncatedInner)
      return false;
    if (visit) {
      // A fresh input, lifetime or solver constraint could distinguish
      // two visits with identical register state.
      if (symbols != t.symbolCount() || objects != mem.objectCount() ||
          constraints != t.constraintsEpoch() || trial.summary->nondets ||
          any_of(effects, [](const Access &a) { return a.store; }))
        return false;
      visit->back = std::move(frame.arrivals[l->getHeader()]);
      for (const auto &a : visit->back)
        if (a.mem.data != entry.mem.data || a.mem.prov != entry.mem.prov ||
            a.mem.dead != entry.mem.dead || a.mem.heapFreed != entry.mem.heapFreed ||
            !a.mem.known.same(entry.mem.known) || !a.mem.separate.same(entry.mem.separate))
          return false;
      visit->failed = t.boolean(false);
      for (auto [key, slot] : trial.claims) {
        Term hit = scratch[slot].violated;
        visit->hits[key] = hit;
        visit->failed = t.lor(visit->failed, hit);
      }
    }
    if (result || full) {
      // Require the whole input domain to reach the back edge. A path
      // killed by an assumption or an unsupported effect cannot certify
      // the recurrence.
      auto &back = frame.arrivals[l->getHeader()];
      if (back.empty() || !unreachable(t.land(entry.guard, t.lnot(anyGuard(back)))))
        return false;
      if (result)
        *result = enc.value(store->getValueOperand());
    }
    if (transition) {
      auto &back = frame.arrivals[l->getHeader()];
      if (back.size() != 1)
        return false;
      *transition = std::move(back.front());
    }
    return true;
  }

  // Verify a proposed closed form against the ordinary guarded walk.
  // The probe sees the same property, callees and memory as the walk
  // that records the checks. No particular callee denotes a failure here.
  bool proveVisits(FunctionInfo &fi, Loop *l, ArrayRef<Arrival> entries,
                   const memory::State &st, Term guard, Term k, Term trips,
                   Term &body, function_ref<Term(Value *, Term)> at) {
    auto values = [&](Term index, SmallVectorImpl<Term> &out) {
      for (PHINode &phi : l->getHeader()->phis()) {
        Term v = at(&phi, index);
        if (!v)
          return false;
        out.push_back(v);
      }
      return true;
    };
    auto equalState = [&](Term path, ArrayRef<Term> actual, ArrayRef<Term> expected) {
      if (actual.size() != expected.size())
        return false;
      Term mismatch = t.boolean(false);
      for (auto [x, y] : zip(actual, expected))
        if (x != y && !t.transitionEquality(path, x, y))
          mismatch = t.lor(mismatch, t.lnot(t.eq(x, y)));
      return unreachable(t.land(path, mismatch));
    };
    Term zero = t.bv(0, k.width());
    // Prove closure separately. The transition at k + 1 then uses the
    // ordinary recurrence, including the transition to the period endpoint.
    SmallVector<Term, 2> initial, next, end;
    if (!values(zero, initial) || !values(trips, end) ||
        !equalState(guard, end, initial) ||
        !all_of(entries, [&](const Arrival &a) { return equalState(a.guard, a.phiValues, initial); }))
      return false;
    if (!values(t.add(k, t.bv(1, k.width())), next))
      return false;
    auto probe = [&](Term index, Visit &visit) {
      Arrival entry{t.land(guard, t.ult(index, trips)), {}, st, common(entries)};
      SmallVector<Access, 8> effects;
      return values(index, entry.phiValues) &&
             probeIteration(fi, l, entry, index, effects, nullptr, nullptr, nullptr, false, &visit);
    };
    Visit now;
    if (!probe(k, now) ||
        !all_of(now.back, [&](const Arrival &a) { return equalState(a.guard, a.phiValues, next); }))
      return false;
    Term stopped = t.land(body, t.lnot(anyGuard(now.back)));
    if (opts.multiProperty && unreachable(stopped))
      return true;
    // Assumptions, aborts and silent UB must not make a later check
    // appear reachable.
    if (!unreachable(t.land(stopped, t.lnot(now.failed))))
      return false;
    if (t.isFalse(now.failed))
      return true;

    // Only a different earlier failure could invalidate the reported
    // target. Compare visits of the same execution, sharing all inputs.
    Term j = t.symbol("prior_visit#" + std::to_string(summaryCount), s.mkBVSort(k.width()));
    Visit prior;
    if (!probe(j, prior))
      return false;
    Term conflict = t.boolean(false);
    for (auto [key, hit] : now.hits) {
      Term same = prior.hits.lookup(key);
      conflict = t.lor(conflict, same ? t.land(hit, t.lnot(same)) : hit);
    }
    // A recorded violation can leave a live backedge. In single-error
    // mode the earliest such violation still determines the witness.
    auto blocks = [&](const Visit &visit) {
      return opts.multiProperty ? t.lnot(anyGuard(visit.back)) : visit.failed;
    };
    Term interference = t.land(t.land(t.ult(j, k), blocks(prior)), conflict);
    if (unreachable(interference))
      return true;

    // A model proposes where to look for an earlier stop, never which
    // inputs to keep. Re-evaluate the stop on the very same input, both
    // at an absolute visit and at a distance from k. Check all remaining
    // pairs universally, falling back if a blocker is missing.
    for (auto [key, hit] : prior.hits) {
      Term pair = t.land(body, t.land(interference, hit));
      auto result = encode::checked(s, s.checkSatAssuming({t.queryTerm(pair)}));
      if (result == camada::CheckResult::UNSAT)
        continue;
      if (result != camada::CheckResult::SAT)
        return false;
      solver::Model model(s, t);
      auto *before = model.value(j), *after = model.value(k);
      if (!before || !after || !before->ult(*after))
        return false;
      for (Term index : {t.bv(*before), t.sub(k, t.bv(*after - *before))}) {
        Visit candidate;
        if (!probe(index, candidate))
          return false;
        Term blocked = t.land(t.ult(index, k), blocks(candidate));
        body = t.land(body, t.lnot(blocked));
      }
    }
    return unreachable(t.land(body, interference));
  }

  // Use iteration zero to propose a delta. Prove the recurrence from
  // x to x + delta for arbitrary x and k, so even a nonlinear update
  // must agree for every cell value before this summary can apply.
  // The loop only writes this cell, so its entry memory with that prefix
  // substituted is the complete state needed by iteration k.
  bool reductionStep(FunctionInfo &fi, Loop *l, const analysis::Summary &sum,
                     const Arrival &entry, Term k, Term &result) {
    SmallVector<Access, 8> effects;
    if (!probeIteration(fi, l, entry, k, effects, sum.reduction, &result))
      return false;
    Term cell = enc.value(sum.reduction->getPointerOperand());
    // Any other access must either read the same complete integer or
    // name another object. In particular no wider read can observe a
    // partial update or the cell's previous provenance.
    for (const auto &a : effects)
      if (!(a.address == cell && a.bytes == sum.stride) &&
          (a.store || !unreachable(t.land(a.guard,
                                         t.eq(mem.object(a.address), mem.object(cell))))))
        return false;
    return true;
  }

  using Copies = SmallPtrSet<const Instruction *, 4>;

  // Only the next access can be an isolated integer copy. A second use,
  // different address or different guard could expose an earlier write.
  static const StoreInst *identityStore(ArrayRef<Access> effects, unsigned i,
                                        uint64_t bytes) {
    const Access &a = effects[i];
    auto *r = dyn_cast<LoadInst>(a.site);
    if (!r || !r->hasOneUse() || !r->getType()->isIntegerTy(bytes * 8) ||
        i + 1 == effects.size())
      return nullptr;
    const Access &next = effects[i + 1];
    auto *w = dyn_cast<StoreInst>(next.site);
    if (!w || w->getValueOperand() != r || w->getParent() != r->getParent() ||
        a.address != next.address || a.guard != next.guard)
      return nullptr;
    return w;
  }

  struct Tile {
    unsigned lanes = 0;
    Term start;
    unsigned bytes = 0;
    bool reverse = false;
    unsigned tail = 0;
    // For each physical lane residue, periods back to its last replacement.
    // Residues with no replacement in their orbit have no entry.
    SmallVector<std::pair<unsigned, unsigned>, 4> replacements{};
  };

  enum LaneKind : unsigned { Preserve = 1, Replace = 2 };

  // One address period later the same cell may occur in another lane.
  // Starting at each replacement, label the following identity writes
  // up to the next replacement. Each lane is visited at most once.
  void lowerTile(Tile &tile, Term base, unsigned bytes, ArrayRef<unsigned> kinds) {
    unsigned lanes = kinds.size();
    tile = {lanes, base, bytes};
    if (!is_contained(kinds, Preserve))
      return;
    uint64_t period = uint64_t(1) << (mem.pointerBits() - Log2_64(bytes));
    for (unsigned lane = 0; lane < lanes; ++lane) {
      if (kinds[lane] != Replace)
        continue;
      unsigned slot = lane, back = 0;
      do {
        tile.replacements.emplace_back(slot, back++);
        slot = (slot + period) % lanes;
      } while (kinds[slot] == Preserve);
    }
  }

  // For a cell queried by Memory, identify the iteration supplying its
  // final data. An absent replacement keeps the incoming value. Whether
  // integer provenance was written is a separate property of the plan.
  struct LastWriter {
    Term iteration, replaces;

    std::pair<Term, Term> bind(encode::Terms &t, Term k, Term value,
                               Term target = {}, Term address = {}) const {
      Term v = t.substitute(value, k, iteration);
      if (target)
        v = t.substitute(v, target, address);
      return {replaces, v};
    }
  };

  static LastWriter tileWriter(encode::Terms &t, const Tile &tile, Term total,
                               unsigned periodBits, unsigned width, Term n) {
    unsigned wide = total.width();
    Term index = wide == n.width() ? n : t.zext(n, wide - n.width());
    Term stored = t.boolean(true);
    // Last ordinal below total congruent to n modulo the
    // number of cells in the pointer address space.
    if (width + Log2_32_Ceil(tile.lanes) > periodBits) {
      Term last = t.sub(total, t.bv(1, wide));
      Term delta = t.sub(last, index);
      index = t.sub(last, t.zext(t.extract(delta, periodBits - 1, 0),
                                 wide - periodBits));
    }
    if (tile.reverse)
      index = t.sub(t.sub(total, t.bv(1, wide)), index);
    if (tile.tail) {
      Term last = t.sub(total, t.bv(tile.tail + 1, wide));
      index = t.ite(t.ult(index, last), index, last);
    }
    if (!tile.replacements.empty()) {
      // A copied cell keeps its incoming value unless a previous
      // pass through the address space already replaced it.
      Term last = index, lane = t.urem(last, t.bv(tile.lanes, wide));
      stored = t.boolean(false);
      for (auto [slot, back] : tile.replacements) {
        if (std::bit_width(back) + periodBits > wide)
          continue;
        Term delta = t.bv(APInt(wide, back).shl(periodBits));
        Term match = t.eq(lane, t.bv(slot, wide));
        stored = t.lor(stored, t.land(match, t.lnot(t.ult(last, delta))));
        if (back)
          index = t.ite(match, t.sub(last, delta), index);
      }
    }
    Term iteration = t.udiv(index, t.bv(tile.lanes, wide));
    iteration = t.extract(iteration, width - 1, 0);
    return {iteration, stored};
  }

  // A stream proposes one candidate iteration per physical cell. Its
  // origin may depend on runtime inputs, but never on the queried index.
  struct Stream {
    Term base, distance;
    bool reverse;
    // A nonzero period describes the residue class of candidate visits.
    unsigned period = 0;
    Term limit{};

    Term inverse(encode::Terms &t, Term off, Term trips) const {
      unsigned width = trips.width();
      Term delta = reverse ? t.sub(base, off) : t.sub(off, base);
      if (period) {
        // Divide out the power of two in the stride. The odd part is
        // invertible modulo the remaining address bits. Take the last
        // index in this residue class at or below the proposed limit.
        const APInt &step = *t.constant(distance);
        unsigned shift = step.countr_zero();
        unsigned bits = std::min(period, width);
        APInt odd = step.lshr(shift).zextOrTrunc(bits);
        Term residue = t.mul(t.extract(delta, shift + bits - 1, shift),
                             t.bv(odd.multiplicativeInverse()));
        if (bits == width)
          return residue;
        Term last = t.sub(trips, t.bv(1, width));
        if (limit)
          last = t.ite(t.ult(last, limit), last, limit);
        Term back = t.sub(t.extract(last, bits - 1, 0), residue);
        return t.sub(last, t.zext(back, width - bits));
      }
      Term q = t.udiv(delta, distance);
      return width < q.width() ? t.extract(q, width - 1, 0)
             : width > q.width() ? t.zext(q, width - q.width()) : q;
    }
  };
  using Streams = SmallVector<Stream, 2>;

  struct WriterPlan {
    Tile tile;
    Streams streams;
    Copies copies;
  };
  struct Source {
    const Access *store;
    unsigned stream;
  };

  // Recognise contiguous lanes before constructing per-stream inverses.
  // This is only a choice of encoding. The affine proof below still checks
  // each actual address and the combined guards of every stream.
  SmallVector<unsigned, 4> denseOrder(ArrayRef<Stream> streams, uint64_t bytes) {
    if (streams.size() < 2 || streams.size() > UINT32_MAX / bytes)
      return {};
    uint64_t origin = UINT64_MAX;
    for (const Stream &p : streams) {
      auto *base = t.constant(p.base);
      if (!base || p.reverse || *t.constant(p.distance) != streams.size() * bytes)
        return {};
      origin = std::min(origin, base->getZExtValue());
    }
    if (origin % bytes)
      return {};
    SmallVector<unsigned, 4> order(streams.size(), UINT32_MAX);
    for (auto [i, p] : llvm::enumerate(streams)) {
      uint64_t pos = t.constant(p.base)->getZExtValue() - origin;
      if (pos % bytes || pos / bytes >= order.size() || order[pos / bytes] != UINT32_MAX)
        return {};
      order[pos / bytes] = i;
    }
    return order;
  }

  // Complete affine streams need only a congruence check. If the lanes
  // fill a contiguous group, use the compact ordinal representation to
  // avoid an inverse and a separate address comparison for each lane.
  bool lowerAffine(ArrayRef<Source> sources, Streams &streams, Term k,
                   Term body, Term object, uint64_t bytes, WriterPlan &plan,
                   ArrayRef<unsigned> order = {}, ArrayRef<Access> unassigned = {}) {
    SmallVector<Term, 4> touched(streams.size(), t.boolean(false)), replaced = touched;
    auto matches = [&](const Access &a, unsigned i) {
      const Stream &p = streams[i];
      Term delta = t.mul(p.distance, enc.resize(k, p.base.width(), false));
      Term off = p.reverse ? t.sub(p.base, delta) : t.add(p.base, delta);
      return t.eq(mem.offset(a.address), off);
    };
    auto visit = [&](const Access &a, unsigned i, Term guard) {
      touched[i] = t.lor(touched[i], guard);
      if (!plan.copies.contains(a.site))
        replaced[i] = t.lor(replaced[i], guard);
    };
    Term bad = t.boolean(false);
    for (auto [a, i] : sources) {
      bad = t.lor(bad, t.land(a->guard, t.lnot(matches(*a, i))));
      visit(*a, i, a->guard);
    }
    // A changing assignment needs both directions of set inclusion.
    // Every store must hit a stream, and each stream must be covered
    // by actual stores, possibly different ones on different paths.
    for (const Access &a : unassigned) {
      if (!a.store)
        continue;
      Term any = t.boolean(false);
      for (unsigned i = 0; i < streams.size(); ++i) {
        Term hit = matches(a, i);
        any = t.lor(any, hit);
        visit(a, i, t.land(a.guard, hit));
      }
      bad = t.lor(bad, t.land(a.guard, t.lnot(any)));
    }
    for (unsigned i = 0; i < streams.size(); ++i) {
      Term all = t.isFalse(replaced[i]) ? touched[i] : replaced[i];
      bad = t.lor(bad, t.land(body, t.lnot(all)));
    }
    if (!unreachable(bad))
      return false;

    if (!order.empty() && any_of(replaced, [&](Term g) { return !t.isFalse(g); })) {
      SmallVector<unsigned, 4> lanes;
      for (unsigned i : order)
        lanes.push_back(t.isFalse(replaced[i]) ? Preserve : Replace);
      lowerTile(plan.tile, mem.ptr(object, streams[order.front()].base), bytes, lanes);
    } else {
      // The last visit is the last member of the residue class before trips.
      for (Stream &p : streams)
        p.period = p.base.width() - t.constant(p.distance)->countr_zero();
      plan.streams = std::move(streams);
    }
    return true;
  }

  // Address ranges can reveal short rings. Guard boundaries can reveal
  // the last effective visit before a run of skipped stores or copies.
  // Neither hint is trusted until coverage holds for the actual guards.
  Streams periodicCandidates(ArrayRef<Source> sources, ArrayRef<Stream> proposed,
                             Term k, Term trips) {
    Streams candidates;
    for (auto [a, i] : sources) {
      Stream p = proposed[i];
      unsigned shift = t.constant(p.distance)->countr_zero();
      auto add = [&](unsigned bits, Term limit) {
        if (bits <= shift)
          return;
        p.period = bits - shift;
        p.limit = limit;
        if (none_of(candidates, [&](const Stream &q) {
              return p.base == q.base && p.distance == q.distance && p.reverse == q.reverse &&
                     p.period == q.period && p.limit == q.limit;
            }))
          candidates.push_back(p);
      };
      auto r = t.range(mem.offset(a->address));
      auto propose = [&](Term limit) {
        add(p.base.width(), limit);
        if (r && std::bit_width(r->hi) < p.base.width())
          add(std::bit_width(r->hi), limit);
      };
      propose({});
      t.truths(a->guard, true, [&](Term lit, bool holds) {
        Term limit = t.comparisonEndpoint(lit, holds, k);
        if (limit && limit != trips)
          propose(t.substitute(limit, k, t.bv(0, k.width())));
      });
    }
    return candidates;
  }

  // Store instructions can exchange destinations. Sample the ordered
  // offsets at iterations zero and one and pair by rank, independent of
  // instruction order. Neither sample has to execute, and later offsets
  // may cross or wrap. The final-writer check must still cover every
  // actual replacement and touch under its own guard.
  Streams rankedStreams(ArrayRef<Access> effects, Term k, Term body) {
    if (llvm::count_if(effects, [](const Access &a) { return a.store; }) < 2)
      return {};
    auto sample = [&](unsigned iteration) {
      SmallVector<Term, 4> offsets;
      SmallPtrSet<const void *, 4> seen;
      Term at = t.bv(iteration, k.width());
      for (const Access &a : effects) {
        if (!a.store || t.isFalse(t.substitute(a.guard, k, at)))
          continue;
        Term off = t.substitute(mem.offset(a.address), k, at);
        if (seen.insert(off.id()).second)
          offsets.push_back(off);
      }
      if (llvm::all_of(offsets, [&](Term x) { return t.constant(x); })) {
        llvm::sort(offsets, [&](Term a, Term b) { return t.constant(a)->ult(*t.constant(b)); });
      } else {
        for (unsigned i = 1; i < offsets.size(); ++i)
          for (unsigned j = i; j; --j) {
            Term a = offsets[j - 1], b = offsets[j], swap = t.ult(b, a);
            if (t.isFalse(swap))
              break;
            offsets[j - 1] = t.ite(swap, b, a);
            offsets[j] = t.ite(swap, a, b);
          }
      }
      return offsets;
    };

    auto first = sample(0), second = sample(1);
    Streams streams;
    for (auto [base, next] : llvm::zip(first, second)) {
      // A short run or a wrapped address can leave a rank stationary
      // even though the underlying stores advance. Use only moving
      // samples to propose its stride.
      Term moved = t.land(body, t.lnot(t.eq(base, next)));
      auto delta = single(t.sub(next, base), moved, true);
      if (!delta || !*delta)
        continue;
      APInt step(base.width(), *delta);
      streams.push_back({base, t.bv(step.abs()), step.isNegative(),
                         base.width() - step.countr_zero()});
    }
    return streams;
  }

  bool proveStreams(ArrayRef<Access> effects, Term k, Term trips, Term start,
                    uint64_t bytes, Term body, WriterPlan &plan) {
    // Use the full physical cell range as the lambda domain. It must
    // fit in a pointer-width count, with no split fields or partial cells.
    if (bytes < 2 || !isPowerOf2_64(bytes) || mem.pointerBits() > 64 ||
        !mem.flatObject(start))
      return false;
    Term object = mem.object(start);
    Term bad = t.boolean(false);
    for (auto [i, a] : llvm::enumerate(effects)) {
      Term same = t.eq(mem.object(a.address), object);
      if (!a.store) {
        if (auto *w = identityStore(effects, i, bytes))
          plan.copies.insert(w);
        else
          bad = t.lor(bad, t.land(a.guard, same));
        continue;
      }
      if (a.bytes != bytes)
        return false;
      Term off = mem.offset(a.address);
      unsigned shift = Log2_64(bytes);
      Term aligned = t.eq(t.extract(off, shift - 1, 0), t.bv(0, shift));
      bad = t.lor(bad, t.land(a.guard, t.lnot(t.land(same, aligned))));
    }
    if (!unreachable(bad))
      return false;

    SmallVector<const Access *, 2> unresolved;
    Streams proposed;
    SmallVector<Source, 4> sources;
    bool replacement = false;
    for (auto [i, a] : llvm::enumerate(effects)) {
      if (!a.store)
        continue;
      // The representative classifies copies by instruction. Check every
      // occurrence, even if a helper is called at more than one site.
      if (plan.copies.contains(a.site)) {
        if (!i || identityStore(effects, i - 1, bytes) != a.site)
          return false;
      } else
        replacement = true;
      Term off = mem.offset(a.address);
      Term base = t.substitute(off, k, t.bv(0, k.width()));
      Term next = t.substitute(off, k, t.bv(1, k.width()));
      // Widening a wrapped source index can obscure cancellation of
      // the runtime origin. Use a fixed step only as a proposal. The
      // coverage check below proves it on actual enabled addresses.
      Term guard = a.guard;
      auto delta = single(t.sub(next, base), guard, !t.constant(base));
      if (!delta || !*delta) {
        unresolved.push_back(&a);
        continue;
      }
      APInt step(off.width(), *delta);
      Stream stream{base, t.bv(step.abs()), step.isNegative()};
      auto it = llvm::find_if(proposed, [&](const Stream &p) {
        return p.base == stream.base && p.distance == stream.distance &&
               p.reverse == stream.reverse;
      });
      sources.push_back({&a, unsigned(it - proposed.begin())});
      if (it == proposed.end())
        proposed.push_back(stream);
    }
    if (!replacement)
      return false;

    SmallVector<unsigned, 4> order;
    if (unresolved.empty()) {
      order = denseOrder(proposed, bytes);
      if (!order.empty() && lowerAffine(sources, proposed, k, body, object, bytes, plan, order))
        return true;
    }

    Term missed = t.boolean(false);
    for (auto [a, i] : sources) {
      Term recovered = proposed[i].inverse(t, mem.offset(a->address), trips);
      missed = t.lor(missed, t.land(a->guard, t.lnot(t.eq(k, recovered))));
    }
    // A guard can specialize the index to a constant and erase a store's
    // stride. Another stream may already visit that cell at this iteration.
    for (const Access *a : unresolved) {
      Term covered = t.boolean(false);
      for (const Stream &stream : proposed) {
        Term i = stream.inverse(t, mem.offset(a->address), trips);
        covered = t.lor(covered, t.eq(k, i));
      }
      missed = t.lor(missed, t.land(a->guard, t.lnot(covered)));
    }
    if (proposed.empty() || !unreachable(missed)) {
      // It suffices to cover the final write to each cell. For every
      // enabled store, prove the selector can find a real write there
      // at or after k. Applied to the last such store this forces equality.
      // The probe and representative still execute all intermediate checks.
      Term target = t.symbol("writer_offset#" + std::to_string(summaryCount),
                             s.mkBVSort(mem.pointerBits()));
      Term written = t.boolean(false), touched = written;
      for (const Access &a : effects) {
        if (!a.store)
          continue;
        Term match = t.land(a.guard, t.eq(mem.offset(a.address), target));
        touched = t.lor(touched, match);
        if (!plan.copies.contains(a.site))
          written = t.lor(written, match);
      }
      auto covers = [&](ArrayRef<Stream> candidates, Term stores) {
        auto last = streamWriter(t, candidates, k, trips, target, stores, target);
        Term fails = t.lor(t.lnot(last.replaces), t.ult(last.iteration, k));
        Term violation = t.land(stores, fails);
        // A stationary store supplies its own candidate counterexample
        // to coverage. Check those concrete cells before asking the
        // solver to invert a symbolic address across all the streams.
        SmallPtrSet<const void *, 4> checked;
        for (const Access *a : unresolved) {
          Term off = mem.offset(a->address);
          if (t.constant(off) && checked.insert(off.id()).second &&
              !unreachable(t.substitute(violation, target, off)))
            return false;
        }
        return unreachable(violation);
      };
      auto valid = [&](ArrayRef<Stream> candidates) {
        return !candidates.empty() && covers(candidates, written) &&
               (touched == written || covers(candidates, touched));
      };
      if (unresolved.empty() && order.empty() &&
          lowerAffine(sources, proposed, k, body, object, bytes, plan))
        return true;
      Streams ranked = rankedStreams(effects, k, body);
      if (!ranked.empty() && lowerAffine({}, ranked, k, body, object, bytes, plan,
                                          denseOrder(ranked, bytes), effects))
        return true;
      if (!valid(proposed)) {
        proposed = periodicCandidates(sources, proposed, k, trips);
        if (!valid(proposed)) {
          if (!valid(ranked))
            return false;
          proposed = std::move(ranked);
        }
      }
    }
    plan.streams = std::move(proposed);
    return true;
  }

  // Each inverse contributes one possible iteration. Recheck the actual
  // guard and target address, so gaps, skipped stores and non-exact
  // quotients cannot invent writes. The representative value already
  // resolves ties in program order.
  static LastWriter streamWriter(encode::Terms &t, ArrayRef<Stream> streams,
                                 Term k, Term trips, Term target, Term written,
                                 Term address) {
    LastWriter last{t.bv(0, k.width()), t.boolean(false)};
    for (const Stream &stream : streams) {
      Term i = stream.inverse(t, address, trips);
      Term reaches = t.substitute(written, k, i);
      if (target != address)
        reaches = t.substitute(reaches, target, address);
      Term hit = t.land(t.ult(i, trips), reaches);
      last.iteration = t.ite(t.land(hit, t.ult(last.iteration, i)), i, last.iteration);
      last.replaces = t.lor(last.replaces, hit);
    }
    return last;
  }

  // Prove final-writer coverage for a dense group. Every enabled store
  // must select this iteration or a later one, and every cell assigned
  // to this iteration must be written. Intermediate stores need no
  // affine inverse. The representative resolves ties in program order.
  bool completedGroups(ArrayRef<Access> effects, Term guard, Term k, Term trips,
                       Term start, uint64_t bytes, unsigned lanes, bool reverse, Tile &tile) {
    unsigned bits = mem.pointerBits();
    if (!lanes || lanes > effects.size() || effects.size() > UINT32_MAX ||
        !isPowerOf2_64(bytes) || bytes < 2 || bytes > UINT32_MAX ||
        bits > 64 || !mem.flatObject(start) ||
        any_of(effects, [&](const Access &a) { return !a.store || a.bytes != bytes; }))
      return false;
    unsigned shift = Log2_64(bytes);
    unsigned wide = std::max(bits, trips.width() + Log2_32_Ceil(lanes)) + 1;
    Term count = enc.resize(trips, wide, false);
    Term index = enc.resize(k, wide, false);
    Term last = t.eq(t.add(index, t.bv(1, wide)), count);
    Term obj = mem.object(start);
    // Within a single address period the compact selector assigns
    // ordinals [k * lanes, (k + 1) * lanes) to iteration k and clamps
    // the tail to the last iteration. Check that preimage directly.
    Term step = t.bv(lanes, wide);
    count = t.mul(count, step);
    index = t.mul(index, step);
    // Each extra cell needs a distinct store on the last iteration.
    for (unsigned tail = 0; tail <= effects.size() - lanes; ++tail) {
      Term total = t.add(count, t.bv(tail, wide));
      Term bad = t.land(guard, t.ugt(total, t.bv(uint64_t(1) << (bits - shift), wide)));
      SmallVector<Term, 8> written(lanes + tail, t.boolean(false));
      for (auto &a : effects) {
        Term off = mem.offset(a.address);
        Term cell = enc.resize(t.extract(off, bits - 1, shift), wide, false);
        Term ordinal = reverse ? t.sub(t.sub(total, t.bv(1, wide)), cell) : cell;
        Term ok = t.land(t.eq(mem.object(a.address), obj),
                         t.eq(t.extract(off, shift - 1, 0), t.bv(0, shift)));
        ok = t.land(ok, t.land(t.ult(cell, total), t.lnot(t.ult(ordinal, index))));
        bad = t.lor(bad, t.land(a.guard, t.lnot(ok)));
        for (unsigned j = 0; j < lanes + tail; ++j) {
          Term match = t.eq(ordinal, t.add(index, t.bv(j, wide)));
          written[j] = t.lor(written[j], t.land(a.guard, match));
        }
      }
      for (unsigned j = 0; j < lanes + tail; ++j)
        bad = t.lor(bad, t.land(j < lanes ? guard : t.land(guard, last), t.lnot(written[j])));
      if (unreachable(bad)) {
        tile = {lanes, mem.ptr(obj, t.bv(0, bits)), unsigned(bytes), reverse, tail};
        return true;
      }
    }
    return false;
  }

  bool polynomialIdentity(Term guard, Term lhs, Term rhs) {
    Term proof = t.polynomialCondition(lhs, rhs);
    return proof && unreachable(t.land(guard, t.lnot(proof)));
  }

  // For a forward recurrence the previous cell is the only part of
  // the written object a later iteration may read. Check this frame
  // for arbitrary predecessor values, independently of the proposed
  // closed form. The first iteration sees the original memory.
  bool carried(FunctionInfo &fi, Loop *l, const analysis::Summary &sum, const Arrival &entry,
               Term start, Term k, Term &closed, bool &seed,
               std::optional<memory::State> &representative) {
    const auto *first = t.constant(mem.offset(start));
    unsigned bits = mem.pointerBits(), width = sum.element->getIntegerBitWidth();
    if (!first || !l->isInnermost() || sum.nondet || width < 8 || width != sum.stride * 8 ||
        l->getExitingBlock() != l->getHeader() ||
        any_of(
            l->blocks(),
            [](BasicBlock *bb) {
              return any_of(*bb, [](Instruction &inst) {
                if (auto *store = dyn_cast<StoreInst>(&inst);
                    store && analysis::selfByteCopy(*store))
                  return true;
                if (auto *load = dyn_cast<LoadInst>(&inst); load && !load->getType()->isIntegerTy())
                  return true;
                return isa<CallBase, FreezeInst, ReturnInst>(inst) ||
                       any_of(inst.operands(), [](Value *v) { return isa<UndefValue>(v); });
              });
            }))
      return false;
    auto at = [&](Term n) {
      return mem.advance(start, t.mul(enc.resize(n, bits, false), t.bv(sum.stride, bits)));
    };
    auto probe = [&](Term n, Term prev, Term &value) {
      Arrival trial = entry;
      bool sample = n != k;
      if (sample) {
        trial.guard = t.substitute(entry.guard, k, n);
        for (auto &v : trial.phiValues)
          v = t.substitute(v, k, n);
        trial.facts = {};
      }
      Term zero = t.bv(0, k.width());
      if (prev) {
        trial.guard = t.land(trial.guard, t.lnot(t.eq(n, zero)));
        mem.store(trial.mem, at(t.sub(n, t.bv(1, k.width()))), prev, sum.element);
      }
      if (sample && t.isFalse(trial.guard))
        return false;
      SmallVector<Access, 8> effects;
      if (!probeIteration(fi, l, trial, n, effects, nullptr, nullptr, nullptr, true))
        return false;
      Term here = at(n), before = at(t.sub(n, t.bv(1, k.width())));
      Term written = t.boolean(false), bad = t.boolean(false);
      for (const auto &a : effects) {
        if (a.store) {
          bad = t.lor(bad, t.land(a.guard, t.lnot(t.eq(a.address, here))));
          written = t.lor(written, a.guard);
          value = value ? t.ite(a.guard, a.value, value) : a.value;
        } else if (prev) {
          Term clash = t.eq(mem.object(a.address), mem.object(start));
          if (a.bytes == sum.stride)
            clash = t.land(clash, t.lnot(t.eq(a.address, before)));
          bad = t.lor(bad, t.land(a.guard, clash));
        }
      }
      return value && unreachable(t.lor(bad, t.land(trial.guard, t.lnot(written))));
    };
    Term base, d, next, result;
    Term one = t.bv(1, k.width());
    if (!probe(t.bv(0, k.width()), {}, base) || !probe(one, t.bv(0, width), d) ||
        !probe(t.bv(2, k.width()), t.bv(0, width), next))
      return false;
    Term x = enc.fresh(sum.element, "predecessor.value");
    if (!probe(k, x, result))
      return false;
    // Choose the true arms of conditional reads to propose differences
    // from earlier summaries. Only the universal check below can admit
    // this proposal. A different branch may refute it.
    auto proposal = [&](Term v) {
      return t.assuming(
          v, [](const Term &) { return std::nullopt; }, ~0u, [](const Term &) { return 1; });
    };
    d = proposal(d);
    next = proposal(next);
    Term second = t.sub(next, d);
    auto *c = t.constant(second);
    if (!c || (*c)[0])
      return false;
    Term half = t.bv(c->lshr(1));
    Term n = enc.resize(k, width, false);
    Term delta = t.add(d, t.mul(t.sub(n, t.bv(1, width)), second));
    Term positive = t.land(entry.guard, t.lnot(t.eq(k, t.bv(0, k.width()))));
    if (!unreachable(t.land(positive, t.lnot(t.eq(result, t.add(x, delta))))))
      return false;
    // If the first difference at k=1 is d and the second difference
    // is 2*h, f(k) = f(0) + (d-h)*k + h*k*k modulo the element width.
    auto polynomial = [&](Term index) {
      return t.add(base, t.add(t.mul(t.sub(d, half), index), t.mul(half, t.mul(index, index))));
    };
    closed = polynomial(n);
    // A preceding seed can join the same data lambda if extending the
    // polynomial back one step proves its value. The seed keeps its
    // original provenance. The span proof leaves room in count for this
    // extra cell for strides greater than one.
    if (first->getZExtValue() == sum.stride && sum.stride > 1) {
      auto before = entry.mem;
      Term origin = mem.ptr(mem.object(start), t.bv(0, bits));
      if (mem.canSummariseFields(origin, sum.stride, t.bv(1, bits), sum.stride)) {
        Term initial = mem.load(before, origin, sum.element);
        Term step = t.sub(d, second);
        Term firstGuard = t.substitute(entry.guard, k, t.bv(0, k.width()));
        if (unreachable(t.land(firstGuard, t.lnot(t.eq(base, t.add(initial, step)))))) {
          seed = true;
          closed = t.add(initial, t.add(t.mul(t.sub(step, half), n), t.mul(half, t.mul(n, n))));
        }
      }
    }
    memory::State after = entry.mem;
    mem.store(after, at(t.sub(k, one)), polynomial(t.sub(n, t.bv(1, width))), sum.element);
    representative = mem.ite(t.eq(k, t.bv(0, k.width())), entry.mem, after);
    return true;
  }

  // Find an unsigned upper bound on the modular change after the first
  // update. Probe increasingly wide low-bit masks, then bisect the final
  // interval. A high bit set can mean a decrement. Leave those folds to
  // the exact walk rather than widening their bound to nearly all values.
  Term reductionLimit(Term guard, Term change) {
    unsigned w = change.width();
    if (!unreachable(t.land(guard, t.slt(change, t.bv(0, w)))))
      return {};
    auto covers = [&](const APInt &limit) {
      return unreachable(t.land(guard, t.ugt(change, t.bv(limit))));
    };
    APInt lo(w, 0), hi(w, 0);
    while (!covers(hi)) {
      if (hi.isMaxSignedValue())
        return {};
      lo = hi + 1;
      hi = hi.shl(1) + 1;
    }
    while (lo != hi) {
      APInt mid = lo + (hi - lo).lshr(1);
      if (covers(mid))
        hi = mid;
      else
        lo = mid + 1;
    }
    return t.bv(hi);
  }

  // A scan with a data-dependent exit walks its loads explicitly.
  // Keep fresh input streams scalar in that case so the scan can share
  // its equalities directly instead of reasoning about array selects.
  static bool feedsExplicitScan(FunctionInfo &fi, Loop *l) {
    for (BasicBlock *bb : l->blocks())
      for (Instruction &inst : *bb) {
        auto *store = dyn_cast<StoreInst>(&inst);
        if (!store)
          continue;
        auto *call = dyn_cast<CallInst>(store->getValueOperand());
        if (!call || !call->hasOneUse() || !call->getCalledFunction() ||
            !call->getCalledFunction()->getName().starts_with("__VERIFIER_nondet_"))
          continue;
        Value *array = getUnderlyingObject(store->getPointerOperand());
        for (User *use : array->users()) {
          auto *gep = dyn_cast<GetElementPtrInst>(use);
          if (!gep || gep->getFunction() != bb->getParent())
            continue;
          Loop *scan = fi.li.getLoopFor(gep->getParent());
          if (!scan || scan == l || none_of(gep->users(), IsaPred<LoadInst>))
            continue;
          // An exit that ends the program is a check, not the scan's result.
          SmallVector<Loop::Edge, 4> exits;
          scan->getExitEdges(exits);
          if (count_if(exits, [](const Loop::Edge &e) {
                return !isa<UnreachableInst>(e.second->getTerminator());
              }) > 1)
            return true;
        }
      }
    return false;
  }

  struct Output {
    Term start, written{}, value{};
    const analysis::Loops::Domain::Stream *stream = nullptr;
  };
  using Outputs = SmallVector<Output, 2>;

  struct Scan {
    Term start, valid;
  };

  // Bound an SSA reduction on completed iterations only. The regular
  // representative walk below still checks every prefix, including paths
  // that violate a property or stop before reaching the latch.
  Term scanBound(FunctionInfo &fi, Loop *l, const analysis::Summary &sum, Arrival entry,
                 Term k, Term trips, Term initial, Term partial, Term folded, Term guard,
                 Scan &scan) {
    Arrival back;
    SmallVector<Access, 8> effects;
    if (!probeIteration(fi, l, entry, k, effects, nullptr, nullptr, &back))
      return {};
    auto index = std::distance(l->getHeader()->begin(), sum.bounded->getIterator());
    Term next = back.phiValues[index];
    unsigned w = initial.width(), bits = mem.pointerBits();
    if (Term limit = reductionLimit(back.guard, t.sub(next, partial))) {
      // The sum of n modular increments can wrap. Its unsigned residue
      // is still bounded by the product computed without wrapping.
      return t.ule(t.zext(t.sub(folded, initial), trips.width()),
                   t.mul(t.zext(trips, w), t.zext(limit, trips.width())));
    }

    // Use one independent whole object and prove that the scanned
    // prefix fits. The element at k must still denote the same bytes
    // when the final value is related to the completed scan.
    unsigned bytes = w / 8;
    if (!scan.start || !mem.prefixObject(entry.mem, scan.start, bytes))
      return {};
    Term span = t.mul(t.zext(trips, bits), t.bv(bytes, bits + trips.width()));
    Term size = mem.size(mem.object(scan.start));
    if (!unreachable(t.land(guard, t.ugt(span, t.zext(size, trips.width())))))
      return {};
    Term off = t.mul(enc.resize(k, bits, false), t.bv(bytes, bits));
    Term v = mem.load(entry.mem, mem.advance(scan.start, off), sum.bounded->getType());
    auto extreme = [&](bool minimum) {
      Term choose = minimum ? t.slt(v, partial) : t.sgt(v, partial);
      Term update = t.ite(choose, v, partial);
      return unreachable(t.land(back.guard, t.lnot(t.eq(next, update))));
    };
    bool minimum = extreme(true);
    if (!minimum && !extreme(false))
      return {};
    auto magnitude = [&](Term x) {
      Term z = t.bv(0, w);
      return t.ite(t.slt(x, z), t.sub(z, x), x);
    };
    Term bound = reductionLimit(back.guard, magnitude(v));
    if (!bound)
      return {};
    // The exit is either the initial value or an accepted element.
    // It bounds every scanned element in the same direction.
    Term ordered = minimum ? t.sle(folded, v) : t.sge(folded, v);
    scan.valid = t.land(t.ule(magnitude(v), bound), ordered);
    Term entered = t.ult(t.bv(0, trips.width()), trips);
    return t.lor(t.eq(folded, initial), t.land(entered, t.ule(magnitude(folded), bound)));
  }

  // A first interfering operation would see exactly the entry-state
  // iteration up to that operation. Check its address under the guard
  // BEFORE it reads or writes, including reads driving branches and
  // assertions. Comparing final values would miss unchanged writes.
  bool provesFrame(FunctionInfo &fi, Loop *l, const analysis::Summary &sum,
                   const Arrival &entry, Term k, Term lower, Term trips,
                   Term &start, WriterPlan &plan, Outputs &outputs) {
    Tile &tile = plan.tile;
    SmallVector<Access, 8> effects;
    if (!probeIteration(fi, l, entry, k, effects))
      return false;

    auto concreteObject = [&](Term object) {
      const APInt *id = t.constant(object);
      return id && !id->isZero();
    };

    // Propose at most one advancing cell per object. A callee's
    // element address need not have a recurrence in the caller, so
    // substitute the first index to propose missing bases. The proof
    // below checks every reachable write against the entire set.
    Term streamObject;
    bool distinctStarts = false;
    if (start && concreteObject(mem.object(start)))
      outputs.push_back({start});
    for (const Access &access : effects) {
      if (!access.store)
        continue;
      Term base = t.substitute(access.address, k, lower);
      // A successful allocation can still carry its null alternative.
      // Select an object only if the entry guard settles that choice.
      Term obj = mem.object(base), c, x, y;
      // Each query checks reachability along the entire path so far.
      // Ask only if the chosen arm can give a concrete non-null object.
      Term offset = mem.offset(base);
      if (!sum.descending && !t.constant(offset)) {
        if (concreteObject(obj))
          streamObject = obj;
        continue;
      }
      if (t.projectedChoice(obj, c, x, y)) {
        if (concreteObject(x) && unreachable(t.land(entry.guard, t.lnot(c))))
          obj = x;
        else if (concreteObject(y) && unreachable(t.land(entry.guard, c)))
          obj = y;
      }
      if (outputs.size() == 1 && obj == mem.object(outputs.front().start) && t.constant(offset) &&
          offset != mem.offset(outputs.front().start))
        distinctStarts = true;
      if (concreteObject(obj) && none_of(outputs, [&](const Output &out) {
            return mem.object(out.start) == obj;
          }))
        outputs.push_back({mem.ptr(obj, offset)});
    }
    unsigned bits = mem.pointerBits();
    uint64_t bytes = mem.layout().getTypeStoreSize(sum.element);
    auto independentStreams = [&] {
      // A widened runtime index may have no SCEV recurrence and no
      // constant start. Streams only need a proposed destination object.
      Term object = outputs.empty() ? streamObject : mem.object(start);
      if (!object || outputs.size() > 1 || sum.filtered || !t.constant(lower)->isZero())
        return false;
      Term origin = mem.ptr(object, t.bv(0, bits));
      // Complete affine lanes already have a cheap direct proof. Only
      // try a wider group with an irregular tail if stream inversion fails.
      if (!proveStreams(effects, k, trips, origin, bytes, entry.guard, plan) &&
          !(sum.stride > bytes && sum.stride % bytes == 0 &&
            completedGroups(effects, entry.guard, k, trips, origin, bytes,
                            sum.stride / bytes, sum.descending, tile)))
        return false;
      start = origin;
      outputs.clear();
      return true;
    };
    if (outputs.empty())
      return independentStreams();
    start = outputs.front().start;
    if (outputs.size() == 1 && effects.size() > 1 && t.constant(lower)->isZero() &&
        sum.stride == bytes &&
        completedGroups(effects, entry.guard, k, trips, start, bytes, 1, sum.descending, tile)) {
      outputs.clear();
      return true;
    }
    if (sum.descending)
      return independentStreams();
    // With several distinct initial cells in one object, try the stream
    // proof before testing whether every write targets the same cell.
    if (distinctStarts) {
      if (independentStreams())
        return true;
      plan = WriterPlan{};
    }
    auto cell = [&](Term base, Term i) {
      Term n = enc.resize(t.sub(i, lower), bits, false);
      return mem.advance(base, t.mul(n, t.bv(sum.stride, bits)));
    };
    Term j = t.symbol("frame_index#" + std::to_string(summaryCount), s.mkBVSort(k.width()));
    Term elsewhere = t.land(t.land(t.lnot(t.ult(j, lower)), t.ult(j, trips)),
                            t.lnot(t.eq(j, k)));
    uint64_t size = mem.layout().getTypeStoreSize(sum.element);
    Term violation = t.boolean(false);
    for (auto &[guard, p, bytes, store, site, value] : effects) {
      Term bad = t.boolean(store);
      for (const Output &out : outputs) {
        Term here = cell(out.start, k);
        if (store) {
          bad = t.land(bad, t.lnot(t.eq(p, here)));
          continue;
        }
        if (bytes <= size && t.isTrue(t.eq(p, here)))
          continue;
        Term other = cell(out.start, j);
        // The written object is constant here. A read whose candidate
        // objects leave it out cannot meet it: the candidates cover every
        // object the read may reach, integer and environment provenance
        // included, as the loads that prepare() flushes for rely on. A
        // deferred thread address can still name a later allocation.
        const APInt *dst = t.constant(mem.object(other));
        if (dst && !mem.deferAddress && !mem.mayPointInto(p, dst->getZExtValue()))
          continue;
        Term same = t.eq(mem.object(p), mem.object(other));
        if (t.isFalse(same))
          continue;
        // Modular byte distances cover partial overlap and offset wrap.
        Term a = mem.offset(p), b = mem.offset(other);
        Term overlap = t.lor(t.ult(t.sub(a, b), t.bv(size, bits)),
                              t.ult(t.sub(b, a), t.bv(bytes, bits)));
        bad = t.lor(bad, t.land(elsewhere, t.land(same, overlap)));
      }
      violation = t.lor(violation, t.land(guard, bad));
    }
    return unreachable(violation) || (!distinctStarts && independentStreams());
  }

  // Walks the suffix of loop l at one nondet absolute index begin <= k < trips.
  // Keeps the prefix state and every suffix check, then leaves the loop with
  // its header values at trips and its suffix elements written at once
  // (memory.h). False, with nothing
  // walked, when l does not have the shape analysis/loops.h describes or a
  // value the summary needs has no term here: l is then unrolled.
  // Iterations up to which a loop with no store is unrolled when its count
  // is a constant.
  static constexpr uint64_t UnrolledChecks = analysis::Summary::UnrolledChecks;

  // The value phi takes after an iteration of its loop, from the header
  // values bound in enc, with loads answered by read. The body has no inner
  // loop, and its branches become choices. One that can leave the loop is
  // taken to stay, as every completed iteration does. Null when a value
  // needs anything but integer operations and loads.
  Term latchValue(FunctionInfo &fi, const PHINode &phi, function_ref<Term(LoadInst &)> read) {
    BasicBlock *header = const_cast<BasicBlock *>(phi.getParent());
    Loop *l = fi.li.getLoopFor(header);
    DenseMap<BasicBlock *, Term> reached{{header, t.boolean(true)}};
    SmallPtrSet<const Value *, 16> done;
    std::function<bool(Value *)> build;
    std::function<Term(BasicBlock *, BasicBlock *)> edge = [&](BasicBlock *from,
                                                              BasicBlock *to) -> Term {
      Term &known = reached[from];
      if (!known) {
        Term any = t.boolean(false);
        for (BasicBlock *pred : predecessors(from)) {
          Term in = edge(pred, from);
          if (!in)
            return {};
          any = t.lor(any, in);
        }
        reached[from] = any;
      }
      Term here = reached[from];
      if (isa<UncondBrInst>(from->getTerminator()))
        return here;
      auto *br = dyn_cast<CondBrInst>(from->getTerminator());
      if (!br)
        return {};
      BasicBlock *yes = br->getSuccessor(0), *no = br->getSuccessor(1);
      if (yes == no || !l->contains(yes) || !l->contains(no))
        return here;
      if (!build(br->getCondition()))
        return {};
      Term c = enc.value(br->getCondition());
      return t.land(here, to == yes ? c : t.lnot(c));
    };
    build = [&](Value *v) -> bool {
      if (isa<UndefValue, PoisonValue>(v))
        return false;
      auto *i = dyn_cast<Instruction>(v);
      if (!i || !l->contains(i) || (isa<PHINode>(i) && i->getParent() == header))
        return isa<Constant>(v) || enc.bound(v);
      if (!done.insert(v).second)
        return bool(enc.bound(v));
      if (auto *join = dyn_cast<PHINode>(i)) {
        Term value;
        for (auto [in, from] : zip(join->incoming_values(), join->blocks())) {
          Term taken = edge(from, join->getParent());
          if (!taken || !build(in))
            return false;
          value = value ? t.ite(taken, enc.value(in), value) : enc.value(in);
        }
        enc.bind(i, value);
        return true;
      }
      auto *result = dyn_cast<ExtractValueInst>(i);
      auto *checked = result && result->getIndices()[0] == 0
                          ? dyn_cast<WithOverflowInst>(result->getAggregateOperand())
                          : nullptr;
      if (!checked && !isa<BinaryOperator, CastInst, ICmpInst, SelectInst, GetElementPtrInst,
                           LoadInst>(i))
        return false;
      for (Value *op : checked ? checked->args() : i->operands())
        if (!build(op))
          return false;
      if (checked) {
        Term x = enc.value(checked->getLHS()), y = enc.value(checked->getRHS());
        auto op = checked->getBinaryOp();
        enc.bind(i, op == Instruction::Add   ? t.add(x, y)
                    : op == Instruction::Sub ? t.sub(x, y)
                                             : t.mul(x, y));
      } else if (auto *load = dyn_cast<LoadInst>(i)) {
        Term value = read(*load);
        if (!value)
          return false;
        enc.bind(load, value);
      } else {
        enc.encode(*i);
      }
      return true;
    };
    Value *next = phi.getIncomingValueForBlock(l->getLoopLatch());
    return build(next) ? enc.value(next) : Term();
  }

  // What an iteration adds to the accumulator phi, modulo its width. Null
  // unless that amount is the same for every value of the accumulator.
  Term foldStep(FunctionInfo &fi, const PHINode &phi, function_ref<Term(LoadInst &)> read) {
    unsigned w = phi.getType()->getIntegerBitWidth();
    Term before = t.symbol("fold.before#" + std::to_string(w), s.mkBVSort(w));
    enc.bind(&phi, before);
    Term after = latchValue(fi, phi, read);
    if (!after || !after.isBV())
      return {};
    Term step = t.substitute(after, before, t.bv(0, w));
    return unreachable(t.lnot(t.eq(after, t.add(before, step)))) ? step : Term();
  }

  // The step of the accumulator phi as a term over the element its loop
  // reads. Any term gives an exact ghost sum, so what this one means to the
  // reader is left to foldTotal, which compares it with the reader's step.
  Term foldWeight(const PHINode &phi, Term element) {
    auto mark = enc.markBindings();
    auto saved = std::exchange(enc.facts, encode::Encoder::Facts{});
    llvm::scope_exit restore([&] {
      enc.restoreBindings(mark);
      enc.facts = std::move(saved);
    });
    for (const PHINode &other : phi.getParent()->phis()) {
      if (!other.getType()->isIntegerTy() || other.getType()->isIntegerTy(1))
        return {};
      unsigned w = other.getType()->getIntegerBitWidth();
      enc.bind(&other, t.symbol("ghost.header#" + std::to_string(w), s.mkBVSort(w)));
    }
    Term step = foldStep(info(*const_cast<Function *>(phi.getFunction())), phi,
                         [&](LoadInst &load) {
                           return load.getType()->isIntegerTy(element.width()) ? element : Term();
                         });
    if (!step || t.substitute(step, element, t.bv(0, element.width())) == step)
      return {};
    return step;
  }

  // What iteration k of a fold adds, and what all of them add, modulo the
  // accumulator's width.
  struct FoldSum {
    Term step, total;
  };

  // The final sum of a fold. A ghost sum the array's writer kept is exact
  // when it covers the same elements of the same memory version with the
  // same step. Otherwise folds are only related to each other, by comparing
  // their steps at one arbitrary index, and the fresh total is an
  // overapproximation, used only by the safety induction step; it must
  // never produce a reachable counterexample in the base walk.
  std::optional<FoldSum> foldTotal(Frame &frame, FunctionInfo &fi, Loop *l,
                                   const analysis::Summary &sum, memory::State state,
                                   Term trips, Term k, Term guard, bool selected) {
    auto mark = enc.markBindings();
    auto saved = std::exchange(enc.facts, encode::Encoder::Facts{});
    llvm::scope_exit restore([&] {
      enc.restoreBindings(mark);
      enc.facts = std::move(saved);
    });
    Term &index = foldIndices[trips.width()];
    if (!index)
      index = enc.fresh(IntegerType::get(sum.fold->getContext(), trips.width()), "fold.index");
    for (PHINode &phi : l->getHeader()->phis()) {
      if (&phi == sum.fold)
        continue;
      Term value = evaluate(frame, fi, fi.loops->scev().getSCEV(&phi), l, index);
      if (!value)
        return {};
      enc.bind(&phi, value);
    }
    auto read = [&](LoadInst &load) {
      return mem.load(state, enc.value(load.getPointerOperand()), load.getType());
    };
    Term element = foldStep(fi, *sum.fold, read);
    if (!element)
      return {};
    FoldSum result{t.substitute(element, index, k), {}};
    unsigned bits = mem.pointerBits();
    if (trips.width() <= bits)
      for (const auto &g : state.predicateCounts) {
        if (!g.matches(state) || g.count.width() != element.width())
          continue;
        unsigned bytes = mem.layout().getTypeStoreSize(g.type);
        auto offset = [&](Term n) { return t.mul(enc.resize(n, bits, false), t.bv(bytes, bits)); };
        auto summed = state;
        Term value = mem.load(summed, mem.advance(g.base, offset(index)), g.type);
        Term same = t.eq(element, t.substitute(g.weight, g.element, value));
        Term fits = t.ule(enc.resize(trips, bits, false),
                          t.bv(APInt::getMaxValue(bits).udiv(APInt(bits, bytes))));
        Term valid = t.land(fits, t.land(g.valid, t.eq(g.end, offset(trips))));
        if (unreachable(t.land(guard, t.lnot(valid))) &&
            unreachable(t.land(t.land(guard, t.ult(index, trips)), t.lnot(same)))) {
          result.total = g.count;
          return result;
        }
      }
    // Only the loop's exit can use a total that is not known.
    if (sum.observed)
      return {};
    // Two folds over the same indices whose steps always agree, or always
    // cancel, have the same total or opposite ones.
    Term total, zero = t.bv(0, element.width());
    auto always = [&](Term same) {
      return unreachable(t.land(t.ult(index, trips), t.lnot(same)));
    };
    for (const auto &fold : folds) {
      if (fold.trips != trips || fold.total.width() != element.width())
        continue;
      if (always(t.eq(fold.element, element)))
        total = fold.total;
      else if (always(t.eq(t.add(fold.element, element), zero)))
        total = t.sub(zero, fold.total);
      else
        continue;
      break;
    }
    if (!total) {
      // A prefix can name an unknown sum so that a later fold can share
      // or cancel it. At the step under proof, a fresh sum would discard
      // the header invariants without supplying a relation at the exit.
      // Keep the ordinary transition unless checked arithmetic supplies
      // bounds on the partial and final sums below.
      if (selected && !sum.checked)
        return {};
      total = enc.fresh(sum.fold->getType(), "fold.total");
      folds.push_back({element, trips, total});
    }
    result.total = t.ite(t.eq(trips, t.bv(0, trips.width())), zero, total);
    return result;
  }

  bool summarise(Frame &frame, FunctionInfo &fi, Loop *l, unsigned begin, bool selected,
                 bool *deferredNondet = nullptr,
                 const analysis::Loops::Domain *domain = nullptr) {
    // A transition requested inside l must still be visited.
    // One summary at a time: a loop in a function the iteration calls is unrolled.
    if (threads || summary || (iterated && l->contains(iterated)))
      return false;
    BasicBlock *header = l->getHeader();
    auto in = frame.arrivals.find(header);
    if (in == frame.arrivals.end() || in->second.empty())
      return false;
    analysis::Loops &loops = loopsFor(fi, *header->getParent());
    const analysis::Summary *found = domain ? &domain->effect : loops.summary(l);
    if (!found)
      return false;
    const analysis::Summary &sum = *found;
    if (!sum.exit &&
        (begin || opts.induction || opts.inputProbe || (opts.pragmaBounds && opts.unwind) ||
         !opts.loopBounds.empty() || opts.property == Property::Termination))
      return false;
    if (sum.filtered && !domain && (!opts.boundedReduction || begin))
      return false;
    if (sum.reduction && (begin || opts.induction || opts.property != Property::UnreachCall ||
                          analysis::selfByteCopy(*sum.reduction)))
      return false;
    // One accumulator can be both: a sum in the step, a bounded reduction
    // in the base.
    const bool fold = sum.fold && (opts.induction || !sum.bounded);
    const bool bounded = sum.bounded && !fold;
    if (bounded && (!opts.boundedReduction || begin || opts.induction))
      return false;
    // A preceding writer needs one frame proof per step. Inside the
    // selected loop each visit would need a fresh proof under its guard.
    // Keep the transition there before changing range-analysis caches.
    if (sum.proveFrame && (iterating || opts.property == Property::Termination ||
                           (opts.induction && innerInvocation(l))))
      return false;
    // Abstract totals are proof hypotheses, never base-case executions.
    if (fold && (!opts.induction || begin ||
                 (opts.property != Property::UnreachCall &&
                  opts.property != Property::NoOverflow)))
      return false;
    if (!opts.summarise && !fold)
      return false;
    // A call resumes loop() at every back edge. Try the dynamic frame
    // and span proof once at entry, not on every suffix of a refused loop.
    if (begin && (sum.proveFrame || sum.checkSpan))
      return false;
    // A loop that only checks or counts, a few times, unrolls into reads at
    // constant indices that fold, where a summary leaves the solver a read
    // at a nondet index (survey 2026-11-23-array-loop-summaries).
    if (sum.exit && !sum.element && !fold)
      if (auto *c = dyn_cast<SCEVConstant>(sum.trips); c && c->getAPInt().ule(UnrolledChecks))
        return false;
    // With no store, no load or call (they have checks) and no exit but
    // the header's, an iteration has nothing to walk: the loop is only its
    // header's values after the last one. Its inner loops are not walked
    // either: they need only end, after the count SCEV used for those values.
    bool walk = fold || sum.element || l->getExitingBlock() != header ||
                any_of(l->blocks(), [](BasicBlock *bb) {
                  return any_of(*bb, [](Instruction &i) {
                    return isa<LoadInst>(i) || (isa<CallBase>(i) && !isa<IntrinsicInst>(i));
                  });
                });
    Loop *iteration = domain ? domain->axes.back().loop : l;
    SmallVector<Loop *, 4> nested(l->getSubLoops().begin(), l->getSubLoops().end());
    for (Function *f : sum.nestedCallees)
      for (Loop *inner : info(*f).li)
        nested.push_back(inner);
    while (!nested.empty()) {
      Loop *sub = nested.pop_back_val();
      // An abstract child supplies an arbitrary exit, not a function of
      // the representative index that can be reused at every element.
      if (is_contained(opts.abstractInner, sub->getHeader()))
        return false;
      if (!walk || domain) {
        if (isa<SCEVCouldNotCompute>(loops.scev().getBackedgeTakenCount(sub)))
          return false;
        nested.append(sub->getSubLoops().begin(), sub->getSubLoops().end());
        continue;
      }
      auto *owner = sub->getHeader()->getParent();
      auto &nestedInfo = info(*owner);
      // Only a bound is needed here. boundedBackedges also estimates
      // concrete unrolling work and rejects defined calls; the effect
      // audit has already visited those callees and queued their loops.
      // The frame probe below must still complete without a path cut.
      auto *bound = dyn_cast<SCEVConstant>(
          loopsFor(nestedInfo, *owner).scev().getConstantMaxBackedgeTakenCount(sub));
      if (!bound || bound->getAPInt().ugt(UnrolledChecks))
        return false;
      uint64_t be = bound->getAPInt().getZExtValue();
      // The iteration we summarise must reach its store: a cut inner loop
      // would otherwise leave an unwritten array at the outer loop's exit.
      std::optional<int> pragma;
      if (opts.pragmaBounds) {
        pragma = getOptionalIntLoopAttribute(sub, "llvm.loop.unroll.count");
        if (!pragma && getBooleanLoopAttribute(sub, "llvm.loop.unroll.enable"))
          pragma = 0;
      }
      auto set = opts.loopBounds.find(
          {ir::functionAt(sub->getStartLoc(), owner->getName()).str(),
           nestedInfo.loopNumber.lookup(sub)});
      unsigned limit = pragma                         ? *pragma
                       : set != opts.loopBounds.end() ? set->second
                                                      : opts.unwind;
      // Exact composition consumes the entire nested transition. There
      // is no representative iteration to cut at the unwind limit.
      if (limit && be >= limit && sum.finalValues.empty()) {
        if (deferredNondet)
          *deferredNondet = sum.nondet;
        // A frame or span proof needs the original entry. A checkpoint
        // inside this loop would permanently bypass that proof, even once
        // the growing bound covers the entire nested transition.
        if (incremental && (sum.proveFrame || sum.checkSpan) && !pragma &&
            set == opts.loopBounds.end() && opts.nextBound && opts.nextBound(limit) > limit)
          retryFrame = true;
        return false;
      }
      nested.append(sub->getSubLoops().begin(), sub->getSubLoops().end());
    }
    bool readRanges = t.readRanges();
    // Keep an array writer's products in the same ring as the reader's.
    auto keepWidths = t.keepSummaryWidths((sum.element || summaryCount) && !opts.induction &&
                                          opts.property == Property::UnreachCall);
    if (sum.element)
      t.setReadRanges(true);
    auto restoreReadRanges = scope_exit([&] { t.setReadRanges(readRanges); });
    ScalarEvolution &se = loops.scev();
    bindInputs(fi, l, se);
    if (auto *div = sum.quotient) {
      auto *lhs = div->getOperand(0);
      Term x = isa<Instruction>(lhs) || isa<Argument>(lhs) ? enc.bound(lhs)
                                                           : enc.value(lhs);
      if (!x)
        return false;
      auto *factor = cast<ConstantInt>(div->getOperand(1));
      inputs[se.getSCEV(div)] = t.sdiv(x, t.bv(factor->getValue()));
    }
    Term trips = evaluate(frame, fi, sum.trips, l, {});
    if (!trips)
      return false;
    // A loop that only checks or counts, a few times, unrolls into reads at
    // constant indices that fold, where a summary leaves the solver a read
    // at a nondet index (survey 2026-11-23-array-loop-summaries).
    if (const APInt *n = t.constant(trips); sum.exit && !sum.element && !fold && n && n->ule(UnrolledChecks))
      return false;
    // A declined proof can still leave bounds on its index in Terms.
    ++summaryCount;
    Term k = walk ? t.symbol("loop_index#" + std::to_string(summaryCount),
                             s.mkBVSort(domain ? mem.pointerBits() : trips.width()))
                  : Term();
    // The header's phis in iteration k and after the last one, and the
    // values the exit takes from the header.
    SmallVector<Term, 2> first;
    SmallVector<std::pair<Value *, Term>, 4> last;
    Term folded, partial, partialBound, exitBound;
    if (fold) {
      Term guard = anyGuard(in->second);
      auto state = merged(in->second, guard);
      auto folding = foldTotal(frame, fi, l, sum, state, trips, k, guard, selected);
      if (!folding)
        return false;
      Term initial = enc.value(sum.fold->getIncomingValueForBlock(l->getLoopPreheader()));
      folded = t.add(initial, folding->total);
      // Unless the steps can wrap, a partial sum and the next step stay
      // within the total. One more bit keeps that addition exact.
      if (sum.observed && !sum.checked) {
        partial = enc.fresh(sum.fold->getType(), "fold.partial");
        unsigned w = partial.width(), wide = w + trips.width();
        Term inside = t.land(guard, t.ult(k, trips));
        Term most = t.bv(APInt::getMaxValue(w).zext(wide));
        if (auto r = t.range(folding->step);
            r && unreachable(t.land(inside, t.ugt(t.mul(t.zext(trips, w), t.bv(r->hi, wide)), most))))
          partialBound = t.ule(t.add(t.zext(t.sub(partial, initial), 1), t.zext(folding->step, 1)),
                               t.zext(folding->total, 1));
      }
      // Before the first overflow, n checked updates have moved the total
      // by n addends, each in [low, high], computed without wrapping. Bound
      // the representative partial total and the exit's total so. An
      // earlier overflow is the representative iteration's own check.
      // Widening the bounds to powers of two keeps the products shifts.
      if (sum.checked) {
        partial = enc.fresh(sum.fold->getType(), "fold.partial");
        unsigned w = partial.width(), wide = w + k.width() + 2;
        auto ext = [&](const Term &x) {
          return sum.checkSigned ? t.sext(x, wide - w) : t.zext(x, wide - w);
        };
        auto power = [&](APInt c, bool up) {
          c = c.sext(wide);
          if (up ? c.isNonPositive() : c.isNonNegative())
            return t.bv(APInt::getZero(wide));
          APInt p = APInt::getOneBitSet(wide, c.abs().ceilLogBase2());
          return t.bv(up ? p : -p);
        };
        auto moved = [&](const Term &total, const Term &n) {
          Term d = t.sub(ext(total), ext(initial));
          Term m = t.zext(n, wide - n.width());
          return t.land(t.sle(t.mul(m, power(sum.low, false)), d),
                        t.sle(d, t.mul(m, power(sum.high, true))));
        };
        partialBound = moved(partial, k);
        exitBound = moved(folded, trips);
      }
    }
    if (bounded) {
      partial = enc.fresh(sum.bounded->getType(), "bounded.partial");
      folded = enc.fresh(sum.bounded->getType(), "bounded.exit");
    }
    ValueToSCEVMapTy recurrences = sum.recurrences; // the rewriter takes it mutable
    auto at = [&](Value *v, const Term &n) {
      if (const SCEV *final = sum.finalValues.lookup(v))
        return evaluate(frame, fi, final, l, {});
      if ((fold && v == sum.fold) || (bounded && v == sum.bounded))
        return n == trips ? folded : partial ? partial : t.bv(0, folded.width());
      return se.isSCEVable(v->getType())
                 ? evaluate(frame, fi,
                            SCEVParameterRewriter::rewrite(se.getSCEV(v), se, recurrences),
                            l, n)
                 : Term();
    };
    for (PHINode &phi : header->phis()) {
      if (walk && !domain)
        first.push_back(at(&phi, k));
      if (sum.exit)
        last.push_back({&phi, at(&phi, trips)});
    }
    if (sum.exit && !sum.finalVisit)
      for (PHINode &phi : sum.exit->phis())
        if (auto *v = dyn_cast<Instruction>(phi.getIncomingValueForBlock(header)); v && l->contains(v))
          last.push_back({v, at(v, trips)});
    SmallVector<std::pair<Value *, Term>, 4> coordinates;
    bool physical = false;
    Term footprint = t.boolean(true);
    if (domain) {
      // Streams sharing a projection can all use the physical cell
      // number. This avoids converting a source address to coordinates
      // and back when reading a previously copied element.
      const auto &reference = domain->streams.front();
      physical = !reference.projection.empty() &&
          llvm::all_of(domain->streams, [&](const auto &stream) {
            return stream.projection == reference.projection;
          });
      trips = t.bv(physical ? reference.cells : domain->size, k.width());
      DenseMap<const Loop *, Term> indices;
      Term q = k;
      if (physical) {
        // Only cells inside the span are observed. Compute quotient
        // and remainder at the width of the largest possible cell.
        t.bound(k, reference.cells);
        for (auto [axis, dimension] :
             llvm::zip_equal(domain->axes, reverse(reference.projection))) {
          Term pitch = t.bv(dimension.second, k.width());
          Term x = t.udiv(q, pitch);
          q = t.urem(q, pitch);
          indices[axis.loop] = x;
          // The enclosing span already bounds the outer coordinate.
          if (axis.loop != l)
            footprint = t.land(footprint, t.ult(x, t.bv(axis.count, k.width())));
        }
      } else {
        for (auto [axis, count] : reverse(domain->axes)) {
          Term n = t.bv(count, k.width());
          indices[axis] = axis == l ? q : t.urem(q, n);
          if (axis != l)
            q = t.udiv(q, n);
        }
      }
      auto coordinate = [&](Value *v) {
        return se.isSCEVable(v->getType())
                   ? evaluate(frame, fi, se.getSCEV(v), l, {}, &indices)
                   : Term();
      };
      for (auto &phi : iteration->getHeader()->phis())
        first.push_back(coordinate(&phi));
      SmallPtrSet<Value *, 8> seen;
      for (auto *bb : iteration->blocks())
        for (auto &inst : *bb)
          for (Value *op : inst.operands())
            if (auto *i = dyn_cast<Instruction>(op);
                i && l->contains(i) && !iteration->contains(i) && seen.insert(i).second) {
              Term v = coordinate(i);
              if (!v)
                return false;
              coordinates.emplace_back(i, v);
            }
    }
    // The trip count has the loop's own width; a resume point it cannot
    // represent leaves the loop unrolled.
    if (trips.width() < 32 && begin >> trips.width())
      return false;
    Term lower = t.bv(begin, trips.width());
    Term remaining = t.ite(t.ult(lower, trips), t.sub(trips, lower), t.bv(0, trips.width()));
    Term start;
    if (sum.address && !domain) {
      start = evaluate(frame, fi, sum.address->getStart(), l, {});
      if (start)
        start = mem.advance(start, t.bv(uint64_t(begin) * sum.stride, mem.pointerBits()));
    }
    if (llvm::any_of(first, [](const Term &v) { return !v; }) ||
        llvm::any_of(last, [](const auto &v) { return !v.second; }))
      return false;

    auto &arrivals = in->second;
    Term guard = anyGuard(arrivals);
    memory::State st = merged(arrivals, guard);
    // The iteration's facts hold only in it, and the loop may not run.
    encode::Encoder::Facts facts = common(arrivals), inside = facts;
    Term body = t.boolean(false);
    if (walk) {
      // k remains an absolute iteration number; the checkpoint already owns
      // every effect before begin, including its checks and nondet bindings.
      Term inRange = t.land(t.lnot(t.ult(k, lower)), t.ult(k, trips));
      inRange = t.land(inRange, footprint);
      body = t.land(guard, inRange);
      if (partialBound)
        body = t.land(body, partialBound);
      enc.learn(inRange, inside);
      // Every term with k counts only under body, or as a suffix element
      // the loop wrote. The memory lambda substitutes begin + n for k,
      // with n < remaining, so the same range holds there.
      if (const APInt *n = t.constant(trips); n && !n->isZero() && n->getActiveBits() <= 64)
        t.bound(k, n->getZExtValue());
    }
    if (!sum.exit && !t.isFalse(body)) {
      // A declined probe must not leave solver constraints on the prefix.
      auto constraints = t.markConstraints();
      auto layout = mem.markLayout();
      auto objects = mem.markObjects();
      auto restore = scope_exit([&] {
        t.rollbackConstraints(constraints);
        unsatGuards.clear();
        mem.rollbackObjects(objects);
        mem.rollbackLayout(std::move(layout));
      });
      if (!proveVisits(fi, l, arrivals, st, guard, k, trips, body, at))
        return false;
    }
    Term closed;
    bool seed = false;
    Outputs outputs;
    DenseMap<const LoadInst *, Term> linearReads;
    WriterPlan plan;
    Tile &tile = plan.tile;
    Streams &streams = plan.streams;
    std::optional<memory::State> representative;
    Scan scan;
    if (bounded) {
      if (t.isFalse(body))
        return false;
      Term initial = enc.value(sum.bounded->getIncomingValueForBlock(l->getLoopPreheader()));
      if (sum.scan)
        scan.start = evaluate(frame, fi, sum.scan->getStart(), l, {});
      exitBound = scanBound(fi, l, sum, {body, first, st, inside}, k, trips, initial,
                            partial, folded, guard, scan);
      if (!exitBound)
        return false;
      *opts.boundedReduction = true;
    }
    if (sum.reduction && !t.isFalse(body)) {
      Term cell = enc.value(sum.reduction->getPointerOperand());
      if (!t.constant(mem.object(cell)) || !t.constant(mem.offset(cell)))
        return false;
      Term initial = mem.load(st, cell, sum.element);
      Term zero = t.bv(0, k.width()), entered = t.land(guard, t.ult(zero, trips));
      SmallVector<Term, 2> startPhis;
      for (PHINode &phi : header->phis())
        startPhis.push_back(enc.value(phi.getIncomingValueForBlock(l->getLoopPreheader())));
      Term delta, next;
      memory::State probe = st;
      mem.store(probe, cell, t.bv(0, initial.width()), sum.element);
      if (!reductionStep(fi, l, sum, {entered, startPhis, probe, facts}, zero, delta))
        return false;
      Term x = enc.fresh(sum.element, "reduction.value");
      mem.store(probe, cell, x, sum.element);
      if (!reductionStep(fi, l, sum, {body, first, probe, inside}, k, next))
        return false;
      Term limit;
      if (!polynomialIdentity(body, next, t.add(x, delta)) &&
          !unreachable(t.land(body, t.lnot(t.eq(next, t.add(x, delta)))))) {
        if (!opts.boundedReduction)
          return false;
        // The first store can reset the cell. Bound the change at every
        // subsequent index and every possible accumulator, then recompute
        // the first store on the actual incoming value.
        limit = reductionLimit(t.land(body, t.ult(zero, k)), t.sub(next, x));
        if (!limit)
          return false;
        mem.store(probe, cell, initial, sum.element);
        if (!reductionStep(fi, l, sum, {entered, startPhis, probe, facts}, zero, delta))
          return false;
        *opts.boundedReduction = true;
      }
      auto prefix = [&](Term n) {
        if (!limit)
          return t.add(initial, t.mul(enc.resize(n, initial.width(), false), delta));
        // Each concrete prefix of n >= 1 stores is the first value plus
        // a modular offset at most (n - 1) * limit. Use a wide product so
        // wrapping the bound never excludes a real offset. The body and
        // exit get independent offsets. Zero trips keep the incoming cell.
        unsigned w = initial.width();
        Term offset = enc.fresh(sum.element, "reduction.offset");
        Term count = t.zext(t.sub(n, t.bv(1, n.width())), w);
        Term extent = t.mul(count, t.zext(limit, n.width()));
        Term value = t.ite(t.ule(t.zext(offset, n.width()), extent), offset, t.bv(0, w));
        return t.ite(t.eq(n, zero), initial, t.add(delta, value));
      };
      representative.emplace(st);
      bool address = mayBeAddress(sum.reduction->getValueOperand()) ||
                     holdsAddress(st, cell, sum.element);
      mem.store(*representative, cell, prefix(k), sum.element, 0, address);
      auto after = st;
      mem.store(after, cell, prefix(trips), sum.element, 0, address);
      // Expose the closed form only when the empty path is impossible.
      st = unreachable(t.land(guard, t.eq(zero, trips)))
               ? after
               : mem.ite(t.ult(zero, trips), after, st);
    } else if (domain) {
      // One advancing stream per destination object. A load may only
      // observe an object unchanged throughout the entire nest.
      DenseSet<uint64_t> reads, writes;
      for (const auto &range : domain->streams) {
        Term p = evaluate(frame, fi, range.start, l, {});
        if (!p || !mem.flatObject(p) || !t.constant(mem.offset(p)) ||
            !t.isTrue(mem.readable(st, p, range.bytes)) ||
            !t.isTrue(mem.aligned(p, range.align)))
          return false;
        uint64_t id = t.constant(mem.object(p))->getZExtValue();
        if (!range.read) {
          if (!mem.readOnly(p).empty() || reads.contains(id) || !writes.insert(id).second)
            return false;
          outputs.push_back({p, {}, {}, &range});
        } else {
          if (writes.contains(id))
            return false;
          reads.insert(id);
          // For a linear stream the address is already known as a
          // function of k. Reconstructing and then recombining every
          // coordinate would put a divider into every later read.
          if (physical || range.projection.empty())
            linearReads[range.read] = mem.advance(p, t.mul(k, t.bv(range.stride, k.width())));
        }
      }
      for (auto &[value, term] : coordinates)
        enc.bind(value, term);
    } else if (sum.element && !t.isFalse(body)) {
      bool frameOK = !sum.proveFrame || provesFrame(fi, l, sum, {body, first, st, inside},
                                                     k, lower, trips, start, plan, outputs);
      if (!tile.lanes && streams.empty() && sum.checkSpan) {
        unsigned bits = mem.pointerBits();
        APInt max = APInt::getMaxValue(bits).udiv(APInt(bits, sum.stride));
        if (max.getActiveBits() < trips.width() &&
            !unreachable(t.land(guard, t.ugt(trips, t.bv(max.zextOrTrunc(trips.width()))))))
          return false;
      }
      if (!frameOK) {
        if (begin || opts.induction || opts.property != Property::UnreachCall || !start ||
            !t.constant(mem.object(start)) || t.constant(mem.object(start))->isZero() ||
            !carried(fi, l, sum, {body, first, st, inside}, start, k, closed, seed, representative))
          return false;
        outputs.clear();
        outputs.push_back({start});
      }
      if (outputs.size() > 1 && sum.nondet && !sum.filtered && t.constant(trips) &&
          feedsExplicitScan(fi, l))
        return false;
      if (!sum.proveFrame)
        outputs.push_back({start});
      if (tile.lanes && !mem.canSummariseFields(tile.start, tile.bytes,
                                                enc.resize(trips, mem.pointerBits(), false),
                                                mem.layout().getTypeStoreSize(sum.element)))
        return false;
      if (tile.lanes)
        start = tile.start;
      for (const Output &out : outputs) {
        const APInt *object = out.start ? t.constant(mem.object(out.start)) : nullptr;
        if (!object || object->isZero() ||
            !mem.canSummariseFields(out.start, sum.stride, enc.resize(trips, mem.pointerBits(), false),
                                    mem.layout().getTypeStoreSize(sum.element)))
          return false;
      }
    }
    frame.arrivals.erase(header);
    // Keep this separate from nondet ranges, whose witnesses can replay
    // an entry iteration. A scalar model state is not a concrete prefix replay.
    if (sum.exit && !opts.induction && !sum.element && !sum.nondet) {
      Term entered = t.land(guard, t.ult(lower, trips));
      if (!t.isFalse(entered))
        trace.add(Step::ScalarSummary, entered,
                  ir::location(l->getStartLoc(), header->getParent()->getName()), "");
    }
    if (!t.isFalse(body)) {
      // Keep exits from the prefix separate from this iteration's exit.
      SmallVector<Arrival, 2> prefixExits;
      if (sum.exit) {
        prefixExits = std::move(frame.arrivals[sum.exit]);
        frame.arrivals.erase(sum.exit);
      }
      auto *bodyHeader = iteration->getHeader();
      frame.arrivals[bodyHeader].push_back({body, first, representative ? *representative : st, inside});
      size_t traceBegin = trace.size();
      if (sum.filtered && !domain)
        *opts.boundedReduction = true;
      summary = Summarising{k, outputs};
      summary->linearReads = std::move(linearReads);
      summary->copies = std::move(plan.copies);
      if (!streams.empty()) {
        summary->written = t.boolean(false);
        if (!summary->copies.empty())
          summary->touched = t.boolean(false);
      }
      if (tile.lanes || !streams.empty())
        summary->target =
            t.symbol("summary_offset#" + std::to_string(summaryCount),
                     s.mkBVSort(mem.pointerBits()));
      summary->filtered = sum.filtered;
      summary->periodic = !sum.exit;
      size_t baseDepth = callStack.size();
      region(frame, fi, iteration);
      drive(frame, iteration, baseDepth);
      // Counterexamples also need to distinguish a symbolic iteration from
      // a concrete prefix, including when no witness was requested.
      if (!opts.induction && (sum.element || sum.nondet))
        trace.summarise(traceBegin, k, trips, guard, lower);
      if (tile.lanes) {
        unsigned bits = mem.pointerBits();
        unsigned periodBits = bits - Log2_32(tile.bytes);
        unsigned wide =
            std::max(bits, trips.width() + Log2_32_Ceil(tile.lanes));
        Term total =
            t.mul(enc.resize(trips, wide, false), t.bv(tile.lanes, wide));
        if (tile.tail)
          total = t.ite(t.eq(total, t.bv(0, wide)), total,
                        t.add(total, t.bv(tile.tail, wide)));
        Term period = t.bv(uint64_t(1) << periodBits, wide);
        Term count =
            enc.resize(t.ite(t.ult(total, period), total, period), bits, false);
        mem.summarise(
            st, start, tile.bytes, sum.element, count,
            [&t = t, total, periodBits, k, tile,
             offset = mem.offset(start), target = summary->target,
             value = summary->value](const Term &n) {
              auto writer = tileWriter(t, tile, total, periodBits, k.width(), n);
              Term address = t.add(offset, t.mul(n, t.bv(tile.bytes, n.width())));
              return writer.bind(t, k, value, target, address);
            }, memory::Memory::ProvenanceWrites::All, {}, summary->address);
      } else if (!streams.empty()) {
        unsigned bits = mem.pointerBits();
        uint64_t bytes = mem.layout().getTypeStoreSize(sum.element);
        Term count = t.bv(uint64_t(1) << (bits - Log2_64(bytes)), bits);
        memory::Memory::Touched touched;
        if (summary->touched)
          touched = [&t = t, k, trips, bytes, streams, target = summary->target,
                     stores = summary->touched](const Term &n) {
            Term address = t.mul(n, t.bv(bytes, n.width()));
            return streamWriter(t, streams, k, trips, target, stores, address).replaces;
          };
        mem.summarise(
            st, start, bytes, sum.element, count,
            [&t = t, k, trips, bytes, streams = std::move(streams),
             target = summary->target, written = summary->written,
             value = summary->value](const Term &n) {
              Term address = t.mul(n, t.bv(bytes, n.width()));
              auto writer = streamWriter(t, streams, k, trips, target, written, address);
              return writer.bind(t, k, value, target, address);
            }, memory::Memory::ProvenanceWrites::Stored, std::move(touched), summary->address);
      }
      // Drop the back edge and the iteration's own exit.
      frame.arrivals.erase(bodyHeader);
      if (iteration != l)
        frame.arrivals.erase(iteration->getExitBlock());
      if (sum.exit)
        frame.arrivals[sum.exit] = std::move(prefixExits);
      if (sum.filtered) {
        // All outputs must preserve the same nondeterministic inputs on
        // completed iterations. A rejected input cannot reach the suffix.
        // Pick one common replacement tuple for these proof-only paths.
        Term accepted = t.boolean(true);
        for (const Output &out : outputs)
          if (out.written)
            accepted = t.land(accepted, out.written);
        SmallVector<std::pair<Term, Term>, 4> replacements;
        if (summary->inputs.size() > 1 && outputs.size() > 1) {
          // Independent lower endpoints can violate relations between
          // inputs. Try a common model. It need not satisfy the filter at
          // another index because only the rejected arm uses these values.
          if (encode::checked(s, s.checkSatAssuming({t.queryTerm(accepted)})) ==
              camada::CheckResult::SAT) {
            solver::Model model(s, t);
            for (Term input : summary->inputs)
              if (const auto *v = model.value(input))
                replacements.emplace_back(input, t.bv(*v));
          }
        }
        if (replacements.empty()) {
          auto bounds = inside;
          enc.learn(accepted, bounds);
          for (Term input : summary->inputs)
            if (auto b = enc.known(bounds, input))
              replacements.emplace_back(input, t.bv(b->ulo, input.width()));
        }
        for (Output &out : outputs) {
          if (!out.written)
            continue;
          Term fallback = out.value;
          for (auto [input, value] : replacements)
            fallback = t.substitute(fallback, input, value);
          // A filter after this store rejects the iteration as well, so
          // every output switches to the replacement tuple together.
          out.value = t.ite(accepted, out.value, fallback);
          out.written = t.boolean(true);
        }
      }
      bool address = summary->address;
      summary.reset();
      if (closed) {
        outputs.front().written = t.boolean(true);
        outputs.front().value = closed;
      }
      // Capture every value from the same representative execution
      // before installing any of the output lambdas.
      for (const Output &out : outputs) {
        if (!out.written)
          continue;
        Term start = out.start, stored = out.written, bits = out.value;
        unsigned width = k.width(), ptrBits = mem.pointerBits();
        uint64_t stride = out.stream ? out.stream->stride : sum.stride;
        SmallVector<std::pair<uint64_t, uint64_t>, 2> axes;
        if (physical)
          stored = t.land(stored, footprint);
        else if (out.stream)
          axes = out.stream->projection;
        // An unconditional contiguous zero fill needs no indexed lambda. A later concrete
        // update can otherwise leave the entire computation symbolic.
        if (!physical && axes.empty() && outputs.size() > 1 && stored == body && t.constant(bits) &&
            t.constant(bits)->isZero() && sum.element->getIntegerBitWidth() == 8 * stride &&
            mem.flatObject(start)) {
          const APInt *count = t.constant(remaining);
          if (count && count->getActiveBits() <= 64 &&
              count->getZExtValue() <= UINT64_MAX / stride) {
            mem.set(st, start, t.bv(0, 8), count->getZExtValue() * stride);
            continue;
          }
        }
        Term count = out.stream ? t.bv(out.stream->cells, ptrBits)
                                : enc.resize(remaining, ptrBits, false);
        if (seed) {
          start = mem.ptr(mem.object(start), t.bv(0, ptrBits));
          count = t.add(count, t.bv(1, ptrBits));
        }
        mem.summarise(st, start, stride, sum.element, count,
                      [&t = t, k, lower, width, ptrBits, stored, bits,
                       axes = std::move(axes)](Term n) {
                        Term i = width < ptrBits   ? t.extract(n, width - 1, 0)
                                       : width > ptrBits ? t.zext(n, width - ptrBits)
                                                         : n;
                        // Memory numbers elements from the suffix start.
                        Term hit = t.boolean(true);
                        if (!axes.empty()) {
                          // Recover the tuple from the physical offset.
                          // Out-of-range coordinates name padding.
                          i = t.bv(0, width);
                          for (auto [count, pitch] : reverse(axes)) {
                            Term step = t.bv(pitch, width), size = t.bv(count, width);
                            Term x = t.udiv(n, step);
                            n = t.urem(n, step);
                            hit = t.land(hit, t.ult(x, size));
                            i = t.add(t.mul(i, size), x);
                          }
                        }
                        i = t.add(i, lower);
                        LastWriter writer{i, t.land(hit, t.substitute(stored, k, i))};
                        return writer.bind(t, k, bits);
                      }, seed ? memory::Memory::ProvenanceWrites::PreserveFirst
                              : memory::Memory::ProvenanceWrites::Stored, {}, address);
      }
    }
    if (scan.valid) {
      // Only change impossible inputs. Every real completed execution
      // keeps the original bytes and provenance at every scanned index.
      unsigned bits = mem.pointerBits();
      mem.summarise(st, scan.start, folded.width() / 8, sum.bounded->getType(),
                    enc.resize(trips, bits, false),
                    [&t = t, k, valid = scan.valid, folded](const Term &n) {
                      Term i = n.width() < k.width() ? t.zext(n, k.width() - n.width())
                               : n.width() > k.width() ? t.extract(n, k.width() - 1, 0) : n;
                      return std::make_pair(t.lnot(t.substitute(valid, k, i)), folded);
                    });
    }
    enc.facts = facts;
    if (sum.finalVisit) {
      // The representative covers complete iterations only. Run the
      // exiting visit with their accumulated memory and the exact header
      // values so its guards, checks, stores and exit PHIs all take effect.
      SmallVector<Term, 2> values;
      for (const auto &binding : last)
        values.push_back(binding.second);
      frame.arrivals[header].push_back({guard, values, st, facts});
      size_t depth = callStack.size();
      region(frame, fi, l);
      drive(frame, l, depth);
      // SCEV's exact exit count excludes a further back edge.
      frame.arrivals.erase(header);
    } else if (sum.exit) {
      for (auto &[v, term] : last)
        enc.bind(v, term);
      arrive(frame, header, sum.exit, exitBound ? t.land(guard, exitBound) : guard, st);
    }
    summarised.insert(l);
    return true;
  }

  // Cover every finite exit and check an arbitrary body iteration. These
  // checks also cover long first runs missed by the bounded base case.
  void innerTransition(Frame &frame, FunctionInfo &fi, Loop *l) {
    auto in = frame.arrivals.find(l->getHeader());
    if (in == frame.arrivals.end() || in->second.empty())
      return;
    auto arrivals = std::move(in->second);
    frame.arrivals.erase(in);
    // Establish the hypotheses on outside arrivals before forgetting writes.
    // The candidate loop drops any refuted entry or preservation claim and
    // rebuilds the step, including every transition that assumed it.
    bool refine = is_contained(opts.candidateInner, l->getHeader());
    if (refine)
      candidates(l, fi, arrivals, true, false, /*inner=*/true);
    Term guard = anyGuard(arrivals);
    memory::State st = merged(arrivals, guard);
    mem.setContext(guard);
    auto facts = common(arrivals);
    auto snapshot = st;
    auto pre = headerState(fi, l, st);
    BasicBlock *header = l->getHeader();
    Transition iteration;
    auto *outer = std::exchange(iterating, &iteration);
    bool assuming = std::exchange(assumingIteration, false);
    Term violations = assumedViolations;
    size_t depth = callStack.size();
    auto visit = [&] {
      region(frame, fi, l);
      drive(frame, l, depth);
    };

    // The enclosing step may start after an arbitrarily long prefix. Its
    // inner entries need their own base case, even in an assumed iteration.
    // Make the two sets of exits disjoint for the ordinary LCSSA/memory join.
    auto countEntry = arrivals;
    unsigned k = opts.inductInner && !stateless(l) ? opts.induction : 0;
    if (k) {
      Term prefix = enc.fresh(Type::getInt1Ty(header->getContext()), "inner.prefix");
      guard = t.land(guard, t.lnot(prefix));
      for (auto &a : arrivals)
        a.guard = t.land(a.guard, prefix);
      frame.arrivals[header] = std::move(arrivals);
      for (unsigned i = 0; i < k && !frame.arrivals[header].empty(); ++i)
        visit();
      frame.arrivals.erase(header);
    }

    // Only the checked visit can continue after the loop. Keep pending
    // arrivals (including short exits) out of the hypothesis walks.
    SmallVector<Arrival, 2> visits{{guard, pre, st, facts}};
    auto bounds = entryBounds(l, fi, snapshot, visits.front());
    auto count = predicateCount(frame, fi, l, countEntry, visits.front());
    if (refine)
      candidates(l, fi, visits, false, true, /*inner=*/true);
    if (k) {
      decltype(frame.arrivals) pending;
      pending.swap(frame.arrivals);
      assumingIteration = true;
      for (unsigned i = 0; i < k && !visits.empty(); ++i) {
        frame.arrivals[header] = std::move(visits);
        assumedViolations = t.boolean(false);
        visit();
        visits = std::move(frame.arrivals[header]);
        frame.arrivals.clear();
        // Prove preservation before filtering the first back edge.
        if (!i && bounds)
          bounds(visits);
        if (!i && count)
          count(visits);
        if (!i && refine)
          candidates(l, fi, visits, true, false, /*inner=*/true);
        for (auto &a : visits)
          a.guard = t.land(a.guard, t.lnot(assumedViolations));
      }
      pending.swap(frame.arrivals);
    }
    frame.arrivals[header] = std::move(visits);
    assumingIteration = false;
    if (!frame.arrivals[header].empty())
      visit();
    if (!k && bounds)
      bounds(frame.arrivals[header]);
    if (!k && count)
      count(frame.arrivals[header]);
    if (!k && refine)
      candidates(l, fi, frame.arrivals[header], true, false, /*inner=*/true);
    frame.arrivals.erase(header);
    assumedViolations = violations;
    assumingIteration = assuming;
    iterating = outer;
  }

  // Walks one iteration of l from any state at its header and appends it to
  // transitions (walker.h, Transition); the paths that leave l in it go on
  // after l.
  void transition(Frame &frame, FunctionInfo &fi, Loop *l) {
    BasicBlock *header = l->getHeader();
    auto in = frame.arrivals.find(header);
    if (in == frame.arrivals.end() || in->second.empty())
      return;
    // Reached again through recursion, or in a summarised iteration, whose
    // index k the pre-state would capture.
    if (iterating || summary)
      throw Unsupported("a loop transition inside its own iteration or a summarised loop");
    SmallVector<Arrival, 2> arrivals = std::move(in->second);
    frame.arrivals.erase(in);
    Term guard = anyGuard(arrivals);
    Transition tr;
    tr.preMem = merged(arrivals, guard);
    auto snapshot = tr.preMem;
    mem.setContext(guard);
    SmallVector<Term, 2> pre = headerState(fi, l, tr.preMem);
    tr.pre.assign(pre.begin(), pre.end());
    // The facts are about terms the loop does not change.
    frame.arrivals[header].push_back({guard, pre, tr.preMem, common(arrivals)});
    BackedgeCheck prefix, bounds;
    if (opts.inductionHeader) {
      prefix = prefixes(frame, fi, l, arrivals, snapshot, frame.arrivals[header].front());
    }
    bounds = entryBounds(l, fi, snapshot, frame.arrivals[header].front());
    // A loop before the sequential step's loop: its candidates hold at every
    // header a run reaches, justified by its step or its completed base walk.
    if (opts.inductionHeader)
      candidates(l, fi, frame.arrivals[header], false, true);
    iterating = &tr;
    size_t baseDepth = callStack.size();
    region(frame, fi, l);
    drive(frame, l, baseDepth);
    iterating = nullptr;
    SmallVector<Arrival, 2> back = std::move(frame.arrivals[header]);
    frame.arrivals.erase(header);
    if (bounds)
      bounds(back);
    if (prefix)
      prefix(back);
    tr.next = t.boolean(false);
    tr.post = tr.pre;
    tr.postMem = tr.preMem;
    if (!back.empty()) {
      tr.next = anyGuard(back);
      tr.postMem = merged(back, tr.next);
      for (unsigned p = 0; p < tr.post.size(); ++p) {
        tr.post[p] = back[0].phiValues[p];
        for (unsigned i = 1; i < back.size(); ++i)
          tr.post[p] = t.ite(t.past(back[i].guard, tr.next), back[i].phiValues[p], tr.post[p]);
      }
    }
    transitions->push_back(std::move(tr));
  }

  // A null header value must leave before any link load. In particular,
  // a test after an unconditional load does not justify a terminal node.
  static bool nullExits(Loop *l, PHINode &phi, ArrayRef<const LoadInst *> links) {
    BasicBlock *header = l->getHeader();
    auto *branch = dyn_cast<CondBrInst>(header->getTerminator());
    auto *cmp = branch ? dyn_cast<ICmpInst>(branch->getCondition()) : nullptr;
    if (!cmp || !cmp->isEquality() ||
        !((cmp->getOperand(0) == &phi && isa<ConstantPointerNull>(cmp->getOperand(1))) ||
          (cmp->getOperand(1) == &phi && isa<ConstantPointerNull>(cmp->getOperand(0)))))
      return false;
    return !l->contains(branch->getSuccessor(cmp->getPredicate() == ICmpInst::ICMP_NE)) &&
           llvm::none_of(links, [&](const LoadInst *load) {
             return load->getParent() == header || !l->contains(load);
           });
  }

  // Include choice nodes as well as concrete pointers. Sharing a suffix
  // is harmless, but an edge to an already visited node can close a cycle.
  struct LinkGraph {
    struct Node {
      size_t incoming = 0;
      SmallVector<const void *, 2> successors;
    };
    DenseMap<const void *, Node> nodes;

    void edge(Term from, Term to) {
      nodes[from.id()].successors.push_back(to.id());
      ++nodes[to.id()].incoming;
    }

    bool acyclic() {
      SmallVector<const void *, 16> ready;
      for (auto &[id, node] : nodes)
        if (!node.incoming)
          ready.push_back(id);
      size_t removed = 0;
      while (!ready.empty()) {
        ++removed;
        for (const void *to : nodes.find(ready.pop_back_val())->second.successors)
          if (!--nodes.find(to)->second.incoming)
            ready.push_back(to);
      }
      return removed == nodes.size();
    }
  };

  // A PHI/select cycle can only permute its entry values, even across
  // many iterations. Give each PHI an independent choice. With GEPs,
  // retain just a common object and forget the offset as before.
  Term headerPointer(FunctionInfo &fi, Loop *l, PHINode &phi) {
    SmallVector<const Value *, 8> work{&phi};
    SmallPtrSet<const Value *, 16> seen;
    SmallVector<const Value *, 4> roots;
    bool shifted = false;
    while (!work.empty()) {
      const Value *v = work.pop_back_val();
      if (!seen.insert(v).second)
        continue;
      if (!v->getType()->isPointerTy() || v->getType()->getPointerAddressSpace())
        return mem.headerPointer();
      if (auto *i = dyn_cast<Instruction>(v); i && l->contains(i)) {
        if (auto *p = dyn_cast<PHINode>(i))
          for (auto &u : p->incoming_values())
            work.push_back(u.get());
        else if (auto *g = dyn_cast<GetElementPtrInst>(i)) {
          shifted = true;
          work.push_back(g->getPointerOperand());
        } else if (auto *s = dyn_cast<SelectInst>(i)) {
          work.push_back(s->getTrueValue());
          work.push_back(s->getFalseValue());
        } else
          return mem.headerPointer();
        continue;
      }
      if (auto *i = dyn_cast<Instruction>(v)) {
        if (!current(fi.li, i, l) || !fi.dt.dominates(i, l->getHeader()))
          return mem.headerPointer();
      } else if (!isa<Argument, GlobalVariable, ConstantPointerNull>(v))
        return mem.headerPointer();
      roots.push_back(v);
    }
    if (roots.empty() || (shifted && roots.size() != 1))
      return mem.headerPointer();
    Term fixed;
    for (const Value *v : roots) {
      Term p = isa<Constant>(v) ? enc.value(v) : std::as_const(enc).bound(v);
      if (!p)
        return mem.headerPointer();
      fixed = fixed ? t.ite(enc.fresh(Type::getInt1Ty(phi.getContext()), "pre.choice"), p, fixed)
                    : p;
    }
    if (!shifted)
      return fixed;
    Term off = enc.fresh(IntegerType::get(phi.getContext(), mem.pointerBits()),
                         "pre." + phi.getName().str() + ".offset");
    return mem.ptr(mem.object(fixed), off);
  }

  struct Prefix {
    Term pointer, length, fits;
  };
  struct HeaderRefinements {
    DenseMap<const Value *, SmallVector<Prefix, 2>> prefixes;
    DenseMap<const PHINode *, Term> phis;
  };

  // A complete affine certificate replaces whole-object havoc only on
  // paths where every earlier store fits without wrapping.
  void havocPrefixes(memory::State &st, Term root, ArrayRef<Prefix> prefixes, Type *flag) {
    auto partial = st;
    std::vector<Term> init;
    if (opts.uninitCheck) {
      const APInt *size = t.constant(mem.size(mem.object(root)));
      if (!size || size->ugt(memory::Memory::MaxBytes))
        throw Unsupported("a loop transition over a large object under --ub-uninit-check");
      init = mem.initBytes(partial, root, size->getZExtValue());
    }
    mem.havocHeader(st, {root}, false, 0, false);
    Term fits = t.boolean(true);
    try {
      for (const Prefix &prefix : prefixes) {
        fits = t.land(fits, prefix.fits);
        const APInt *size = t.constant(mem.size(mem.object(prefix.pointer)));
        std::optional<uint64_t> bound;
        if (size && size->getActiveBits() <= 64) {
          bound = size->getZExtValue();
          fits = t.land(fits, t.ule(prefix.length, t.bv(*bound, mem.pointerBits())));
        }
        mem.havoc(partial, prefix.pointer, prefix.length, bound, false);
      }
      if (!init.empty()) {
        for (Term &b : init)
          b = t.lor(b, enc.fresh(flag, "pre.init"));
        mem.setInitBytes(partial, root, init);
      }
      st = mem.ite(fits, partial, st);
    } catch (const Unsupported &) {
      // Keep the whole-object state.
    }
  }

  const analysis::PointsTo *getPointsTo() {
    if (!entryFn)
      return nullptr;
    auto &pointsTo = statics.pointsTo;
    if (!pointsTo)
      pointsTo = std::make_unique<analysis::PointsTo>(*entryFn);
    return pointsTo.get();
  }

  // A resumed cut can reuse a row number for another allocation site.
  // Drop derived data when either appending or rolling back rows.
  void syncHistorySites() {
    if (historySites.size() > mem.historyCount()) {
      historySites.resize(mem.historyCount());
      historyRows.clear();
      historical.clear();
    }
  }

  analysis::PointsTo::Result historyTargets(const Value *v) {
    syncHistorySites();
    // A missing association is unknown, never an empty points-to set.
    if (historySites.size() != mem.historyCount() || !v || !v->getType()->isPointerTy())
      return {};
    const auto *pt = getPointsTo();
    if (!pt || !pt->valid())
      return {};
    if (historyRows.empty())
      for (unsigned i = 0; i < historySites.size(); ++i)
        historyRows[historySites[i]].push_back(i);
    return pt->targets(v);
  }

  SmallVector<unsigned, 4> historyPartitions(const Value *v) {
    SmallVector<unsigned, 4> partitions;
    if (!mem.historyCount())
      return partitions;
    auto targets = historyTargets(v);
    if (!targets.complete) {
      for (unsigned i = 0; i < mem.historyCount(); ++i)
        partitions.push_back(i);
      return partitions;
    }
    for (auto *object : targets.objects)
      if (auto it = historyRows.find(object); it != historyRows.end())
        partitions.append(it->second);
    llvm::sort(partitions);
    return partitions;
  }

  bool mayBeHistorical(const Value *v) {
    syncHistorySites();
    if (!mem.historyCount())
      return false;
    if (auto it = historical.find(v); it != historical.end())
      return it->second;
    auto targets = historyTargets(v);
    bool possible = !targets.complete || llvm::any_of(targets.objects, [&](auto *o) {
      return historyRows.contains(o);
    });
    historical.try_emplace(v, possible);
    return possible;
  }

  bool opaqueReachesHistory(const CallBase &c) {
    syncHistorySites();
    if (historySites.size() != mem.historyCount())
      return true;
    if (historySites.empty())
      return false;
    const auto *pt = getPointsTo();
    if (!pt || !pt->valid())
      return true;
    for (const Value *site : historySites)
      if (pt->escaped(site))
        return true;
    SmallPtrSet<const Value *, 16> seen;
    SmallVector<const Value *, 16> work;
    for (const Value *arg : c.args()) {
      if (!arg->getType()->isPointerTy())
        continue;
      auto r = pt->targets(arg);
      if (!r.complete)
        return true;
      for (const Value *obj : r.objects)
        if (seen.insert(obj).second)
          work.push_back(obj);
    }
    while (!work.empty()) {
      const Value *obj = work.pop_back_val();
      if (llvm::is_contained(historySites, obj))
        return true;
      auto st = pt->stored(obj);
      if (!st.complete)
        return true;
      for (const Value *next : st.objects)
        if (seen.insert(next).second)
          work.push_back(next);
    }
    return false;
  }

  // The IR effect inventory is independent of the cut. Bind addresses
  // and check their contents anew on every entry, including after failure.
  const analysis::HeaderWrites &headerEffects(FunctionInfo &fi, Loop *l) {
    auto &cached = fi.headerEffects[l];
    if (!cached)
      cached = std::make_unique<analysis::HeaderWrites>(
          analysis::headerWritesWithPointsTo(*l, getPointsTo()));
    return *cached;
  }

  memory::Memory::HeaderStore headerStore(const analysis::HeaderWrites::Assignment &store) {
    Term slot = mem.advance(enc.value(store.base), t.bv(store.offset, mem.pointerBits()));
    return {slot, store.origins.empty() ? enc.value(store.value) : Term{}};
  }

  // Preserve the prefix's SSA bindings and memory outside the complete
  // may-write set. Speculate on fixed slots only if the memory stage
  // validates disjointness from the complete union before any havoc.
  SmallVector<Term, 2> headerState(FunctionInfo &fi, Loop *l, memory::State &st,
                                   const HeaderRefinements *facts = nullptr) {
    // Keep the concrete prefix in the base encoding. Abstracting its
    // floating-point operations only to restore their equations adds a
    // second expression for each result to the interval proof.
    if (opts.arbitraryHeader) {
      *opts.arbitraryHeader = true;
      t.abstractFloatingPoint();
    }
    // Self-copies preserve memory only when no other thread can intervene.
    if (threads)
      throw Unsupported("an arbitrary loop header with threads");
    if (mutexOnly) {
      if (!opts.induction)
        throw Unsupported("arbitrary synchronization headers require an induction projection");
      abstractSynchronization = true;
      // Protect opaque bytes even when a raw read precedes the first call
      // in the arbitrary iteration.
      for (const GlobalVariable &g : l->getHeader()->getModule()->globals())
        if (ir::c11SyncType(g.getValueType()) || ir::globalMutex(g, "pthread_mutex_t") ||
            ir::globalMutex(g, "pthread_mutexattr_t") ||
            ir::globalMutex(g, "pthread_cond_t"))
          abstractSyncObjects.push_back(mem.object(mem.global(&g)));
    }
    auto writes = headerEffects(fi, l);
    SmallVector<Term, 8> roots;
    SmallVector<std::pair<Term, ArrayRef<Prefix>>, 2> narrowed;
    for (const Value *root : writes.roots) {
      if (auto *i = dyn_cast<Instruction>(root);
          i && (!current(fi.li, i, l) || !fi.dt.dominates(i, l->getHeader()))) {
        writes.unknown = true;
        break;
      }
      Term p = isa<GlobalVariable>(root) ? enc.value(root) : enc.bound(root);
      if (!p) {
        writes.unknown = true;
        break;
      }
      if (facts && writes.slots.empty() && !writes.external)
        if (auto it = facts->prefixes.find(root); it != facts->prefixes.end()) {
          narrowed.emplace_back(p, it->second);
          continue;
        }
      roots.push_back(p);
    }
    auto binding = [&](const Value *base) -> Term {
      auto *i = dyn_cast<Instruction>(base);
      if (!i || !current(fi.li, i, l) || !fi.dt.dominates(i, l->getHeader()))
        return {};
      return enc.bound(i);
    };
    SmallVector<memory::Memory::HeaderRange, 4> ranges;
    bool fixed = !writes.external && !writes.releases() && writes.sites.empty() &&
                 writes.stackSites.empty() && !opts.uninitCheck;
    for (auto [base, offset, bytes] : writes.ranges) {
      auto p = binding(base);
      if (!p) {
        writes.unknown = true;
        break;
      }
      if (fixed && !writes.slots.empty() && bytes < memory::Memory::MinSeparate)
        if (Term dest = mem.heapRange(p, offset, bytes)) {
          ranges.emplace_back(dest, bytes);
          continue;
        }
      roots.push_back(p);
    }
    SmallVector<Term, 4> slots;
    SmallVector<memory::Memory::HeaderStore, 4> stores;
    for (const auto &assignment : writes.assignments) {
      if (writes.releases() || opts.uninitCheck)
        roots.push_back(enc.value(assignment.base));
      else
        stores.push_back(headerStore(assignment));
    }
    for (auto [base, offset, load] : writes.slots) {
      Term slot;
      if (isa<GlobalVariable>(base))
        slot = mem.advance(enc.value(base), t.bv(offset, mem.pointerBits()));
      else if (Term p = binding(base)) {
        if (isa<AllocaInst>(base))
          slot = mem.advance(p, t.bv(offset, mem.pointerBits()));
        else if (fixed)
          slot = mem.heapRange(p, offset, mem.pointerBits() / 8);
      }
      if (!slot) {
        writes.unknown = true;
        break;
      }
      auto snapshot = st;
      Term value = mem.load(snapshot, slot, load->getType());
      if (!mem.stablePointerSource(snapshot, slot, value, mem.getContext())) {
        writes.unknown = true;
        break;
      }
      slots.push_back(slot);
      roots.push_back(value);
    }
    // External effects can redistribute all the tags they can reach,
    // including tags retained by an earlier call. Close the union of
    // all fixed arguments, outside storage and external declarations
    // transitively. If any pointer could be introduced by another
    // source, fall back to every ID.
    SmallVector<Term, 8> closure;
    SmallVector<Term, 4> sources;
    if (writes.external && !writes.unknown && !writes.addsEdges &&
        writes.sites.empty() && writes.stackSites.empty() && !mem.hasHistory()) {
      SmallVector<Term, 8> args{mem.outside()};
      for (auto *g : externs)
        args.push_back(mem.global(g));
      // Expand whole-slot assignments at each hop. Only the final
      // pointer values are arguments. Intermediate slots must stay
      // disjoint from all ordinary and callback writes.
      auto collect = [&](const analysis::HeaderWrites::ArgumentPath &path) {
        auto *base = path.base;
        Term p = isa<GlobalVariable, Function, ConstantPointerNull>(base) ? enc.value(base)
                 : isa<Argument>(base) ? enc.bound(base) : binding(base);
        if (!p || !t.constant(mem.object(p)))
          return false;
        SmallVector<Term, 4> values{p};
        for (uint64_t delta : llvm::reverse(path.offsets)) {
          SmallVector<Term, 4> next;
          DenseSet<const void *> seen;
          for (Term value : values) {
            if (!seen.insert(value.id()).second)
              continue;
            auto *id = t.constant(mem.object(value));
            auto *offset = t.constant(mem.offset(value));
            if (!id || id->isZero() || !offset)
              return false;
            auto *size = t.constant(mem.size(mem.object(value)));
            if (!size || size->ult(*offset))
              return false;
            auto remaining = size->getZExtValue() - offset->getZExtValue();
            if (delta > remaining || remaining - delta < mem.pointerBits() / 8)
              return false;
            Term slot = mem.advance(value, t.bv(delta, mem.pointerBits()));
            auto snapshot = st;
            Term loaded = mem.load(snapshot, slot, base->getType());
            SmallVector<unsigned, 4> writers;
            if (!mem.stablePointerSource(snapshot, slot, loaded, mem.getContext()) ||
                !mem.possibleStores(slot, stores, writers))
              return false;
            // A writer whose value is unknown (a fresh allocation) leaves
            // the closure without a finite alphabet.
            for (unsigned writer : writers) {
              if (!stores[writer].value)
                return false;
              next.push_back(stores[writer].value);
            }
            sources.push_back(slot);
            next.push_back(loaded);
          }
          values = std::move(next);
        }
        args.append(values);
        return true;
      };
      if (!writes.releases() && (writes.assignments.empty() || !opts.uninitCheck) &&
          llvm::all_of(writes.arguments, collect))
        try {
          closure = mem.loopCallObjects(st, args);
        } catch (const Unsupported &) {
          // No finite alphabet was certified.
        }
    }
    // When the model accounts for its own writes, only ordinary
    // call effects and errno remain. Otherwise the closure limits
    // pointer provenance, but not which bytes may have changed.
    bool opaque = writes.external && (writes.implicitWrites || closure.empty());
    if (!closure.empty() && !opaque) {
      roots.append(closure);
      if (errnoObject)
        roots.push_back(enc.value(errnoObject));
    }
    syncHistorySites();
    historyRows.clear();
    historical.clear();
    bool precise = mem.havocHeader(st, roots, writes.unknown || opaque, writes.sites.size(),
                                   writes.releases(), slots, ranges, stores, sources,
                                   writes.stackSites.size());
    for (const CallBase *site : writes.sites)
      historySites.push_back(site);
    for (const AllocaInst *site : writes.stackSites)
      historySites.push_back(site);
    bool fixedArguments = sources.empty() && stores.empty();
    if ((precise || fixedArguments) && !closure.empty() && !opts.uninitCheck)
      mem.havocLoopCall(st, closure);
    if (!writes.unknown && !opaque)
      for (auto [root, prefixes] : narrowed)
        havocPrefixes(st, root, prefixes, Type::getInt1Ty(l->getHeader()->getContext()));
    localeUnknown |= writes.changesLocale;
    SmallVector<Term, 2> pre;
    for (PHINode &phi : l->getHeader()->phis()) {
      if (facts)
        if (auto it = facts->phis.find(&phi); it != facts->phis.end()) {
          pre.push_back(it->second);
          continue;
        }
      Type *ty = phi.getType();
      if (!containsPointer(ty))
        pre.push_back(enc.fresh(ty, "pre." + phi.getName().str()));
      else if (ty->isPointerTy() && !ty->getPointerAddressSpace())
        pre.push_back(headerPointer(fi, l, phi));
      else
        throw Unsupported("a header aggregate or address space without a provenance encoding");
    }
    return pre;
  }

  // On success every generation starts at offset zero. The complete
  // write inventory must exclude both mutations and lifetime changes.
  // Check every possible next load, including those on other branches.
  bool nullSuccessors(const analysis::HeaderWrites &effects,
                      const analysis::HeaderWrites::Assignment &store,
                      ArrayRef<APInt> offsets) {
    unsigned bits = mem.pointerBits();
    for (const CallBase *site : store.origins) {
      const Function *f = ir::calledFunction(*site);
      if (!f || !f->isDeclaration() || f->getName() != "calloc" ||
          effects.modifiedSites.contains(site))
        return false;
      auto *n = dyn_cast<ConstantInt>(site->getArgOperand(0));
      auto *size = dyn_cast<ConstantInt>(site->getArgOperand(1));
      if (!n || !size)
        return false;
      bool overflow;
      APInt bytes = n->getValue().zextOrTrunc(bits).umul_ov(
          size->getValue().zextOrTrunc(bits), overflow);
      if (overflow || bytes.ult(bits / 8))
        return false;
      for (const APInt &offset : offsets)
        if (offset.ugt(bytes - bits / 8))
          return false;
    }
    return !store.origins.empty();
  }

  // Certify complete pointer choices from the cut before header havoc.
  // A link rank also requires every back edge to advance toward null.
  SmallVector<Term, 2> boundedRemainder(Frame &frame, FunctionInfo &fi, Loop *l,
                                       memory::State &st, Term &guard, unsigned first,
                                       bool requireLinkRank) {
    BasicBlock *header = l->getHeader();
    if (opts.induction && !requireLinkRank)
      return headerState(fi, l, st);
    DenseMap<const PHINode *, SmallVector<Term, 4>> pointerValues;
    // A complete set of whole-slot assignments bounds every intermediate
    // read, even when a branch skips a store or stores precede the read.
    SmallVector<memory::Memory::HeaderStore, 4> assignments;
    if (requireLinkRank) {
      const auto &effects = headerEffects(fi, l);
      if (!effects.unknown && !effects.external && !effects.releases() &&
          !effects.implicitWrites && effects.roots.empty() && effects.slots.empty() &&
          effects.ranges.empty())
        for (const auto &assignment : effects.assignments)
          assignments.push_back(headerStore(assignment));
    }
    SmallPtrSet<const PHINode *, 2> withHistory;
    bool pointerPhi = false;
    struct LoadedSlot {
      Term pointer, value;
      Type *type;
    };
    SmallVector<LoadedSlot, 4> linkSlots;
    bool ranked = false;
    bool nullableLinks = false;
    SmallPtrSet<const Value *, 16> phiObjects;
    bool symbolicPointerObject = false;
    bool symbolicRootsAreArguments = true;
    for (auto [index, phi] : llvm::enumerate(header->phis())) {
      if (!containsPointer(phi.getType()))
        continue;
      if (!phi.getType()->isPointerTy() || phi.getType()->getPointerAddressSpace())
        throw Unsupported("a loop transition with an aggregate or address-space pointer phi");
      // Within the loop follow only object-preserving operations, not an
      // integer round trip or freeze of poison. Already evaluated pointer
      // values are fixed roots regardless of their defining instruction.
      SmallVector<const Value *, 4> objects;
      SmallVector<const LoadInst *, 2> links;
      bool shiftedIncoming = false;
      auto fixed = [&](const Value *v) {
        if (isa<GlobalVariable, ConstantPointerNull>(v))
          return true;
        if (auto *a = dyn_cast<Argument>(v))
          return a->getParent() == header->getParent();
        auto *i = dyn_cast<Instruction>(v);
        return i && i->getFunction() == header->getParent() &&
               current(fi.li, i, l) && fi.dt.dominates(i, header);
      };
      SmallVector<const Value *, 16> work{&phi};
      SmallPtrSet<const Value *, 32> seen;
      while (!work.empty()) {
        const Value *v = work.pop_back_val();
        if (!seen.insert(v).second)
          continue;
        if (!v->getType()->isPointerTy() || v->getType()->getPointerAddressSpace())
          throw Unsupported("a loop transition with an unexplained pointer phi: " +
                            header->getParent()->getName().str() + ": " + phi.getName().str() +
                            " through " + v->getName().str());
        // Stop at an already evaluated value, even a load or allocation.
        // Its symbolic object term includes null and invalid provenance;
        // neither is filtered out of the arbitrary-iteration state.
        if (fixed(v)) {
          objects.push_back(v);
          continue;
        }
        if (auto *g = dyn_cast<GEPOperator>(v)) {
          APInt offset(mem.pointerBits(), 0);
          shiftedIncoming |= !g->accumulateConstantOffset(header->getModule()->getDataLayout(),
                                                        offset) || !offset.isZero();
          work.push_back(g->getPointerOperand());
        } else if (auto *p = dyn_cast<PHINode>(v))
          for (const Value *incoming : p->incoming_values())
            work.push_back(incoming);
        else if (auto *s = dyn_cast<SelectInst>(v)) {
          work.push_back(s->getTrueValue());
          work.push_back(s->getFalseValue());
        } else if (auto *op = dyn_cast<Operator>(v);
                   op && op->getOpcode() == Instruction::BitCast)
          work.push_back(op->getOperand(0));
        else if (auto *load = dyn_cast<LoadInst>(v); load && load->isSimple())
          links.push_back(load);
        else
          throw Unsupported("a loop transition with an unexplained pointer phi: " +
                            header->getParent()->getName().str() + ": " + phi.getName().str() +
                            " through " + v->getName().str());
      }
      if (objects.empty())
        throw Unsupported("a loop transition with an unrooted pointer phi");
      // A load recurrence is finite only when every pointer slot it can read
      // is invariant and has finitely many concrete targets. Follow constant
      // address arithmetic back to this phi; integer casts must be full width and offset preserving.
      if (!links.empty()) {
        if (shiftedIncoming)
          throw Unsupported("a loop pointer recurrence with a shifted incoming value");
        if (opts.uninitCheck)
          throw Unsupported("a loop pointer recurrence reading uninitialised bytes");
        unsigned bits = mem.pointerBits();
        std::function<std::optional<APInt>(const Value *)> displacement =
            [&](const Value *v) -> std::optional<APInt> {
          if (v == &phi)
            return APInt(bits, 0);
          auto *op = dyn_cast<Operator>(v);
          if (!op)
            return std::nullopt;
          if (auto *g = dyn_cast<GEPOperator>(v)) {
            APInt delta(bits, 0);
            auto base = displacement(g->getPointerOperand());
            if (base && g->accumulateConstantOffset(header->getModule()->getDataLayout(), delta))
              return *base + delta;
          } else if (ir::addressOperand(op) ||
                     op->getOpcode() == Instruction::IntToPtr ||
                     op->getOpcode() == Instruction::BitCast) {
            const Value *src = op->getOperand(0);
            if ((src->getType()->isPointerTy() || src->getType()->isIntegerTy(bits)) &&
                (v->getType()->isPointerTy() || v->getType()->isIntegerTy(bits)))
              return displacement(src);
          } else if (op->getOpcode() == Instruction::Add ||
                     op->getOpcode() == Instruction::Sub) {
            auto *delta = dyn_cast<ConstantInt>(op->getOperand(1));
            auto base = displacement(op->getOperand(0));
            if (delta && delta->getBitWidth() == bits && base)
              return op->getOpcode() == Instruction::Add ? *base + delta->getValue()
                                                         : *base - delta->getValue();
          }
          return std::nullopt;
        };
        SmallVector<APInt, 2> offsets;
        for (const LoadInst *link : links) {
          auto offset = displacement(link->getPointerOperand());
          if (!offset)
            throw Unsupported("a loop pointer recurrence with a varying link address");
          offsets.push_back(*offset);
        }
        bool terminal = nullExits(l, phi, links);
        // A finite domain alone gives no progress. Every back edge must
        // take a link, with no stuttering, reset or alternative update.
        bool rank = requireLinkRank && terminal;
        for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i)
          if (l->contains(phi.getIncomingBlock(i)) &&
              !is_contained(links, dyn_cast<LoadInst>(phi.getIncomingValue(i))))
            rank = false;
        LinkGraph graph;
        auto &values = pointerValues[&phi];
        DenseSet<const void *> seenValues;
        auto include = [&](Term value, StringRef source) {
          SmallVector<Term, 4> pending{value};
          while (!pending.empty()) {
            Term p = pending.pop_back_val();
            if (!seenValues.insert(p.id()).second)
              continue;
            if (t.constant(mem.object(p)) && t.constant(mem.offset(p))) {
              values.push_back(p);
              continue;
            }
            // Keep both complete pointers, including their offsets. The
            // closure follows links from either arm, regardless of guard.
            Term condition, yes, no;
            if (!pointerChoice(p, condition, yes, no))
              throw Unsupported("a loop pointer recurrence with an unknown object or offset: " +
                                header->getParent()->getName().str() + ": " + phi.getName().str() +
                                " (" + source.str() + ")");
            if (rank) {
              graph.edge(p, yes);
              graph.edge(p, no);
            }
            pending.push_back(yes);
            pending.push_back(no);
          }
        };
        for (const Value *o : objects) {
          Term p = isa<Instruction, Argument>(o) ? enc.bound(o) : enc.value(o);
          if (!p)
            throw Unsupported("a loop pointer recurrence with an unbound seed");
          include(p, "seed");
        }
        // At an unwind cut the snapshot is already partway through the
        // walk. Include the actual frontier as well as the fixed roots.
        if (requireLinkRank)
          for (const Arrival &a : frame.arrivals[header])
            include(a.phiValues[index], "unwind cut");
        for (size_t next = 0; next < values.size(); ++next) {
          Term p = values[next];
          if (terminal && p == mem.null()) {
            // Keep null in the arbitrary header, including its exit edge.
            nullableLinks = true;
            continue;
          }
          for (const APInt &delta : offsets) {
            const APInt *size = t.constant(mem.size(mem.object(p)));
            APInt start = t.constant(mem.offset(p))->zext(bits + 1) + delta.sext(bits + 1);
            if (!size || t.constant(mem.object(p))->isZero() || start.isNegative() ||
                (start + APInt(bits + 1, bits / 8)).ugt(size->zextOrTrunc(bits + 1)))
              throw Unsupported("a loop pointer recurrence reading outside a known object");
            Term slot = mem.ptr(mem.object(p), t.bv(start.trunc(bits)));
            memory::State copy = st;
            Term value = mem.load(copy, slot, phi.getType());
            SmallVector<unsigned, 4> alternatives;
            if (!assignments.empty() && !mem.possibleStores(slot, assignments, alternatives))
              throw Unsupported("a pointer load without complete store alternatives");
            if (alternatives.empty())
              linkSlots.push_back({slot, value, phi.getType()});
            else if (!mem.stablePointerSource(copy, slot, value, guard))
              throw Unsupported("a pointer load with allocation-dependent provenance");
            for (unsigned writer : alternatives) {
              Term alternative = assignments[writer].value;
              if (!alternative) {
                const auto &effects = headerEffects(fi, l);
                if (!rank || !nullSuccessors(effects, effects.assignments[writer], offsets))
                  throw Unsupported("a fresh pointer without certified successors");
                // Failure goes straight to null. On success contract the
                // extra edge through a fresh leaf for cycle detection only.
                // The arbitrary iteration must still cover that leaf.
                withHistory.insert(&phi);
                alternative = mem.null();
              }
              if (rank)
                graph.edge(p, alternative);
              include(alternative, "stored pointer");
            }
            if (rank)
              graph.edge(p, value);
            include(value, "loaded link");
          }
        }
        ranked |= rank && graph.acyclic();
        // Treat reached objects conservatively in the lifetime audit too.
        symbolicPointerObject = true;
        symbolicRootsAreArguments = false;
      }
      pointerPhi = true;
      for (const Value *o : objects) {
        Term p = isa<Instruction, Argument>(o) ? enc.bound(o) : enc.value(o);
        if (!p)
          throw Unsupported("a loop transition with an unbound pointer phi object");
        SmallVector<const Value *, 4> underlying;
        getUnderlyingObjects(o, underlying, nullptr, 0);
        symbolicPointerObject |= underlying.empty();
        symbolicRootsAreArguments &= !underlying.empty();
        for (const Value *root : underlying) {
          phiObjects.insert(root);
          symbolicPointerObject |= !isa<GlobalVariable, AllocaInst>(root);
          if (!isa<GlobalVariable, AllocaInst>(root)) {
            auto *arg = dyn_cast<Argument>(root);
            symbolicRootsAreArguments &= arg && arg->getParent() == header->getParent();
          }
        }
      }
    }
    if (requireLinkRank && !ranked)
      throw Unsupported("no acyclic link rank");
    if (pointerPhi) {
      // Keep each root object alive throughout the loop. Refuse lifetime
      // changes, including those hidden in direct callees.
      SmallVector<const BasicBlock *, 16> blocks(l->block_begin(), l->block_end());
      SmallPtrSet<const Function *, 16> visited;
      while (!blocks.empty())
        for (const Instruction &i : *blocks.pop_back_val())
          if (auto *c = dyn_cast<CallBase>(&i)) {
            const Function *f = ir::calledFunction(*c);
            if (!f)
              throw Unsupported("a loop transition with a pointer phi and an indirect call");
            StringRef name = f->getName();
            if (name == "free" || name == "realloc" || name.starts_with("llvm.stackrestore"))
              throw Unsupported("a loop transition with a pointer phi and lifetime effects");
            if (auto *life = dyn_cast<LifetimeIntrinsic>(c)) {
              SmallVector<const Value *, 4> objects;
              getUnderlyingObjects(life->getArgOperand(0), objects);
              if (c->getFunction() != header->getParent() && !objects.empty() &&
                  llvm::all_of(objects, [&](const Value *o) {
                    auto *a = dyn_cast<AllocaInst>(o);
                    return a && analysis::framePrivateLocal(a);
                  }))
                continue;
              if (c->getFunction() != header->getParent() || objects.empty() ||
                  llvm::any_of(objects, [&](const Value *o) {
                    if (!isa<GlobalVariable, AllocaInst>(o) || phiObjects.contains(o))
                      return true;
                    if (!symbolicPointerObject)
                      return false;
                    // Arguments predate this frame and cannot name its allocas.
                    // Other symbolic roots require the local to remain private.
                    auto *a = dyn_cast<AllocaInst>(o);
                    return !a || a->getFunction() != header->getParent() ||
                           (!symbolicRootsAreArguments && analysis::localAddressCaptured(a));
                  }))
                throw Unsupported("a loop transition with a pointer phi and lifetime effects");
            }
            if (!f->isDeclaration() && visited.insert(f).second)
              for (const BasicBlock &bb : *f)
                blocks.push_back(&bb);
          }
    }
    analysis::LoopWrites writes = analysis::loopWrites(*l);
    // Exposure alone cannot add writers when the complete effect set
    // consists of assignments to fixed global slots and fresh storage.
    for (const Value *object : writes.objects) {
      if (auto *a = dyn_cast<AllocaInst>(object); a && !current(fi.li, a, l))
        throw Unsupported("a loop transition writing an alloca made in another loop");
      if (assignments.empty() && exposed(object))
        throw Unsupported("a loop transition writing an exposed object");
    }
    HeaderRefinements facts;
    // A finite SCEV bound supplies one common iteration number. Its affine
    // recurrences are modular; no nsw or pointer no-wrap flag is assumed.
    // Prefixes are used only when widened arithmetic proves that every earlier
    // address precedes this iteration's address without wrapping.
    Term k, limit;
    ScalarEvolution &se = loopsFor(fi, *header->getParent()).scev();
    Function &owner = *header->getParent();
    Function *assume = owner.getParent()->getFunction("llvm.assume");
    bool assumes = assume && llvm::any_of(assume->users(), [&](User *u) {
      return cast<Instruction>(u)->getFunction() == &owner;
    });
    if (writes.directStoresOnly && !writes.stores.empty() && !assumes &&
        !writes.usesMappedRoots && writes.pointerRoots.empty() &&
        writes.pointerSlots.empty() && !writes.asmEffects && !writes.externalEffects) {
      // Inputs are local to this loop, including LCSSA values from earlier
      // loops. Do not reuse a previous summary's evaluation substitutions.
      inputs.clear();
      for (BasicBlock *bb : l->blocks())
        for (Instruction &inst : *bb)
          for (Value *op : inst.operands())
            if (auto *i = dyn_cast<Instruction>(op);
                i && current(fi.li, i, l) && se.isSCEVable(i->getType()))
              if (const SCEV *e = se.getSCEV(i); !isa<SCEVConstant>(e))
                if (Term value = enc.bound(i))
                  inputs.try_emplace(e, value);
      const SCEV *max = se.getSymbolicMaxBackedgeTakenCount(l);
      if (!isa<SCEVCouldNotCompute>(max) && se.getTypeSizeInBits(max->getType()) <= 64)
        limit = evaluate(frame, fi, max, l, {});
      if (limit) {
        k = enc.fresh(Type::getInt64Ty(header->getContext()), "pre.iteration");
        for (const Value *object : writes.objects) {
          if (!holdsNoPointers(object))
            continue;
          SmallVector<Prefix, 2> ranges;
          bool complete = true;
          for (const StoreInst *store : writes.stores) {
            const Value *root = getUnderlyingObject(store->getPointerOperand());
            if (!isa<AllocaInst, GlobalVariable>(root)) {
              complete = false;
              break;
            }
            if (root != object)
              continue;
            Term rootPointer = isa<AllocaInst>(root) ? enc.bound(root) : enc.value(root);
            auto *ar = dyn_cast<SCEVAddRecExpr>(se.getSCEV(
                const_cast<Value *>(store->getPointerOperand())));
            auto *step = ar && ar->isAffine()
                             ? dyn_cast<SCEVConstant>(ar->getStepRecurrence(se)) : nullptr;
            uint64_t bytes =
                header->getDataLayout().getTypeStoreSize(store->getValueOperand()->getType());
            if (!store->isSimple() || !ar || ar->getLoop() != l || !step ||
                !step->getAPInt().isStrictlyPositive() || step->getAPInt().getActiveBits() > 32 ||
                step->getAPInt().ult(bytes)) {
              complete = false;
              break;
            }
            Term start = evaluate(frame, fi, ar->getStart(), l, {});
            if (!start || !rootPointer || mem.object(start) != mem.object(rootPointer)) {
              complete = false;
              break;
            }
            unsigned bits = mem.pointerBits();
            Term length = t.mul(t.zext(k, 64), t.bv(step->getAPInt().getZExtValue(), 128));
            Term end = t.add(enc.resize(mem.offset(start), 128, false), length);
            Term fits = t.ule(end, t.bv(APInt::getLowBitsSet(128, bits)));
            ranges.push_back({start, enc.resize(length, bits, false), fits});
          }
          if (complete && !ranges.empty())
            facts.prefixes.try_emplace(object, std::move(ranges));
        }
      }
    }
    for (PHINode &phi : header->phis()) {
      if (auto it = pointerValues.find(&phi); it != pointerValues.end()) {
        Term p = it->second.front();
        for (Term value : ArrayRef<Term>(it->second).drop_front())
          p = t.ite(enc.fresh(Type::getInt1Ty(header->getContext()), "pre.pointer"), value, p);
        facts.phis[&phi] = p;
      }
    }
    if (!facts.prefixes.empty()) {
      // st may already contain first iterations' writes. An earlier k could
      // mistake those writes for values at an unreached index.
      guard = t.land(guard, t.land(t.ule(t.bv(first, 64), k),
                                  t.ule(k, enc.resize(limit, 64, false))));
      for (PHINode &phi : header->phis())
        if (phi.getType()->isIntegerTy() && phi.getType()->getIntegerBitWidth() <= 64)
          if (Term value = evaluate(frame, fi, se.getSCEV(&phi), l, k))
            facts.phis[&phi] = value;
    }
    memory::State after = st;
    auto pre = headerState(fi, l, after, &facts);
    // Only now does the provenance alphabet include the new history
    // tags. Give each affected phi an independent arbitrary pointer so
    // the rank proof never equates generations or removes the null exit.
    if (!withHistory.empty())
      for (auto [index, phi] : llvm::enumerate(header->phis()))
        if (withHistory.contains(&phi))
          pre[index] = mem.headerPointer();
    // Slots without a complete set of alternative values must survive
    // shared header havoc unchanged, including field aliases and calls.
    for (const LoadedSlot &slot : linkSlots) {
      memory::State copy = after;
      if ((nullableLinks || requireLinkRank) &&
          !mem.stablePointerSource(copy, slot.pointer, slot.value))
        throw Unsupported("a loop pointer recurrence with allocation-dependent provenance");
      Term unchanged = t.eq(slot.value, mem.load(copy, slot.pointer, slot.type));
      if (!t.isTrue(unchanged) && !t.entails(guard, unchanged))
        throw Unsupported("a loop pointer recurrence writing its link object");
    }
    st = mem.ite(guard, after, st);
    return pre;
  }

  // Under termination, a loop bounded by SCEV ends on every path from its entry
  // (analysis/termination.h), so it needs no unwinding check: at the bound,
  // one iteration from a state that covers the start of every iteration
  // left (boundedRemainder) stands for them all, and the paths that leave l in
  // it go on after l. Its checks and the loops and calls in it are walked
  // as in any iteration, so the bound decides only the loops neither SCEV
  // nor a null-tested pointer walk can count (#363). False, with nothing
  // walked, when l is not such a loop: it cannot be counted, it is in a
  // function with an llvm.assume, whose condition SCEV takes as known and
  // the walker does not, or its state cannot be covered so. Nor when SCEV
  // bounds it by a constant: a deeper
  // bound unwinds it completely, with the exact values the havoc would
  // lose (a hash over a key's four bytes, after which every bucket became
  // possible, cost 62 uthash tasks their answer).
  // For a null-tested pointer walk we can instead prove a finite bound
  // from the current memory. Never cache that proof across loop entries.
  bool iterateRest(Frame &frame, FunctionInfo &fi, Loop *l, unsigned i) {
    if (opts.property != Property::Termination || summary || iterating)
      return false;
    // boundedRemainder overapproximates the prefix, including caller registers
    // and globals. A later callee lasso needs a genuinely reachable state,
    // even after this loop has returned, so keep audited graphs concrete.
    if (!stack.empty() && stack.front()->hasFnAttribute("vereda.recurrent.registers"))
      return false;
    BasicBlock *header = l->getHeader();
    Function &f = *header->getParent();
    auto [known, inserted] = restIterated.try_emplace(l, false);
    if (inserted) {
      Function *assume = f.getParent()->getFunction("llvm.assume");
      const SCEV *max = loopsFor(fi, f).scev().getSymbolicMaxBackedgeTakenCount(l);
      known->second =
          (!assume || none_of(assume->users(),
                              [&](User *u) { return cast<Instruction>(u)->getFunction() == &f; })) &&
          !isa<SCEVCouldNotCompute>(max) && !isa<SCEVConstant>(max);
    }
    bool requireLinkRank = !known->second;
    if (requireLinkRank &&
        (!l->getSubLoops().empty() || llvm::none_of(header->phis(), [&](PHINode &phi) {
           return phi.getType()->isPointerTy() && nullExits(l, phi, {});
         })))
      return false;
    SmallVector<Arrival, 2> &arrivals = frame.arrivals[header];
    Term guard = anyGuard(arrivals);
    memory::State st = merged(arrivals, guard);
    mem.setContext(guard);
    SmallVector<Term, 2> pre;
    try {
      pre = boundedRemainder(frame, fi, l, st, guard, i, requireLinkRank);
    } catch (const Unsupported &) {
      known->second = false;
      return false;
    }
    // A deeper bound resumes here and unrolls l further, as after an
    // unwinding check.
    if (canCheckpoint(guard))
      checkpoint(frame, l, i);
    else if (!stopped && !t.isFalse(guard))
      truncatedInner = true;
    encode::Encoder::Facts facts = common(arrivals);
    frame.arrivals[header] = {{guard, pre, std::move(st), std::move(facts)}};
    size_t baseDepth = callStack.size();
    region(frame, fi, l);
    drive(frame, l, baseDepth);
    frame.arrivals.erase(header);
    return true;
  }

  // Whether the term bound to i is its value as l is entered: i is outside
  // l and in no loop l is not in, whose iterations rebind it.
  static bool current(const LoopInfo &li, const Instruction *i, const Loop *l) {
    const Loop *in = li.getLoopFor(i->getParent());
    return !l->contains(i) && (!in || in->contains(l));
  }

  // SCEV sees through the LCSSA phi that carries a value out of an
  // earlier loop, to an AddRec of that loop or a value in it: the phi's
  // term is what either holds as l is entered. A constant keeps its own
  // term, which folds.
  void bindInputs(FunctionInfo &fi, const Loop *l, ScalarEvolution &se) {
    inputs.clear();
    for (BasicBlock *bb : l->blocks())
      for (Instruction &inst : *bb)
        for (Value *op : inst.operands())
          if (auto *i = dyn_cast<Instruction>(op);
              i && current(fi.li, i, l) && se.isSCEVable(i->getType()))
            if (const SCEV *e = se.getSCEV(i); !isa<SCEVConstant>(e))
              if (Term v = enc.bound(i))
                inputs.try_emplace(e, v);
  }

  // The SCEV e in iteration k of l, counted from 0 as the header is
  // reached, or null for a form not handled here, a value of another loop
  // that is not one of l's inputs, or an AddRec of l when k is null.
  Term evaluate(const Frame &frame, FunctionInfo &fi, const SCEV *root, const Loop *l,
                const Term &k, const DenseMap<const Loop *, Term> *indices = nullptr) {
    ScalarEvolution &se = fi.loops->scev();
    unsigned ptrBits = mem.pointerBits();
    DenseMap<const SCEV *, Term> memo;
    SmallVector<std::pair<const SCEV *, bool>, 16> work{{root, false}};
    while (!work.empty()) {
      auto [e, ready] = work.pop_back_val();
      if (memo.contains(e))
        continue;
      unsigned w = se.getTypeSizeInBits(e->getType());
      if (w == 1) // an i1 is a Bool term
        return {};
      if (Term v = inputs.lookup(e)) {
        memo[e] = v;
        continue;
      }
      if (!ready && !e->operands().empty()) {
        work.push_back({e, true});
        for (const SCEV *op : reverse(e->operands()))
          if (!memo.contains(op))
            work.push_back({op, false});
        continue;
      }
      bool pointer = e->getType()->isPointerTy();
      SmallVector<Term, 4> ops;
      for (const SCEV *op : e->operands())
        ops.push_back(memo.lookup(op));
      auto fold = [&](auto f) {
        Term r = ops[0];
        for (unsigned i = 1; i < ops.size(); ++i)
          r = f(r, ops[i]);
        return r;
      };
      Term res;
      switch (e->getSCEVType()) {
      case scConstant:
        res = t.bv(cast<SCEVConstant>(e)->getAPInt());
        break;
      case scUnknown: {
        Value *v = cast<SCEVUnknown>(e)->getValue();
        if (isa<UndefValue>(v))
          return {};
        if (auto *i = dyn_cast<Instruction>(v); i && !current(fi.li, i, l))
          return {};
        res = isa<Instruction>(v) || isa<Argument>(v) ? enc.bound(v) : enc.value(v);
        break;
      }
      case scPtrToInt:
      case scPtrToAddr:
        res = enc.resize(mem.address(ops[0]), w, false);
        break;
      case scTruncate:
      case scZeroExtend:
        res = enc.resize(ops[0], w, false);
        break;
      case scSignExtend:
        res = enc.resize(ops[0], w, true);
        break;
      case scAddExpr: {
        if (!pointer) {
          res = fold([&](auto a, auto b) { return t.add(a, b); });
          break;
        }
        Term p, delta = t.bv(0, ptrBits);
        for (unsigned i = 0; i < ops.size(); ++i)
          if (e->operands()[i]->getType()->isPointerTy())
            p = ops[i];
          else
            delta = t.add(delta, enc.resize(ops[i], ptrBits, true));
        res = mem.advance(p, delta);
        break;
      }
      case scMulExpr:
        res = fold([&](auto a, auto b) { return t.mul(a, b); });
        break;
      case scUDivExpr:
        res = t.udiv(ops[0], ops[1]);
        break;
      case scSMaxExpr:
        res = pointer ? Term() : fold([&](auto a, auto b) { return t.ite(t.sgt(a, b), a, b); });
        break;
      case scUMaxExpr:
        res = pointer ? Term() : fold([&](auto a, auto b) { return t.ite(t.ugt(a, b), a, b); });
        break;
      case scSMinExpr:
        res = pointer ? Term() : fold([&](auto a, auto b) { return t.ite(t.slt(a, b), a, b); });
        break;
      case scUMinExpr:
      case scSequentialUMinExpr:
        res = pointer ? Term() : fold([&](auto a, auto b) { return t.ite(t.ult(a, b), a, b); });
        break;
      case scAddRecExpr: {
        auto *ar = cast<SCEVAddRecExpr>(e);
        // An enclosing loop's AddRec takes the iteration of it being walked.
        Term n = k;
        if (indices && indices->contains(ar->getLoop()))
          n = indices->lookup(ar->getLoop());
        else if (ar->getLoop() != l) {
          auto it = frame.iteration.find(ar->getLoop());
          n = it == frame.iteration.end() ? Term() : t.bv(APInt(64, it->second));
        }
        if (!n || (pointer && !ar->isAffine()))
          return {};
        Term start = ops[0], step = ops[1];
        if (pointer)
          res = mem.advance(start, t.mul(enc.resize(step, ptrBits, true), enc.resize(n, ptrBits, false)));
        else {
          res = t.add(start, t.mul(step, enc.resize(n, w, false)));
          // Operand j weighs C(n,j), as in ScalarEvolution's
          // BinomialCoefficient: the product n(n-1)...(n-j+1) needs one more
          // bit of n than its result for each factor 2 of j!; shift those
          // out, then multiply by the inverse of j!'s odd part mod 2^w.
          for (unsigned j = 2; j < ops.size(); ++j) {
            APInt odd(w, 1);
            unsigned twos = 0;
            for (unsigned f = 2; f <= j; ++f) {
              twos += countr_zero(f);
              odd *= f >> countr_zero(f);
            }
            // Cancel exact powers of two before widening. The falling
            // product is divisible by j!, so either representative of
            // the signed coefficient gives the same result modulo 2^w.
            Term coefficient = ops[j];
            if (const APInt *c = t.constant(coefficient)) {
              if (c->isZero())
                continue;
              unsigned cancel = std::min(twos, c->countr_zero());
              coefficient = t.bv(c->ashr(cancel));
              twos -= cancel;
            }
            Term wide = enc.resize(n, w + twos, false), product = wide;
            for (unsigned f = 1; f < j; ++f)
              product = t.mul(product, t.sub(wide, t.bv(f, w + twos)));
            Term choose = t.extract(product, w + twos - 1, twos);
            res = t.add(res, t.mul(coefficient, t.mul(choose, t.bv(odd.multiplicativeInverse()))));
          }
        }
        break;
      }
      default:
        return {};
      }
      if (!res)
        return {};
      memo[e] = res;
    }
    return memo.lookup(root);
  }

  enum class Unwound { Loop, Recursion };

  // The bound was hit with guard reachable: an unwinding assertion, or an
  // assumption that cuts the path. key is the loop or the recursive call.
  void unwound(Unwound kind, unsigned number, const ir::SourceLoc &loc, Term reached,
               const void *key, bool observableAwait = false) {
    if (!t.isFalse(reached))
      ++pathCuts;
    if (!opts.unwindingAssertions && !threads)
      return;
    bool isLoop = kind == Unwound::Loop;
    std::string comment = isLoop ? "unwinding assertion loop " + std::to_string(number)
                                 : "recursion unwinding assertion";
    claim(isLoop ? checks::Property::Unwinding : checks::Property::Recursion, loc, comment, "",
          number, reached, {key, nullptr});
    auto &cut = checks[claims.lookup({key, nullptr})];
    const Instruction *origin = isLoop
        ? static_cast<const Loop *>(key)->getHeader()->getTerminator()
        : static_cast<const Instruction *>(key);
    cut.boundCut = true;
    if (observableAwait) {
      cut.boundCut = false;
      cut.comment = "mutex probe may observe repeated lock reacquisition";
    } else if (isLoop && conditionWaitLoops.contains(static_cast<const Loop *>(key))) {
      // Keep the reachable cut as an obligation, without claiming that an
      // arbitrary number of spurious wakeups can be covered by a larger k.
      // The solver checks program violations first, then this coverage obligation.
      cut.boundCut = false;
      cut.comment = "unbounded condition-wait loop: spurious wakeups require a loop invariant";
    }
    cut.origin = origin->getMetadata("vereda.check.origin");
    if (isLoop)
      cut.loopHeader = static_cast<const Loop *>(key)->getHeader();
    if (isLoop && opts.innerCuts) {
      auto *l = static_cast<const Loop *>(key);
      if (innerInvocation(l)) {
        std::pair<size_t, const BasicBlock *> cut{claims.lookup({key, nullptr}), l->getHeader()};
        if (!is_contained(*opts.innerCuts, cut))
          opts.innerCuts->push_back(cut);
      }
    }
  }

  static ir::SourceLoc loopLocation(Loop *l) {
    DebugLoc loc = l->getStartLoc();
    return ir::location(loc, ir::sourceFunction(*l->getHeader()->getTerminator()));
  }

  // Whether no path satisfies guard. A constant needs no solver call; a
  // counting loop whose condition folds would otherwise ask one per
  // iteration. Answers are memoised by guard id: UNSAT stays valid as
  // constraints accumulate until a step rollback clears it. SAT is dropped
  // whenever Terms::constraintsEpoch() advances.
  bool unreachable(Term guard) {
    if (t.isTrue(guard))
      return false;
    if (t.isFalse(guard))
      return true;
    const void *id = guard.id();
    if (unsatGuards.contains(id))
      return true;
    uint64_t epoch = t.constraintsEpoch();
    if (epoch != satEpoch) {
      satGuards.clear();
      satEpoch = epoch;
    } else if (satGuards.contains(id)) {
      return false;
    }
    bool unsat = encode::checked(s, s.checkSatAssuming({t.queryTerm(guard)})) ==
                 camada::CheckResult::UNSAT;
    if (unsat)
      unsatGuards.insert(id);
    else
      satGuards.insert(id);
    return unsat;
  }

  // False when nothing arrives: a loop header no path reaches still gets a
  // loop() call, which asks for its guard (#1229).
  Term anyGuard(ArrayRef<Arrival> arrivals) {
    Term g = t.boolean(false);
    for (const Arrival &a : arrivals)
      g = t.lor(g, a.guard);
    return g;
  }

  // Keep the last matching arrival, as the linear choice does, with a
  // shallower floating-point value. Split guards retain arrival order.
  Term balancedPhi(ArrayRef<Arrival> arrivals, const Term &guard, unsigned p) {
    if (arrivals.size() == 1)
      return arrivals[0].phiValues[p];
    size_t mid = arrivals.size() / 2;
    Term low = balancedPhi(arrivals.take_front(mid), guard, p);
    Term high = balancedPhi(arrivals.drop_front(mid), guard, p);
    return t.ite(t.past(anyGuard(arrivals.drop_front(mid)), guard), high, low);
  }

  memory::State merged(ArrayRef<Arrival> arrivals, const Term &guard) {
    SmallVector<std::pair<Term, const memory::State *>, 8> arms;
    arms.reserve(arrivals.size());
    for (const Arrival &a : arrivals)
      arms.emplace_back(t.past(a.guard, guard), &a.mem);
    return mem.merge(arms);
  }

  // Allocation-failure exits collect one state per loop iteration. These
  // states are unused unless the selected leak check inspects memory at exit:
  // the flags and valid-memcleanup at each, valid-memsafety at exit and _Exit but not at
  // abort (leaks). Nor does any property but termination inspect them where
  // the block only enters an endless loop, which ends its paths (loop());
  // merging uthash's one per iteration grew with the bound.
  bool exitsWithoutMemory(const BasicBlock &bb) {
    if (auto *br = dyn_cast<UncondBrInst>(bb.getTerminator());
        br && bb.size() == 1 && opts.property != Property::Termination) {
      FunctionInfo &fi = info(*const_cast<Function *>(bb.getParent()));
      Loop *l = fi.li.getLoopFor(br->getSuccessor(0));
      return l && l->getHeader() == br->getSuccessor(0) && !l->contains(&bb) && endless(fi, l);
    }
    StringRef f = endCall(bb);
    if (cleansLeaks() || (tracksLeaks() && opts.memoryLeakCheck) || f.empty())
      return false;
    return f == "abort" || opts.property != Property::ValidMemSafety;
  }

  // The function bb calls when all it does is end the program by calling
  // one of ir::endsProcess; empty otherwise.
  static StringRef endCall(const BasicBlock &bb) {
    if (bb.size() != 2 || !isa<UnreachableInst>(bb.back()))
      return {};
    const auto *c = dyn_cast<CallInst>(&bb.front());
    const Function *f = c ? ir::calledFunction(*c) : nullptr;
    if (!f || !f->isDeclaration() ||
        !ir::endsProcess(f->getName()))
      return {};
    return f->getName();
  }

  // The most instructions one arrival may walk in an end region
  // (endsOnArrival). The region is walked once per arrival, every path of it
  // in full, so this bounds what each arrival adds to the walk.
  static constexpr unsigned MaxEndRegion = 64;
  static constexpr unsigned NoEndRegion = ~0u;

  // The instructions walked from bb over all its paths, when each ends the
  // program at unreachable (after a call to exit, abort or another function
  // that does not return), outside any loop and calling no function with a
  // body, whose walk the driver would suspend and resume in its block's
  // place in the region (finishBlock). More than budget otherwise. Only
  // results that hold at any budget are kept. The entry function's
  // return is left out: there each arrival's leak check reads every pointer
  // in its state again, which cost more than the merge (survey).
  unsigned endRegion(const BasicBlock &bb, unsigned budget) {
    if (auto it = endRegions.find(&bb); it != endRegions.end())
      return it->second;
    auto bodyless = [](const Instruction &i) {
      const auto *c = dyn_cast<CallBase>(&i);
      return !c || (ir::calledFunction(*c) && ir::calledFunction(*c)->isDeclaration());
    };
    if (!isa<UncondBrInst, CondBrInst, SwitchInst, UnreachableInst>(bb.getTerminator()) ||
        info(const_cast<Function &>(*bb.getParent())).li.getLoopFor(&bb) ||
        !all_of(bb, bodyless))
      return endRegions[&bb] = NoEndRegion;
    unsigned work = bb.size();
    SmallPtrSet<const BasicBlock *, 4> seen; // the terminator arrives once per block
    for (const BasicBlock *succ : successors(&bb)) {
      if (work > budget)
        break;
      if (!seen.insert(succ).second)
        continue;
      unsigned w = endRegion(*succ, budget - work);
      if (w == NoEndRegion)
        return endRegions[&bb] = NoEndRegion;
      work += w;
    }
    if (work <= budget || budget == MaxEndRegion) // exact, or too large at any budget
      endRegions[&bb] = work;
    return work;
  }

  // Whether an arrival at bb walks it at once (arrive): the selected
  // property inspects memory where the program ends, and every path from bb
  // ends it within MaxEndRegion instructions (endRegion).
  bool endsOnArrival(const BasicBlock &bb) {
    return (tracksLeaks() || cleansLeaks()) &&
           !exitsWithoutMemory(bb) && endRegion(bb, MaxEndRegion) <= MaxEndRegion;
  }

  // A result stored through a pointer chain may be tested after writes
  // to other fields. Resolve each access in the pre-allocation heap.
  // Only the final pointer reload may observe a write in this block.
  bool storedFailureExits(const CallBase &c, const memory::State &st) {
    if (threads || mutexOnly || opts.sequentialThreadPrefix || opts.induction ||
        opts.property != Property::UnreachCall || c.isTerminator() ||
        !c.getType()->isPointerTy() || c.getType()->getPointerAddressSpace() ||
        mem.layout().getIndexSizeInBits(0) != mem.pointerBits())
      return false;
    auto *br = dyn_cast<CondBrInst>(c.getParent()->getTerminator());
    auto *cmp = br ? dyn_cast<ICmpInst>(br->getCondition()) : nullptr;
    if (!cmp || !cmp->isEquality() || !isa<ConstantPointerNull>(cmp->getOperand(1)) ||
        !exitsWithoutMemory(*br->getSuccessor(cmp->getPredicate() == ICmpInst::ICMP_EQ ? 0 : 1)))
      return false;
    auto *test = dyn_cast<LoadInst>(cmp->getOperand(0));
    if (!test || test->getParent() != c.getParent() || !c.comesBefore(test))
      return false;

    const auto &dl = mem.layout();
    DenseMap<const Value *, Term> reads;
    auto address = [&](const Value *v, uint64_t bytes) -> Term {
      if (v->getType()->getPointerAddressSpace())
        return {};
      APInt delta(mem.pointerBits(), 0);
      auto *base = v->stripAndAccumulateConstantOffsets(dl, delta, true);
      Term p = reads.lookup(base);
      if (!p) {
        auto *def = dyn_cast<Instruction>(base);
        if (!def || (def->getParent() == c.getParent() && !def->comesBefore(&c)))
          return {};
        p = enc.bound(base);
      }
      return p ? mem.heapRange(p, delta.getZExtValue(), bytes) : Term();
    };
    SmallVector<std::pair<Term, uint64_t>, 4> writes;
    auto untouched = [&](Term at, uint64_t bytes) {
      // heapRange returns a concrete object and offset within its extent.
      for (const auto &[other, size] : writes) {
        if (mem.object(at) != mem.object(other))
          continue;
        auto a = t.constant(mem.offset(at))->getZExtValue();
        auto b = t.constant(mem.offset(other))->getZExtValue();
        if (a < b + size && b < a + bytes)
          return false;
      }
      return true;
    };

    Term saved;
    for (auto it = std::next(c.getIterator()); !it->isTerminator(); ++it) {
      const Instruction &i = *it;
      if (&i == cmp || isa<GetElementPtrInst>(i))
        continue;
      if (auto *store = dyn_cast<StoreInst>(&i)) {
        auto *v = store->getValueOperand();
        if (!store->isSimple() || (v != &c && !isa<ConstantInt>(v)))
          return false;
        uint64_t bytes = dl.getTypeStoreSize(v->getType());
        Term at = address(store->getPointerOperand(), bytes);
        if (!at || !untouched(at, bytes))
          return false;
        writes.emplace_back(at, bytes);
        if (v == &c)
          saved = at;
        continue;
      }
      auto *load = dyn_cast<LoadInst>(&i);
      if (!load || !load->isSimple() || load->getType() != c.getType())
        return false;
      uint64_t bytes = dl.getTypeStoreSize(load->getType());
      Term at = address(load->getPointerOperand(), bytes);
      if (!at)
        return false;
      if (load == test) {
        if (at != saved)
          return false;
        continue;
      }
      if (!untouched(at, bytes))
        return false;
      auto snapshot = st;
      Term value = mem.load(snapshot, at, load->getType());
      if (!mem.stablePointerSource(snapshot, at, value, mem.getContext()))
        return false;
      reads[load] = value;
    }
    return true;
  }

  // Whether an allocation failing at c only exits: c's block tests its result
  // against null and the null side calls exit or spins at once
  // (exitsWithoutMemory).
  // Before the test the block may store the result and load it back from
  // where it went (the same constant fields of the same address), load from
  // allocas only ever loaded and stored, and compute addresses. Nothing else
  // uses the result or the test, nothing is called but ir's checks (of other
  // pointers, which the success checks the same way), and once the result is
  // stored nothing else is loaded, since that could read the result too. A
  // failure there violates no property, so the call is taken to succeed.
  bool failureExits(const CallBase &c) {
    if (c.isTerminator()) // an invoke
      return false;
    SmallVector<const Value *, 2> holders; // where the result was stored
    auto isPrivate = [&](const Value *v) {
      auto *a = dyn_cast<AllocaInst>(v);
      return a && !llvm::is_contained(holders, v) && llvm::all_of(a->users(), [&](const User *u) {
        if (auto *st = dyn_cast<StoreInst>(u))
          return st->getValueOperand() != a;
        auto *ii = dyn_cast<IntrinsicInst>(u);
        return isa<LoadInst>(u) || (ii && ii->isLifetimeStartOrEnd());
      });
    };
    auto same = [&](auto &self, const Value *a, const Value *b) -> bool {
      if (a == b)
        return true;
      if (auto *la = dyn_cast<LoadInst>(a), *lb = dyn_cast<LoadInst>(b); la && lb)
        return la->getPointerOperand() == lb->getPointerOperand() &&
               la->getType() == lb->getType() && isPrivate(la->getPointerOperand());
      auto *ga = dyn_cast<GetElementPtrInst>(a), *gb = dyn_cast<GetElementPtrInst>(b);
      return ga && gb && ga->getSourceElementType() == gb->getSourceElementType() &&
             ga->hasAllConstantIndices() && gb->hasAllConstantIndices() &&
             llvm::equal(ga->indices(), gb->indices(),
                         [](const Use &x, const Use &y) { return x.get() == y.get(); }) &&
             self(self, ga->getPointerOperand(), gb->getPointerOperand());
    };
    SmallPtrSet<const Value *, 4> result{&c};
    const Value *test = nullptr;
    for (auto it = std::next(c.getIterator()); !it->isTerminator(); ++it) {
      const Instruction &i = *it;
      if (auto *st = dyn_cast<StoreInst>(&i)) {
        if (!st->isSimple() || !result.contains(st->getValueOperand()) ||
            result.contains(st->getPointerOperand()))
          return false;
        holders.push_back(st->getPointerOperand());
        continue;
      }
      auto uses = [&](const Use &u) { return result.contains(u.get()) || u.get() == test; };
      if (llvm::any_of(i.operands(), uses)) {
        auto *cmp = dyn_cast<ICmpInst>(&i);
        if (test || !cmp || !cmp->isEquality() || !isa<ConstantPointerNull>(cmp->getOperand(1)))
          return false;
        test = cmp;
      } else if (auto *ld = dyn_cast<LoadInst>(&i)) {
        const Value *at = ld->getPointerOperand();
        if (!ld->isSimple())
          return false;
        if (llvm::any_of(holders, [&](const Value *h) { return same(same, h, at); }))
          result.insert(ld);
        else if (!holders.empty() && !isPrivate(at))
          return false;
      } else if (auto *call = dyn_cast<CallBase>(&i)) {
        auto *ii = dyn_cast<IntrinsicInst>(call);
        const Function *f = ir::calledFunction(*call);
        if (!(ii && ii->isLifetimeStartOrEnd()) &&
            !(f && f->isDeclaration() && f->getName().starts_with("__vereda_check_")))
          return false;
      } else if (i.mayHaveSideEffects()) {
        return false;
      }
    }
    auto *br = dyn_cast<CondBrInst>(c.getParent()->getTerminator());
    if (!test || !br || br->getCondition() != test)
      return false;
    bool eq = cast<ICmpInst>(test)->getPredicate() == ICmpInst::ICMP_EQ;
    return exitsWithoutMemory(*br->getSuccessor(eq ? 0 : 1));
  }

  // On each incoming path the PHI has that path's value, whose range is
  // bounded by its edge facts. The union therefore lies in this hull on
  // every path reaching the block. Facts refine local simplification only;
  // they must not be asserted without the block's guard.
  struct PhiHull {
    Term result;
    unsigned index;
    uint64_t lo = UINT64_MAX, hi = 0;
  };

  void learnPhiRanges(ArrayRef<Arrival> arrivals, MutableArrayRef<PhiHull> hulls) {
    // Each arrival has its own immutable facts. Share range queries only
    // within that arrival, even for the same term on two incoming edges.
    if (hulls.empty())
      return;
    for (const Arrival &a : arrivals) {
      t.beginDecideBatch();
      bool active = false;
      for (auto &h : hulls) {
        if (!h.result)
          continue;
        auto range = t.rangeReuse(a.phiValues[h.index], [&](const Term &x) {
          return enc.known(a.facts, x);
        });
        if (!range) {
          h.result = {};
          continue;
        }
        h.lo = std::min(h.lo, range->lo);
        h.hi = std::max(h.hi, range->hi);
        if (!h.lo && h.hi == APInt::getMaxValue(h.result.width()).getZExtValue())
          h.result = {}; // no later arrival narrows a full-width hull
        else
          active = true;
      }
      if (!active)
        return;
    }
    // Publish in the original PHI order after all incoming queries.
    for (const auto &h : hulls)
      if (Term r = h.result)
        enc.learn(t.land(t.ule(t.bv(h.lo, r.width()), r),
                         t.ule(r, t.bv(h.hi, r.width()))), enc.facts);
  }

  // Keep only concrete alternatives the join is about to discard.
  // The new walk still has to reach an actual violation from entry.
  void cleanupAlternatives(CleanupInputs &inputs, ArrayRef<Arrival> arrivals) {
    for (auto *call : inputs.sites) {
      Term x = enc.bound(call);
      if (!x || !x.isBV() || x.width() > 64)
        continue;
      auto fixed = [&](const encode::Encoder::Facts &facts) -> std::optional<uint64_t> {
        if (auto *v = t.constant(enc.root(facts, x)))
          return v->getZExtValue();
        if (auto b = enc.known(facts, x); b && b->ulo == b->uhi)
          return b->ulo;
        return std::nullopt;
      };
      if (fixed(enc.facts))
        continue;
      for (const auto &a : arrivals)
        if (auto v = fixed(a.facts); v && inputs.seen.emplace(call, *v).second)
          inputs.values.emplace_back(call, ConstantInt::get(cast<IntegerType>(call->getType()), *v));
    }
  }

  void block(Frame &frame, BasicBlock &bb) {
    if (inductionLoop && &bb == inductionLoop->getHeader()) {
      firstLinks.clear();
      links.clear();
    }
    auto it = frame.arrivals.find(&bb);
    if (it == frame.arrivals.end() || it->second.empty()) // no edge into bb was taken in this pass
      return;
    SmallVector<Arrival, 2> arrivals = std::move(it->second);
    frame.arrivals.erase(it);
    Term guard = anyGuard(arrivals);
    enc.facts = common(arrivals);
    if (opts.cleanupInputs && arrivals.size() > 1 && mem.anyHeap() && stack.size() == 1)
      cleanupAlternatives(*opts.cleanupInputs, arrivals);
    // At a bare return from the sequential entry there is no caller to
    // consume memory. Keep the incoming guards and values for the trace.
    bool finalReturn = stack.size() == 1 && bb.getParent() == entryFn && !threads &&
                       !mutexOnly && opts.property == Property::NoOverflow &&
                       !tracksLeaks() && !cleansLeaks() && bb.size() == 1 &&
                       isa<ReturnInst>(bb.back());
    memory::State st = finalReturn || exitsWithoutMemory(bb)
                           ? arrivals[0].mem : merged(arrivals, guard);

    SmallVector<Term, 4> pastGuards;
    SmallVector<PhiHull, 4> hulls;
    unsigned p = 0;
    for (PHINode &phi : bb.phis()) {
      Term defined;
      if (threads && trace.thread &&
          all_of(arrivals, [&](const Arrival &a) { return p < a.phiDefined.size(); })) {
        defined = t.boolean(true);
        for (const auto &a : arrivals)
          defined = t.land(defined, t.lor(t.lnot(a.guard), a.phiDefined[p]));
      }
      // Small choices and bitvector joins retain their solver-friendly
      // shape; balancing five or more FP arrivals helps larger choices.
      if (phi.getType()->isFloatingPointTy() && arrivals.size() > 4) {
        enc.bind(&phi, balancedPhi(arrivals, guard, p));
        recordPhiDefined(phi, defined);
        ++p;
        continue;
      }
      Term r = arrivals[0].phiValues[p];
      // Each arrival's guard past the block's, which holds wherever the
      // phi is read: the whole path guard would repeat in the value, and
      // learning from it would walk the earlier conditions again (#453).
      if (pastGuards.empty() && arrivals.size() > 1)
        for (unsigned i = 1; i < arrivals.size(); ++i)
          pastGuards.push_back(t.past(arrivals[i].guard, guard));
      for (unsigned i = 1; i < arrivals.size(); ++i)
        r = t.ite(pastGuards[i - 1], arrivals[i].phiValues[p], r);
      enc.bind(&phi, r);
      recordPhiDefined(phi, defined);
      // Normalize around this iteration's counter, even when its current
      // value is the preceding counter plus one. Its square must remain
      // the same monomial as a prefix instantiated at that counter.
      if (phi.getType()->isIntegerTy())
        t.polynomialVariable(r);
      // common() cannot transfer bounds between differently named values.
      if (arrivals.size() > 1 && r.isBV() && r.width() <= 64 && !t.constant(r))
        hulls.push_back({r, p});
      ++p;
    }

    learnPhiRanges(arrivals, hulls);
    walkInstructions(frame, bb.begin(), guard, st);
  }

  // Select the multiplication instructions feeding a prefix value or a
  // comparison that reads its array. Stop at loads and phis: neither an
  // address nor an unrelated scalar recurrence belongs to that expression.
  void preparePrefixPolynomials(const Module &m) {
    if (!opts.induction || !opts.candidates)
      return;
    SmallPtrSet<const Value *, 8> arrays;
    auto operands = [](const Value *v, SmallVectorImpl<const Value *> &work) {
      if (auto *i = dyn_cast<Instruction>(v)) {
        if (auto *select = dyn_cast<SelectInst>(i)) {
          work.push_back(select->getTrueValue());
          work.push_back(select->getFalseValue());
        } else if (isa<BinaryOperator, CastInst>(i))
          for (const Value *operand : i->operands())
            work.push_back(operand);
      }
    };
    SmallPtrSet<const Value *, 32> marked;
    auto mark = [&](const Value *value) {
      SmallVector<const Value *, 16> work{value};
      while (!work.empty()) {
        const Value *v = work.pop_back_val();
        if (!marked.insert(v).second)
          continue;
        if (auto *i = dyn_cast<BinaryOperator>(v); i && i->getOpcode() == Instruction::Mul)
          prefixProducts.insert(i);
        operands(v, work);
      }
    };
    for (const auto &c : opts.candidates->list)
      if (auto *store = dyn_cast_or_null<StoreInst>(c.prefixStore)) {
        arrays.insert(getUnderlyingObject(store->getPointerOperand()));
        mark(store->getValueOperand());
      }
    if (arrays.empty())
      return;
    for (const Function &f : m)
      for (const Instruction &inst : instructions(f))
        if (auto *cmp = dyn_cast<ICmpInst>(&inst);
            cmp && cmp->getOperand(0)->getType()->isIntegerTy()) {
          SmallVector<const Value *, 16> work{cmp->getOperand(0), cmp->getOperand(1)};
          SmallPtrSet<const Value *, 16> seen;
          bool reader = false;
          while (!work.empty() && !reader) {
            const Value *v = work.pop_back_val();
            if (!seen.insert(v).second)
              continue;
            if (auto *load = dyn_cast<LoadInst>(v))
              reader = arrays.contains(getUnderlyingObject(load->getPointerOperand()));
            else
              operands(v, work);
          }
          if (reader) {
            mark(cmp->getOperand(0));
            mark(cmp->getOperand(1));
          }
        }
  }

  uint64_t storageAllowance(uint64_t iterationInstructions) const {
    return uint64_t(opts.foldedTermBudget) * std::max(uint64_t(1), iterationInstructions) * 32;
  }
  struct InductionStorage {
    uint64_t entry, instructions, maxIteration = 0;
  };
  void checkInductionStorage(Frame &frame, Loop *l) {
    if (!opts.inductionStorageStop || !opts.foldedTermBudget)
      return;
    const uint64_t retained = retainedSize();
    uint64_t instructions = frame.unrolled[l].instructions;
    auto [entry, fresh] = inductionStorageEntries.try_emplace(l,
        InductionStorage{retained, instructions});
    if (instructions < entry->second.instructions)
      entry->second = {retained, instructions};
    auto &progress = entry->second;
    progress.maxIteration = std::max(progress.maxIteration,
                                     instructions - progress.instructions);
    progress.instructions = instructions;
    if (retained > progress.entry &&
        retained - progress.entry >= storageAllowance(progress.maxIteration)) {
      *opts.inductionStorageStop = "retained induction storage budget exhausted";
      throw Unsupported(*opts.inductionStorageStop);
    }
  }

  uint64_t retainedSize() const {
    // Count shared map nodes once while alive, including snapshots retained by
    // other walks. Freed construction paths no longer consume storage. The
    // remaining arenas and trace belong to this walk.
    return t.retainedCount() + 2 * memory::CellMap::liveNodeCount() +
           memory::Trie<Term>::liveNodeCount() + memory::Trie<bool>::liveNodeCount() +
           4 * trace.size() + mem.objectCount() + 2 * rangeObservations;
  }

  void observeGrowth(Term value, bool countUse = true, bool foldValue = true) {
    if (meteringGrowth && incremental && pendingGrowth < foldBudget)
      pendingGrowth += enc.chargeGrowth(foldValue ? enc.assuming(value) : value, growthTerms,
                                        foldBudget - pendingGrowth, countUse);
  }

  void walkInstructions(Frame &frame, BasicBlock::iterator from, Term guard, memory::State &st) {
    mem.setContext(guard);
    Loop *counterLoop = nullptr;
    size_t counterDepth = callStack.size();
    bool extension = frame.inheritedExtension;
    if (frame.metered || extension || opts.inductionStorageStop) {
      Loop *owner = info(*from->getFunction()).li.getLoopFor(from->getParent());
      for (Loop *l = owner; l; l = l->getParentLoop()) {
        auto progress = frame.unrolled.find(l);
        if (progress != frame.unrolled.end()) extension |= progress->second.extending;
      }
      if (owner) {
        auto progress = frame.unrolled.find(owner);
        if ((progress != frame.unrolled.end() && progress->second.extending) ||
            opts.inductionStorageStop)
          counterLoop = owner;
      } else if (frame.callerMeter) {
        counterDepth = frame.callerMeter->first;
        counterLoop = frame.callerMeter->second;
      }
    }
    SaveAndRestore observeScope(meteringGrowth, extension);
    auto meter = counterLoop ? std::make_optional(std::make_pair(counterDepth, counterLoop))
                             : std::nullopt;
    SaveAndRestore ownerScope(instructionMeter, meter);
    for (Instruction &inst : make_range(from, from->getParent()->end())) {
      if (counterLoop) {
        Frame &owner = counterDepth == callStack.size() ? frame : callStack[counterDepth].frame;
        ++owner.unrolled[counterLoop].instructions;
      }
      if (mutexOnly && !isa<PHINode>(inst)) {
        // The SC encoder fixes these clocks to program order for one thread.
        trace.clock = enc.fresh(Type::getInt64Ty(inst.getContext()), "sc_clock");
        currentEvent = events.events.size();
        threadAttempt = guard;
        events.events.push_back({concurrency::Event::Local, 0, currentEvent,
                                 guard, trace.clock, {}, {}, 0, trace.size()});
      }
      // A nondet value comes without a write. Any other call may write.
      if (auto *call = dyn_cast<CallBase>(&inst); call && call->mayWriteToMemory()) {
        Function *f = ir::calledFunction(*call);
        if (!f || !f->isDeclaration() || !call->arg_empty() ||
            !f->getName().starts_with("__VERIFIER_nondet_"))
          st.predicateCounts.clear();
      }
      Term arrival = guard;
      if (threads && !isa<PHINode>(inst)) {
        threadInstruction(inst, guard);
        mem.setContext(guard);
      }
      for (const DbgRecord &rec : inst.getDbgRecordRange()) {
        if (trackExitRoots)
          updateNamedRoot(frame, rec, arrival);
        if (!opts.induction) {
          if (const CachedDbgAssign *a = cachedDbgAssign(rec)) {
            if (Term v = traceValue(a->value))
              trace.add(Step::Assignment, guard, a->locId, a->textId, v, a->isUnsigned, 0, nullptr,
                        {}, a->isFloat, a->isPointer, a->artificial, a->type, 0,
                        frame.traceInvocation, a->pointerLocal);
            else if (a->pointerLocal)
              trace.heapAliases = false;
          }
        }
      }
      if (isa<PHINode>(inst))
        continue;
      // An SC prefix can stop immediately before this instruction. Its
      // operands and active frames still exist, including a pending return.
      if (!workers.empty() && tracksLeaks() && arrival != guard) {
        mem.setContext(arrival);
        captureLeakRoots(frame, inst, st, t.land(arrival, t.lnot(guard)), nullptr, true);
        mem.setContext(guard);
      }
      if (opts.induction && mem.hasHistory() && !coversHistory(inst)) {
        // A site can have several live or dangling generations. Never use
        // equality of summary tags as equality of concrete objects, or the
        // bytes, size or dead bit of one generation as another's. Split
        // before observing such a pointer. Like an inner cut, the missing
        // arm must be proved unreachable even in hypothesis iterations.
        Term opaque = t.boolean(false);
        for (const Value *op : inst.operands()) {
          if (!op->getType()->isPointerTy()) {
            // An aggregate can carry several aliases. Until every field
            // can be projected, do not equate two older generations.
            if (containsPointer(op->getType()))
              opaque = t.boolean(true);
            continue;
          }
          if (!isa<Constant>(op) || isa<ConstantExpr>(op))
            if (mayBeHistorical(op))
              if (Term p = isa<ConstantExpr>(op) ? enc.value(op) : enc.bound(op))
                opaque = t.lor(opaque, mem.historical(p));
        }
        Term missed = t.land(guard, opaque);
        if (!t.isFalse(missed)) {
          auto *tr = opts.candidateTransition;
          auto refuse = [&] {
            tr->missingHistory = true;
            // Dump modes bypass the driver's early refusal. They must still
            // see a mandatory cut rather than prove the unfinished walk.
            claim(checks::Property::Unwinding, ir::location(inst),
                  "historical observation is not modeled for the selected "
                  "property",
                  "", 0, t.boolean(true), {&inst, &historyCheck});
            util::info() << "Inductive step k = " << opts.induction
                         << " inconclusive\n";
            util::info() << "Historical observation is not modeled for the "
                            "selected property\n";
            auto loc = ir::location(inst);
            util::info() << "Historical observation: " << inst.getOpcodeName()
                         << " in " << loc.function << " line " << loc.line << "\n";
            if (auto *c = dyn_cast<CallBase>(&inst); c && c->getCalledFunction())
              util::info() << "Historical callee: " << c->getCalledFunction()->getName() << "\n";
            throw HistoricalObservationRefused{};
          };
          // The remaining properties can need the size, lifetime or
          // contents of a particular generation. The exact base can
          // still check them when the step stops here.
          if (incremental && tr && !scalarHistoryProperty())
            refuse();
          // Scalar properties first test feasibility. A first hypothesis
          // that needs an uncovered identity cannot support a proof.
          if (tr && opts.induction == 1 && assumingIteration &&
              !tr->missingHistory && std::getenv("VEREDA_TRACE_QUERIES")) {
            auto loc = ir::location(inst);
            util::info() << "Historical coverage query: " << inst.getOpcodeName()
                         << " in " << loc.function << " line " << loc.line << "\n";
            inst.print(util::info());
            util::info() << "\n";
          }
          if (tr && opts.induction == 1 && assumingIteration &&
              !tr->missingHistory && !unreachable(missed)) {
            tr->missingHistory = true;
            if (incremental)
              refuse();
          }
          claim(checks::Property::Unwinding, ir::location(inst),
                "historical allocation identity needed", "", 0, missed, {&inst, &historyCheck});
          guard = t.land(guard, t.lnot(opaque));
          if (t.isFalse(guard))
            break;
          mem.setContext(guard);
        }
      }
      if (inst.isTerminator())
        terminator(frame, inst, guard, st);
      else if (auto *c = dyn_cast<CallBase>(&inst)) {
        Term entered = guard;
        guard = call(frame, *c, guard, st);
        // A blocking operation can stop after the instruction was entered
        // but before it returned. Its caller still owns the same roots.
        if (!workers.empty() && tracksLeaks() && guard != entered) {
          const Function *f = ir::calledFunction(*c);
          if (f && is_contained<StringRef>({"pthread_mutex_lock", "pthread_rwlock_rdlock",
                  "pthread_rwlock_wrlock", "sem_wait", "__vereda_sync_once_enter",
                  "__vereda_sync_barrier_resume"}, f->getName()))
            captureLeakRoots(frame, inst, st, t.land(entered, t.lnot(guard)), nullptr, true);
        }
        if (pendingCall || t.isFalse(guard))
          break;
        mem.setContext(guard); // the callee's blocks set their own
      }
      else {
        if (!memoryAccess(frame, inst, guard, st)) {
          if (pointerDifference(&inst))
            differenceInObject(inst, guard);
          enc.encode(inst);
          // A historical site names several generations, including dangling
          // ones. Equality of their tags and offsets is not object equality.
          // Independent choices include every concrete comparison outcome;
          // do not constrain a later comparison using this observation.
          if (auto *cmp = dyn_cast<ICmpInst>(&inst);
              cmp && cmp->isEquality() && cmp->getOperand(0)->getType()->isPointerTy() &&
              !isa<ConstantPointerNull>(cmp->getOperand(0)) &&
              !isa<ConstantPointerNull>(cmp->getOperand(1)) &&
              opts.induction && mem.hasHistory() && coversHistory(inst)) {
            Term old = t.lor(mem.historical(enc.value(cmp->getOperand(0))),
                             mem.historical(enc.value(cmp->getOperand(1))));
            if (!t.isFalse(old) && (mayBeHistorical(cmp->getOperand(0)) ||
                                     mayBeHistorical(cmp->getOperand(1))))
              enc.bind(cmp, t.ite(old, enc.fresh(cmp->getType(), "history.compare"), enc.bound(cmp)));
            if (Term same = repeatedLink(*cmp))
              enc.bind(cmp, t.ite(same, t.boolean(cmp->getPredicate() == ICmpInst::ICMP_EQ),
                                  enc.bound(cmp)));
            else if (Term distinct = generationSeparation(*cmp))
              enc.bind(cmp, t.ite(distinct, t.boolean(cmp->getPredicate() == ICmpInst::ICMP_NE),
                                  enc.bound(cmp)));
          }
          if (auto *cmp = dyn_cast<ICmpInst>(&inst);
              !threads && opts.property == Property::UnreachCall && cmp && cmp->isEquality() &&
              cmp->getOperand(0)->getType()->isIntegerTy() && !t.constant(enc.bound(&inst))) {
            Term a = enc.value(cmp->getOperand(0)), b = enc.value(cmp->getOperand(1));
            if (t.polynomialEquality(guard, a, b) ||
                (summary && t.transitionEquality(guard, a, b)) ||
                (summaryCount && !opts.induction && polynomialIdentity(guard, a, b)))
              enc.bind(&inst, t.boolean(cmp->getPredicate() == CmpInst::ICMP_EQ));
          }
          if (prefixProducts.contains(&inst))
            enc.bind(&inst, t.pointwisePolynomial(enc.bound(&inst)));
        }
        if (t.isFalse(guard))
          break;
      }
    }
  }

  // When whole-program points-to gives a complete set of zero-offset function
  // targets (plus null) for a historical pointer load, restrict the fresh value
  // to those targets so lowered indirect calls drop unreachable arms.
  Term historicalFunctionChoice(const LoadInst &load) {
    const auto *pt = getPointsTo();
    if (!pt)
      return {};
    auto fns = pt->functionTargets(&load);
    if (!fns)
      return {};
    SmallVector<Term, 4> targets;
    targets.reserve(fns->size());
    for (const Function *fn : *fns) {
      Term p = mem.globalIfAny(fn);
      if (!p)
        return {};
      targets.push_back(p);
    }
    Term choice = mem.null();
    if (targets.empty())
      return choice;
    unsigned bits = std::max<unsigned>(1, llvm::Log2_64_Ceil(targets.size() + 1));
    Term pick = enc.fresh(IntegerType::get(load.getContext(), bits), "history.fn");
    for (size_t i = 0; i < targets.size(); ++i)
      choice = t.ite(t.eq(pick, t.bv(i + 1, bits)), targets[i], choice);
    return choice;
  }

  // Each observation can address a different generation of the same site.
  // Stores to the summary row therefore never constrain this value. In a
  // sequential step an atomic observation has the same abstraction as a load.
  Term historicalRead(Instruction &inst, const Value *address, Term p,
                      Type *ty, Term value) {
    if (opts.induction && mem.hasHistory() && coversHistory(inst) &&
        mayBeHistorical(address)) {
      Term old = mem.historical(p);
      if (!t.isFalse(old)) {
        if (onHistory) onHistory(&inst);
        Term any;
        if (ty->isPointerTy()) {
          if (auto *load = dyn_cast<LoadInst>(&inst))
            any = historicalFunctionChoice(*load);
          if (!any)
            any = mem.headerPointer();
        } else {
          any = enc.fresh(ty, "history.read");
        }
        value = t.ite(old, any, value);
      }
    }
    return value;
  }

  // Both properties check scalar observations. Neither asks whether an
  // access fits in the object or the generation is still alive.
  bool scalarHistoryProperty() const {
    return opts.property == Property::UnreachCall || opts.property == Property::NoOverflow;
  }

  // An old tag may represent multiple allocations. Recover a common size
  // from all SSA origins and a constant displacement from their base.
  // Null cannot be the historical alternative.
  std::optional<std::pair<uint64_t, uint64_t>>
  historicalExtent(const Value *p, const Loop *local = nullptr,
                   SmallPtrSetImpl<const CallBase *> *sites = nullptr) {
    unsigned bits = mem.pointerBits();
    APInt offset(bits, 0);
    const Value *base = p->stripAndAccumulateConstantOffsets(mem.layout(), offset, true);
    SmallVector<const Value *, 8> work{base};
    SmallPtrSet<const Value *, 16> seen;
    std::optional<uint64_t> size;
    while (!work.empty()) {
      const Value *v = work.pop_back_val();
      if (!seen.insert(v).second || isa<ConstantPointerNull>(v))
        continue;
      // A value carried out of this loop and back in may have passed
      // through a release outside the inventoried transition.
      if (local && (!isa<Instruction>(v) || !local->contains(cast<Instruction>(v))))
        return std::nullopt;
      if (auto *phi = dyn_cast<PHINode>(v)) {
        for (const auto &op : phi->incoming_values())
          work.push_back(op.get());
        continue;
      }
      if (auto *sel = dyn_cast<SelectInst>(v)) {
        work.push_back(sel->getTrueValue());
        work.push_back(sel->getFalseValue());
        continue;
      }
      auto *call = dyn_cast<CallBase>(v);
      auto *f = call ? call->getCalledFunction() : nullptr;
      if (!f || !f->isDeclaration() ||
          (f->getName() != "malloc" && f->getName() != "calloc") ||
          call->arg_size() != (f->getName() == "malloc" ? 1u : 2u))
        return std::nullopt;
      APInt extent(bits, 1);
      for (const auto &arg : call->args()) {
        auto *c = dyn_cast<ConstantInt>(arg.get());
        if (!c || c->getBitWidth() != bits)
          return std::nullopt;
        bool overflow = false;
        extent = extent.umul_ov(c->getValue(), overflow);
        if (overflow)
          return std::nullopt;
      }
      if (size && *size != extent.getZExtValue())
        return std::nullopt;
      if (sites)
        sites->insert(call);
      size = extent.getZExtValue();
    }
    if (!size)
      return std::nullopt;
    return std::make_pair(*size, offset.getZExtValue());
  }

  // Prove a field invariant simultaneously for all the generations a
  // header PHI can name. The only external input is null. A backedge
  // can retain any old selection or introduce a fresh object. Every
  // such object must have been initialized before it can be carried.
  Term generationFieldConstraint(LoadInst &load, Term value) {
    if (!inductionLoop || !inductionLoop->contains(&load) || innerInvocation(inductionLoop) ||
        !inductionLoop->isInnermost() || !load.isSimple() || !load.getType()->isIntegerTy() ||
        !scalarHistoryProperty() || threads || opts.sequentialThreadPrefix)
      return {};
    APInt offset(mem.pointerBits(), 0);
    auto *phi = dyn_cast<PHINode>(load.getPointerOperand()->stripAndAccumulateConstantOffsets(
        mem.layout(), offset, true));
    if (!phi || phi->getParent() != inductionLoop->getHeader())
      return {};
    SmallPtrSet<const CallBase *, 4> sites;
    auto extent = historicalExtent(load.getPointerOperand(), inductionLoop, &sites);
    if (!extent)
      return {};
    auto &fi = info(*load.getFunction());
    const auto &effects = headerEffects(fi, inductionLoop);
    if (effects.releases() || effects.external || effects.implicitWrites ||
        !effects.stackSites.empty())
      return {};
    auto values = analysis::generationValues(*inductionLoop, fi.dt, load, sites,
                                             extent->first, extent->second);
    if (values.empty())
      return {};
    // Constrain the observation we already have. A historical read
    // stays independent, while a concrete store can still determine
    // the exact value and its relation to other SSA values.
    Term allowed = mem.equal(enc.value(phi), mem.null());
    for (auto *v : values)
      allowed = t.lor(allowed, t.eq(value, enc.value(v)));
    return allowed;
  }

  struct Link {
    const PHINode *root;
    const LoadInst *first;
    Term valid;
  };
  using LinkKey = std::pair<const Value *, uint64_t>;
  DenseMap<LinkKey, bool> linkProofs;
  DenseMap<LinkKey, const LoadInst *> firstLinks;
  DenseMap<const Value *, Link> links;

  // Every generation at the root must initialize this field with null
  // or a strictly older pointer from the same closed set of sites.
  bool olderLink(const PHINode *root, LoadInst &load, uint64_t offset) {
    auto &fi = info(*load.getFunction());
    const auto &effects = headerEffects(fi, inductionLoop);
    if (effects.releases() || effects.external || effects.implicitWrites ||
        !effects.stackSites.empty())
      return false;
    SmallPtrSet<const CallBase *, 4> sites;
    auto extent = historicalExtent(root, inductionLoop, &sites);
    if (!extent)
      return false;
    auto values = analysis::generationValues(*inductionLoop, fi.dt, load, sites,
                                             extent->first, offset);
    if (values.empty())
      return false;
    for (const Value *v : values) {
      if (isa<ConstantPointerNull>(v))
        continue;
      auto *source = dyn_cast<PHINode>(v);
      SmallPtrSet<const CallBase *, 4> origins;
      if (!source || source->getParent() != root->getParent() ||
          !historicalExtent(source, inductionLoop, &origins) ||
          !llvm::all_of(origins, [&](auto *site) { return sites.contains(site); }))
        return false;
    }
    return true;
  }

  // Intern paths by SSA root and successive byte offsets. The history
  // tag alone cannot distinguish two objects born at the same site.
  Term observedLink(LoadInst &load, Term pointer, Term value) {
    if (!inductionLoop || !inductionLoop->contains(&load) || !inductionLoop->isInnermost() ||
        innerInvocation(inductionLoop) || !scalarHistoryProperty() || threads ||
        opts.sequentialThreadPrefix || !load.isSimple() || load.getPointerAddressSpace() ||
        load.getType()->getPointerAddressSpace())
      return value;
    APInt at(mem.pointerBits(), 0);
    const Value *base = load.getPointerOperand()->stripAndAccumulateConstantOffsets(
        mem.layout(), at, true);
    auto *root = dyn_cast<PHINode>(base);
    const Value *prefix = base;
    Term valid = t.boolean(true);
    if (!root) {
      auto parent = links.find(base);
      if (parent == links.end())
        return value;
      root = parent->second.root;
      prefix = parent->second.first;
      valid = parent->second.valid;
    }
    if (root->getParent() != inductionLoop->getHeader())
      return value;
    uint64_t offset = at.getZExtValue();
    auto [proof, inserted] = linkProofs.try_emplace({root, offset}, false);
    if (inserted)
      proof->second = olderLink(root, load, offset);
    if (!proof->second)
      return value;
    // Test the dominating observation at every prefix. If the path
    // to it was valid, this immutable link still names the same object.
    valid = t.land(valid, t.lnot(mem.equal(enc.value(prefix), mem.null())));
    auto &first = firstLinks[{prefix, offset}];
    if (!first || !info(*load.getFunction()).dt.dominates(first, &load))
      first = &load;
    links[&load] = {root, first, valid};
    if (first == &load)
      return value;
    // Only the historical arm is approximate. Keep exact loads and
    // require the full path to be valid on both observations.
    Term same = t.land(valid, links.lookup(first).valid);
    return t.ite(t.land(same, mem.historical(pointer)), enc.value(first), value);
  }

  Term repeatedLink(ICmpInst &cmp) {
    if (!inductionLoop || !inductionLoop->contains(&cmp) || links.empty() ||
        innerInvocation(inductionLoop))
      return {};
    auto a = links.find(cmp.getOperand(0)), b = links.find(cmp.getOperand(1));
    if (a == links.end() || b == links.end() || a->second.first != b->second.first)
      return {};
    return t.land(a->second.valid, b->second.valid);
  }

  // If the two pointers must be distinct, refine just this comparison.
  // In particular no generation number is attached to the history tag.
  Term generationSeparation(ICmpInst &cmp) {
    auto *owner = dyn_cast<PHINode>(cmp.getOperand(0));
    Value *other = cmp.getOperand(1);
    if (!owner) {
      owner = dyn_cast<PHINode>(cmp.getOperand(1));
      other = cmp.getOperand(0);
    }
    if (!owner || !inductionLoop || owner->getParent() != inductionLoop->getHeader() ||
        !inductionLoop->contains(&cmp) || !inductionLoop->isInnermost() ||
        innerInvocation(inductionLoop) || !scalarHistoryProperty() || threads ||
        opts.sequentialThreadPrefix || !isa<PHINode, LoadInst>(other))
      return {};
    if (isa<LoadInst>(other)) {
      auto link = links.find(other);
      return link != links.end() && link->second.root == owner ? link->second.valid : Term{};
    }
    auto *phi = cast<PHINode>(other);
    if (phi->getParent() != owner->getParent())
      return {};
    auto &fi = info(*cmp.getFunction());
    const auto &effects = headerEffects(fi, inductionLoop);
    if (effects.releases() || effects.external || effects.implicitWrites ||
        !effects.stackSites.empty())
      return {};
    auto extent = historicalExtent(owner, inductionLoop);
    auto rhs = historicalExtent(phi, inductionLoop);
    if (!extent || !extent->first || !rhs || !rhs->first ||
        !analysis::distinctGenerations(*inductionLoop, *owner, *phi))
      return {};
    return t.lnot(t.land(mem.equal(enc.value(owner), mem.null()),
                         mem.equal(enc.value(phi), mem.null())));
  }

  // The header receives null on entry and a fresh allocation or null on
  // every backedge. If only the old header value can be released, the
  // replacement stays live even when it is allocated before the release.
  // Prove this for the SSA value, never for every generation of its tag.
  bool liveReplacement(const Instruction &inst, const analysis::HeaderWrites &effects) {
    const Value *address = getLoadStorePointerOperand(&inst);
    auto *call = dyn_cast<CallBase>(&inst);
    if (call)
      address = call->getArgOperand(0);
    if (!address || !historicalExtent(address, inductionLoop))
      return false;
    APInt offset(mem.pointerBits(), 0);
    auto *phi = dyn_cast<PHINode>(
        address->stripAndAccumulateConstantOffsets(mem.layout(), offset, true));
    auto *header = inductionLoop->getHeader();
    if (!phi || phi->getParent() != header)
      return false;
    for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
      auto *v = phi->getIncomingValue(i);
      if (isa<ConstantPointerNull>(v))
        continue;
      auto *alloc = dyn_cast<CallBase>(v);
      if (!inductionLoop->contains(phi->getIncomingBlock(i)) || !alloc ||
          !effects.sites.contains(alloc))
        return false;
    }

    // Stop at the header, where the SSA value changes. Include cycles
    // through the observation's own block, even for free itself.
    SmallVector<const BasicBlock *, 8> work;
    for (auto *release : effects.releaseSites) {
      auto *f = release->getCalledFunction();
      if (!inductionLoop->contains(release) || !f || !f->isDeclaration() ||
          f->getName() != "free" || release->getArgOperand(0) != phi)
        return false;
      if (release->getParent() == inst.getParent() && release->comesBefore(&inst))
        return false;
      for (auto *next : successors(release->getParent()))
        work.push_back(next);
    }
    SmallPtrSet<const BasicBlock *, 8> seen;
    while (!work.empty()) {
      auto *bb = work.pop_back_val();
      if (bb == header || !inductionLoop->contains(bb) || !seen.insert(bb).second)
        continue;
      if (bb == inst.getParent())
        return false;
      for (auto *next : successors(bb))
        work.push_back(next);
    }
    return true;
  }

  // With no releases the entire history stays live. Otherwise require
  // an individual proof for the pointer observed by this instruction.
  bool liveHistory(const Instruction &inst) {
    if (!inductionLoop || !inductionLoop->contains(&inst) || !mem.hasHistory() ||
        opts.property != Property::ValidMemSafety || threads || opts.sequentialThreadPrefix ||
        innerInvocation(inductionLoop))
      return false;
    auto &fi = info(*inductionLoop->getHeader()->getParent());
    const auto &effects = headerEffects(fi, inductionLoop);
    return !effects.external && effects.stackSites.empty() &&
           effects.sites.size() == mem.historyCount() &&
           llvm::equal(historySites, effects.sites) &&
           (!effects.releases() || liveReplacement(inst, effects));
  }

  // Free observes the base itself. A derived address with a nonzero
  // displacement is never justified by the lifetime proof.
  bool liveHeaderBase(const CallBase &call) {
    if (!inductionLoop || call.arg_size() != 1 || call.hasOperandBundles() ||
        call.isByValArgument(0))
      return false;
    auto *phi = dyn_cast<PHINode>(call.getArgOperand(0));
    return phi && phi->getParent() == inductionLoop->getHeader() && liveHistory(call) &&
           historicalExtent(phi, inductionLoop).has_value();
  }

  bool coversHistory(Instruction &inst) {
    // These carry the tag and update at most the offset. Historical
    // offsets are relative to the tag's base, so the address remains
    // exact even when two generations have the same tag.
    if (inst.getType()->isPointerTy() && isa<SelectInst, FreezeInst, GetElementPtrInst>(inst))
      return true;
    if (!threads && !opts.sequentialThreadPrefix && opts.property == Property::ValidMemSafety) {
      if (auto *cmp = dyn_cast<ICmpInst>(&inst))
        return cmp->isEquality() && cmp->getOperand(0)->getType()->isPointerTy();
      if (auto *load = dyn_cast<LoadInst>(&inst))
        return load->isSimple() && load->getType()->isIntegerTy() && liveHistory(inst) &&
               historicalExtent(load->getPointerOperand()).has_value();
      if (auto *store = dyn_cast<StoreInst>(&inst)) {
        if (!store->isSimple() || !liveHistory(inst) ||
            !historicalExtent(store->getPointerOperand()))
          return false;
        Value *value = store->getValueOperand();
        if (value->getType()->isIntegerTy())
          return true;
        // The destination can be a live historical generation. The stored
        // pointer itself must not need a generation-specific identity.
        if (!value->getType()->isPointerTy() || value->getType()->getPointerAddressSpace() ||
            store->getPointerAddressSpace() || summary || opts.uninitCheck)
          return false;
        if (isa<ConstantPointerNull, GlobalValue>(value))
          return true;
        if (isa<Constant>(value))
          return false;
        Term v = std::as_const(enc).bound(value);
        return v && t.isFalse(mem.historical(v));
      }
      if (auto *call = dyn_cast<CallBase>(&inst)) {
        auto *fn = call->getCalledFunction();
        if (!fn || !fn->isDeclaration() || call->hasOperandBundles() || call->arg_empty() ||
            !call->getArgOperand(0)->getType()->isPointerTy())
          return false;
        if (fn->getName() == "free" || fn->getName() == "__vereda_check_free")
          return liveHeaderBase(*call);
        if (fn->getName() == "__vereda_check_deref")
          return liveHistory(inst);
        if (fn->getName() == "__vereda_object_size" || fn->getName() == "__vereda_check_access")
          return historicalExtent(call->getArgOperand(0)).has_value();
      }
      return false;
    }
    if (threads || opts.sequentialThreadPrefix || !scalarHistoryProperty())
      return false;
    if (ir::addressOperand(&inst))
      return true;
    // Ordered comparisons use addresses. Equality involving history is
    // abstracted independently after encoding, since tags merge generations.
    if (auto *cmp = dyn_cast<ICmpInst>(&inst); cmp && cmp->getOperand(0)->getType()->isPointerTy())
      return true;
    if (auto *ret = dyn_cast<ReturnInst>(&inst))
      return ret->getReturnValue() && ret->getReturnValue()->getType()->isPointerTy();
    if (auto *l = dyn_cast<LoadInst>(&inst))
      return l->getType()->isIntegerTy() || (!l->isAtomic() && l->getType()->isPointerTy());
    if (auto *rmw = dyn_cast<AtomicRMWInst>(&inst))
      return rmw->getType()->isIntegerTy();
    if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&inst))
      return cx->getCompareOperand()->getType()->isIntegerTy();
    // Concrete destinations keep both address and provenance. Stores
    // to a summary row cannot constrain a later historical read.
    if (auto *w = dyn_cast<StoreInst>(&inst)) {
      Type *ty = w->getValueOperand()->getType();
      return ty->isIntegerTy() || (!w->isAtomic() && ty->isPointerTy());
    }
    // An ordinary call binds the exact arguments. Check the first
    // observation in its body. By-value copies read memory at entry.
    if (auto *c = dyn_cast<CallBase>(&inst)) {
      auto *callee = c->getCalledFunction();
      // The encoder lowers a remaining objectsize to LLVM's unknown-size
      // constant. It observes neither an address identity nor an extent.
      if (callee && callee->getIntrinsicID() == Intrinsic::objectsize)
        return true;
      if (callee && callee->isDeclaration() && c->arg_size() == 1 &&
          c->getArgOperand(0)->getType()->isPointerTy() &&
          !c->hasOperandBundles() && !c->isByValArgument(0) &&
          (ir::libraryName(*callee) == "free" || callee->getName() == "__vereda_check_free"))
        return true;
      if (callee && c->arg_size() >= 3 && !c->hasOperandBundles() &&
          none_of(c->args(), [&](const Use &arg) {
            return c->isByValArgument(c->getArgOperandNo(&arg));
          })) {
        StringRef name = callee->getName();
        // Bulk reads refresh the summary rows before copying bytes and
        // provenance. A bulk write cannot constrain later historical reads.
        if (name.starts_with("llvm.memcpy") || name.starts_with("llvm.memmove") ||
            name.starts_with("llvm.memset") || name == "memcpy" ||
            name == "memmove" || name == "memset")
          return true;
      }
      if (callee && callee->isDeclaration() && callee->getName() == "__vereda_object_size" &&
          c->arg_size() == 1 && c->getArgOperand(0)->getType()->isPointerTy() &&
          c->getType()->isIntegerTy() && !c->hasOperandBundles() && !c->isByValArgument(0))
        return true;
      if (callee && isHistoricalStringSummaryCall(*c, *callee))
        return true;
      if (callee && callee->isDeclaration() &&
          callee->getName().starts_with("__vereda_unknown_target") &&
          !c->hasOperandBundles() &&
          none_of(c->args(), [&](const Use &arg) {
            return c->isByValArgument(c->getArgOperandNo(&arg)) ||
                   (containsPointer(arg->getType()) && !arg->getType()->isPointerTy());
          }))
        return true;
      // These models use ordinary byte loads, stores and padding by
      // memset. The asm lowering calls a private copy of the port model
      // when a wrapper owns the public name.
      auto byteTransfer = [](StringRef name) {
        if (name == "strncpy" || name == "stpncpy")
          return true;
        name.consume_front("__vereda_rep_");
        return is_contained<StringRef>({"insb", "insw", "insl", "outsb", "outsw", "outsl"}, name);
      };
      // The linked formatter passes pointer tags through the variadic
      // save area. Its string loads, destination and count stores are
      // ordinary memory operations. Keep checking calls within the model.
      return callee && !callee->isDeclaration() &&
             (!callee->getMetadata("vereda.linked.model") ||
              callee->getMetadata("vereda.closed.formatter") ||
              byteTransfer(callee->getName())) &&
             !callee->isIntrinsic() && !c->hasOperandBundles() &&
             c->arg_size() >= callee->arg_size() &&
             none_of(c->args(), [&](const Use &arg) {
               return c->isByValArgument(c->getArgOperandNo(&arg)) ||
                      (containsPointer(arg->getType()) && !arg->getType()->isPointerTy());
             }) &&
             none_of(callee->args(), [](const Argument &a) { return a.getParamByValType(); });
    }
    return false;
  }

  // A debug record's value for the trace, or null when it has none yet.
  // LCSSA does not route debug uses, so a record can name a value from a
  // block not walked in this pass; the trace skips it.
  Term traceValue(const Value *v) {
    Type *ty = v->getType();
    if (!ty->isIntegerTy() && !printedFloat(ty) && !tracedPointer(ty))
      return {};
    if (isa<Instruction>(v) || isa<Argument>(v))
      return enc.bound(v);
    // A function called only directly has no object to point to.
    if (auto *g = dyn_cast<GlobalValue>(getUnderlyingObject(v)); g && !mem.globalIfAny(g))
      return {};
    return isa<Constant>(v) ? enc.value(v) : Term();
  }

  // The facts (encoder.h) that hold on every one of paths: what a join keeps.
  // From the path with the fewest facts, visiting only what it has apart
  // from each other path: a loop's back edge carries every fact its
  // iteration learned, which the join drops.
  template <typename Paths> static encode::Encoder::Facts common(const Paths &paths) {
    using encode::Encoder;
    const auto *least = &paths[0];
    for (const auto &p : paths)
      if (p.facts.size() < least->facts.size())
        least = &p;
    Encoder::Facts f = least->facts;
    for (const auto &p : paths) {
      if (&p == least)
        continue;
      Encoder::Facts was = f; // keeps the nodes diff walks while f changes
      Encoder::Facts::diffLeft(was, p.facts, [&](auto k, const Encoder::Fact *a, const Encoder::Fact *b) {
        if (std::optional<Encoder::Fact> both = b ? Encoder::join(*a, *b) : std::nullopt)
          f.set(k, *both);
        else
          f.eraseObject(k.first);
      });
    }
    return f;
  }

  // Takes the edge from pred to succ, on which edge holds when it is given.
  void arrive(Frame &frame, BasicBlock *pred, BasicBlock *succ, Term guard,
              const memory::State &st, Term edge = {}) {
    if (t.isFalse(guard)) // an edge folded away is not walked
      return;
    // A unique live successor must match the private replay route.
    if (auto *path = opts.inputProbe ? opts.inputProbe->route() : nullptr; path &&
        isa<CondBrInst, SwitchInst>(pred->getTerminator())) {
      if (path->nextEdge == path->edges.size() ||
          path->edges[path->nextEdge] != std::pair{pred->getTerminator(), succ}) {
        util::info() << "Candidate input replay diverged at "
                     << ir::location(*pred->getTerminator()).display() << "\n";
        throw Unsupported("input replay left its proposed edge");
      }
      ++path->nextEdge;
    }
    // Where every path from succ ends the program, the end inspects memory
    // there (leaks) and nothing comes after, so succ is walked on arrival,
    // against the arriving path's own state and values, its phis taking
    // this edge's; so are its successors, which end the program too. This
    // is the merge block() would do, one arrival at a time. Merged, every
    // iteration's allocation failure added a state, which grew with the
    // bound (#880), and by the time the block came up the frame's values
    // were the last iteration's, not the ones the leak check needs as roots.
    if (!iterating && !summary && endsOnArrival(*succ)) {
      encode::Encoder::Facts facts = enc.facts;
      if (edge)
        enc.learn(edge, enc.facts);
      SmallVector<Term, 2> values, defined;
      for (PHINode &phi : succ->phis()) {
        Value *incoming = phi.getIncomingValueForBlock(pred);
        values.push_back(enc.value(incoming));
        if (threads && trace.thread)
          defined.push_back(threadResultDefined(incoming));
      }
      for (auto [phi, v] : zip(succ->phis(), values))
        enc.bind(&phi, v);
      for (auto [phi, d] : zip(succ->phis(), defined))
        recordPhiDefined(phi, d);
      memory::State at = st;
      walkInstructions(frame, succ->begin(), guard, at);
      enc.facts = std::move(facts);
      return;
    }
    Arrival a{guard, {}, st, enc.facts};
    if (edge)
      enc.learn(edge, a.facts);
    std::swap(enc.facts, a.facts); // the phis take their values on the edge
    for (PHINode &phi : succ->phis()) {
      Value *incoming = phi.getIncomingValueForBlock(pred);
      a.phiValues.push_back(enc.value(incoming));
      if (threads && trace.thread)
        a.phiDefined.push_back(threadResultDefined(incoming));
    }
    std::swap(enc.facts, a.facts);
    frame.arrivals[succ].push_back(std::move(a));
  }

  // Case labels do not change when a switch is revisited. Keep targets
  // in first-edge order and sort only the labels within each target.
  struct SwitchRun {
    BasicBlock *dest;
    ConstantInt *lo, *hi;
  };
  struct SwitchPlan {
    SmallVector<SwitchRun, 2> runs;
    ConstantInt *lo = nullptr, *hi = nullptr;
  };
  DenseMap<const SwitchInst *, SwitchPlan> switches;

  const SwitchPlan &switchPlan(SwitchInst &sw) {
    auto [it, fresh] = switches.try_emplace(&sw);
    SwitchPlan &plan = it->second;
    if (!fresh)
      return plan;
    SmallMapVector<BasicBlock *, SmallVector<ConstantInt *, 2>, 4> labels;
    for (auto c : sw.cases())
      labels[c.getCaseSuccessor()].push_back(c.getCaseValue());
    auto less = [](ConstantInt *a, ConstantInt *b) { return a->getValue().ult(b->getValue()); };
    for (auto &[dest, values] : labels) {
      llvm::sort(values, less);
      if (!plan.lo || less(values.front(), plan.lo))
        plan.lo = values.front();
      if (!plan.hi || less(plan.hi, values.back()))
        plan.hi = values.back();
      for (ConstantInt *v : values) {
        // i1 is encoded as a Boolean and keeps individual equalities.
        if (!plan.runs.empty() && plan.runs.back().dest == dest && v->getBitWidth() > 1 &&
            v->getValue() - plan.runs.back().hi->getValue() == 1)
          plan.runs.back().hi = v;
        else
          plan.runs.push_back({dest, v, v});
      }
    }
    return plan;
  }

  void terminator(Frame &frame, Instruction &term, Term guard, const memory::State &st) {
    BasicBlock *bb = term.getParent();
    if (auto *br = dyn_cast<UncondBrInst>(&term)) {
      if (opts.witness && cleansLeaks() && stack.size() == 1 && !opts.induction)
        if (auto *ret = dyn_cast<ReturnInst>(br->getSuccessor()->getTerminator()))
          trace.returnEdges[internLoc(*ret)].push_back({guard, ir::location(term)});
      arrive(frame, bb, br->getSuccessor(), guard, st);
    } else if (auto *br = dyn_cast<CondBrInst>(&term)) {
      if (br->getSuccessor(0) == br->getSuccessor(1)) {
        arrive(frame, bb, br->getSuccessor(0), guard, st);
        return;
      }
      Term c = enc.value(br->getCondition());
      bool symbolic = !t.isLiteral(c);
      if (auto *cmp = dyn_cast<CmpInst>(br->getCondition()))
        if (cmp->getOperand(0)->getType()->isIntegerTy())
          for (Value *operand : cmp->operands()) {
            Term raw = enc.bound(operand);
            if (!raw) raw = enc.value(operand);
            symbolic |= !t.isLiteral(raw);
          }
      if (symbolic)
        for (Loop *l = info(*bb->getParent()).li.getLoopFor(bb); l; l = l->getParentLoop())
          if (!l->contains(br->getSuccessor(0)) || !l->contains(br->getSuccessor(1))) {
            frame.unrolled[l].symbolicExit = true;
            // Taking a symbolic control test can teach facts that settle
            // later visits. Keep its original scheduling constraint.
            if (bb == l->getHeader() || l->isLoopLatch(bb))
              frame.unrolled[l].symbolicControl = true;
          }
      Term taken[2] = {t.land(guard, c), t.land(guard, t.lnot(c))};
      // A direct nondeterministic exit supplies a real path through
      // every assumed outer visit. A property failure on that subset
      // refutes the ordinary step. Never use this walk to prove safety.
      if (opts.partialInner && assumingIteration && opts.abstractInner.empty()) {
        auto *cmp = dyn_cast<ICmpInst>(br->getCondition());
        auto *call = cmp && cmp->isEquality() ? dyn_cast<CallInst>(cmp->getOperand(0)) : nullptr;
        Function *f = call ? ir::calledFunction(*call) : nullptr;
        if (f && f->isDeclaration() && f->getName().starts_with("__VERIFIER_nondet_") &&
            call->getParent() == bb && isa<ConstantInt>(cmp->getOperand(1))) {
          Loop *l = info(*bb->getParent()).li.getLoopFor(bb);
          if (l && innerInvocation(l) && l->getHeader() == bb &&
              l->contains(br->getSuccessor(0)) != l->contains(br->getSuccessor(1))) {
            *opts.partialInner = true;
            taken[l->contains(br->getSuccessor(0)) ? 0 : 1] = t.boolean(false);
          }
        }
      }
      // A periodic summary has no inputs in the body. Preserve the concrete
      // prefix and target without claiming this visit took the first branch.
      if (!opts.induction && opts.witness && !t.constant(c) && !(summary && summary->periodic))
        if (const CachedBranchSite *site = cachedBranchSite(*br))
          for (unsigned i = 0; i < 2; ++i)
            if (site->takenTextId[i] && !t.isFalse(taken[i]))
              trace.add(Step::Branch, taken[i], site->locId, *site->takenTextId[i]);
      // Under --multi-property a path goes on past a failed sanitizer check,
      // as past a failed assertion, with the value the instruction computes.
      // A branch between two failing checks (a signed shl's) keeps its edges.
      Term edge[2] = {c, t.lnot(c)};
      bool fails[2] = {opts.multiProperty && failsCheck(*br->getSuccessor(0)),
                       opts.multiProperty && failsCheck(*br->getSuccessor(1))};
      if (fails[0] != fails[1])
        for (unsigned i = 0; i < 2; ++i)
          if (fails[i]) {
            taken[1 - i] = guard;
            edge[1 - i] = Term();
          }
      // Fixing integer inputs need not fix e.g. the address layout.
      // When both edges remain possible the walk is no longer a single
      // route. Keep checking the inputs and let the solver validate it.
      if (opts.inputProbe && !t.isFalse(taken[0]) && !t.isFalse(taken[1]))
        if (auto *path = opts.inputProbe->route())
          path->edges = {};
      arrive(frame, bb, br->getSuccessor(0), taken[0], st, edge[0]);
      arrive(frame, bb, br->getSuccessor(1), taken[1], st, edge[1]);
    } else if (auto *sw = dyn_cast<SwitchInst>(&term)) {
      Term cond = enc.assuming(enc.value(sw->getCondition()));
      if (const APInt *v = t.constant(cond)) {
        auto *ci = ConstantInt::get(sw->getContext(), *v);
        arrive(frame, bb, sw->findCaseValue(ci)->getCaseSuccessor(), guard, st);
        return;
      }
      if (!t.isLiteral(cond))
        for (Loop *l = info(*bb->getParent()).li.getLoopFor(bb); l; l = l->getParentLoop())
          if (llvm::any_of(successors(bb), [&](BasicBlock *succ) { return !l->contains(succ); })) {
            frame.unrolled[l].symbolicExit = true;
            if (bb == l->getHeader() || l->isLoopLatch(bb))
              frame.unrolled[l].symbolicControl = true;
          }
      const auto &plan = switchPlan(*sw);
      auto matches = [&](ConstantInt *lo, ConstantInt *hi) {
        if (lo == hi)
          return enc.assuming(t.eq(cond, enc.value(lo)));
        // Unsigned modular displacement is in range exactly on [lo, hi].
        return enc.assuming(t.ule(t.sub(cond, t.bv(lo->getValue())),
                                  t.bv(hi->getValue() - lo->getValue())));
      };
      bool dense = cond.isBV() && plan.lo &&
                   plan.hi->getValue() - plan.lo->getValue() == sw->getNumCases() - 1;
      Term anyCase = t.boolean(false);
      MapVector<BasicBlock *, Term> taken;
      for (const auto &run : plan.runs) {
        Term hit = matches(run.lo, run.hi);
        if (t.isTrue(hit)) {
          arrive(frame, bb, run.dest, guard, st);
          return;
        }
        if (t.isFalse(hit))
          continue;
        if (!dense)
          anyCase = t.lor(anyCase, hit);
        Term &to = taken[run.dest];
        to = to ? t.lor(to, hit) : hit;
      }
      if (dense)
        anyCase = matches(plan.lo, plan.hi);
      Term fallback = enc.assuming(t.lnot(anyCase));
      Term &d = taken[sw->getDefaultDest()];
      d = d ? t.lor(d, fallback) : fallback;
      if (auto *path = opts.inputProbe ? opts.inputProbe->route() : nullptr; path &&
          llvm::count_if(taken, [&](const auto &arm) {
            return !t.isFalse(t.land(guard, arm.second));
          }) > 1)
        path->edges = {};
      for (auto &[succ, to] : taken)
        arrive(frame, bb, succ, t.land(guard, to), st, to);
    } else if (auto *ret = dyn_cast<ReturnInst>(&term)) {
      Value *v = ret->getReturnValue();
      if (threads && stack.size() > 1 && v && v->getType()->isPointerTy()) {
        Term escaped = t.boolean(false);
        for (Term local : frame.locals)
          escaped = t.lor(escaped,
              t.eq(mem.object(enc.value(v)), mem.object(local)));
        claim(checks::Property::Unwinding, ir::location(*ret),
              "helper return must not escape automatic storage", "", 0,
              t.land(guard, escaped), {ret, nullptr});
        guard = t.land(guard, t.lnot(escaped));
      }
      if (threads && stack.size() == 1 && !destroyingKeys) {
        if (!trace.thread) processExit(guard, st);
        else if (v) undefinedThreadResult = t.lor(undefinedThreadResult,
            t.land(guard, t.lnot(threadResultDefined(v))));
      }
      memory::State returned = st;
      // An automatic object ends with its invocation even when the IR has
      // no lifetime markers. Keep object identities, since recursive calls
      // and renewed loop locals rebind the same alloca instruction.
      for (Term p : frame.locals) {
        if (threads) endStack(p, guard);
        mem.setLive(returned, p, false);
      }
      frame.returns.push_back({guard, v ? enc.value(v) : Term(), v ? shadows.lookup(v) : Shadow(),
                               std::move(returned), enc.facts});
      if (stack.size() == 1 || tracksLeaks())
        leaks(frame, term, guard, st);
    } else if (isa<UnreachableInst>(term)) {
      // Clang ends a block with unreachable after a call that never returns:
      // the path ends there. Anywhere else it is __builtin_unreachable,
      // which ESBMC checks by default.
      auto *prev = dyn_cast_or_null<CallBase>(term.getPrevNode());
      if ((!prev || !prev->doesNotReturn()) && opts.assertions && counts(false))
        assertion(term, guard, "__builtin_unreachable", "");
    } else if (isa<InvokeInst>(term)) {
      throw Unsupported("exception unwinding (invoke) is not supported at " + ir::location(term).str() +
                        "; for Rust, compile with -C panic=abort");
    } else {
      throw Unsupported(std::string("terminator ") + term.getOpcodeName());
    }
  }

  struct RustCallInfo {
    enum class Kind : uint8_t { Normal, Exit, Panic, LibraryPanic } kind = Kind::Normal;
    enum class PanicKind : uint8_t { Assertion, Overflow, Bounds } panic = PanicKind::Assertion;
  };

  RustCallInfo rustCallInfo(const Function *callee) {
    auto [it, inserted] = rustCalls.try_emplace(callee);
    if (!inserted)
      return it->second;
    std::string demangled = ir::rustSymbol(callee->getName());
    StringRef symbol(demangled);
    bool library = symbol.starts_with("core::") || symbol.starts_with("alloc::") ||
                   symbol.starts_with("std::");
    StringRef entry = symbol.split("::h").first.split("::<").first;
    bool exits = entry == "std::process::exit" || entry == "std::process::abort" ||
                 entry == "core::intrinsics::abort" ||
                 // Rust's default allocation error handler aborts (not
                 // entry: "::h" splits its name).
                 symbol.starts_with("alloc::alloc::handle_alloc_error");
    RustCallInfo info;
    if (exits) {
      info.kind = RustCallInfo::Kind::Exit;
    } else {
      bool explicitPanic = ir::rustPanic(symbol);
      bool overflow = symbol.contains("overflow");
      bool bounds = symbol.contains("bounds_check") ||
                    (symbol.contains("index") && symbol.contains("fail")) ||
                    symbol.contains("slice_error_fail");
      // A library function that does not return is a panic. One named as an
      // overflow or bounds failure stays that failure when the front end
      // links its body in; any other with a body is walked.
      if (explicitPanic || (library && (callee->isDeclaration() || overflow || bounds))) {
        info.kind = explicitPanic ? RustCallInfo::Kind::Panic : RustCallInfo::Kind::LibraryPanic;
        info.panic = overflow ? RustCallInfo::PanicKind::Overflow
                     : bounds ? RustCallInfo::PanicKind::Bounds
                              : RustCallInfo::PanicKind::Assertion;
      }
    }
    return it->second = info;
  }

  // Check the entire module, including workers we have yet to walk. Neither
  // the stream slot nor the FILE it points to may escape into user storage.
  static bool threadStandardOutput(CallBase &c, Value *stream = nullptr) {
    auto *load = dyn_cast_or_null<LoadInst>(stream);
    if (stream && !load) return false;
    auto *slot = load ? dyn_cast<GlobalVariable>(load->getPointerOperand())
                      : c.getModule()->getNamedGlobal("stdout");
    if (!stream && !slot) return true;
    if (!slot || !is_contained<StringRef>({"stdout", "stderr"}, slot->getName()) ||
        !slot->getValueType()->isPointerTy())
      return false;
    if (slot->hasInitializer()) {
      auto *file = dyn_cast<GlobalVariable>(slot->getInitializer());
      if (!file || !file->isDeclaration() || !file->hasOneUse() ||
          file->getName() != ("__vereda_" + slot->getName()).str())
        return false;
    }
    for (User *user : slot->users()) {
      auto *read = dyn_cast<LoadInst>(user);
      if (!read || !read->getType()->isPointerTy())
        return false;
      for (Use &use : read->uses()) {
        // This includes the sanitizer's nonnull argument check.
        if (isa<ICmpInst>(use.getUser()))
          continue;
        auto *call = dyn_cast<CallBase>(use.getUser());
        auto *fn = call ? call->getCalledFunction() : nullptr;
        if (!fn || !call->isArgOperand(&use)) return false;
        unsigned arg = call->getArgOperandNo(&use);
        if (fn->getName() == "fputs" && arg == 1 && fn->getMetadata("vereda.linked.model"))
          continue;
        if (fn->getName() == "fflush" && arg == 0 &&
            fn->getMetadata("vereda.linked.model"))
          continue;
        if (!fn->isDeclaration()) return false;
        if (!(fn->getName() == "fwrite" && arg == 3) &&
            !(fn->getName() == "fprintf" && arg == 0) &&
            !(fn->getName() == "fflush" && arg == 0) &&
            !(fn->getName() == "fputc" && arg == 1) &&
            !(fn->getName() == "__vereda_check_nonnull" && arg == 0))
          return false;
      }
    }
    return true;
  }

  // Opened FILE objects can be abstracted like standard streams only while
  // their representation cannot be observed by the program. Follow pointer
  // copies and storage in nonescaping slots, checking both provenance and uses.
  // Memory streams are excluded: their output changes user-visible buffers.
  static bool threadOpenedOutput(Value *stream) {
    SmallPtrSet<Value *, 32> pointers, slots;
    SmallVector<Value *, 16> pending{stream};
    bool opened = false;
    while (!pending.empty()) {
      Value *value = pending.pop_back_val();
      if (!pointers.insert(value).second) continue;
      if (isa<ConstantPointerNull>(value)) continue;
      if (auto *call = dyn_cast<CallBase>(value)) {
        auto *fn = call->getCalledFunction();
        if (!fn || !fn->getMetadata("vereda.linked.model") ||
            !is_contained<StringRef>({"fopen", "fopen64", "fdopen", "tmpfile",
                                     "tmpfile64", "popen"}, fn->getName()))
          return false;
        opened = true;
      } else if (auto *load = dyn_cast<LoadInst>(value)) {
        Value *slot = load->getPointerOperand();
        if (!(isa<AllocaInst>(slot) || isa<GlobalVariable>(slot))) return false;
        if (slots.insert(slot).second) {
          if (auto *global = dyn_cast<GlobalVariable>(slot)) {
            // Linkage does not expose an address in the linked whole program.
            // The use scan below must still prove that this defined slot cannot escape.
            if (!global->hasInitializer() || global->isExternallyInitialized()) return false;
            pending.push_back(global->getInitializer());
          }
          for (User *user : slot->users()) {
            if (auto *read = dyn_cast<LoadInst>(user)) {
              if (read->getPointerOperand() != slot || !read->getType()->isPointerTy()) return false;
              pending.push_back(read);
            } else if (auto *store = dyn_cast<StoreInst>(user)) {
              if (store->getPointerOperand() != slot) return false;
              pending.push_back(store->getValueOperand());
            } else return false;
          }
        }
      } else if (auto *phi = dyn_cast<PHINode>(value)) {
        for (Value *incoming : phi->incoming_values()) pending.push_back(incoming);
      } else if (auto *select = dyn_cast<SelectInst>(value)) {
        pending.push_back(select->getTrueValue());
        pending.push_back(select->getFalseValue());
      } else return false;
      for (Use &use : value->uses()) {
        User *user = use.getUser();
        if (isa<ICmpInst>(user)) continue;
        if (isa<PHINode>(user) || isa<SelectInst>(user)) {
          pending.push_back(cast<Value>(user));
          continue;
        }
        if (auto *store = dyn_cast<StoreInst>(user)) {
          if (store->getValueOperand() != value) return false;
          Value *slot = store->getPointerOperand();
          // Visit a load to validate every use and definition of the slot.
          bool read = false;
          for (User *u : slot->users())
            if (auto *load = dyn_cast<LoadInst>(u)) {
              pending.push_back(load); read = true;
            }
          if (!read) return false;
          continue;
        }
        auto *call = dyn_cast<CallBase>(user);
        auto *fn = call ? call->getCalledFunction() : nullptr;
        if (!fn || !call->isArgOperand(&use)) return false;
        unsigned arg = call->getArgOperandNo(&use);
        StringRef name = fn->getName();
        if (!((name == "fprintf" && arg == 0 && fn->isDeclaration()) ||
              (name == "fwrite" && arg == 3 && fn->isDeclaration()) ||
              (name == "fputc" && arg == 1 && fn->isDeclaration()) ||
              (name == "fputs" && arg == 1 && fn->getMetadata("vereda.linked.model")) ||
              (is_contained<StringRef>({"fflush", "fclose", "pclose"}, name) && arg == 0 &&
               fn->getMetadata("vereda.linked.model")) ||
              (name == "__vereda_check_nonnull" && arg == 0))) return false;
      }
    }
    return opened;
  }

  // A null fflush can affect every output stream. Its hidden-state summary
  // needs the same absence of FILE observers as an explicit stream does.
  static bool threadFlushAllStreams(CallBase &c) {
    for (StringRef name : {"stdout", "stderr"})
      if (auto *slot = c.getModule()->getNamedGlobal(name))
        for (User *user : slot->users()) {
          auto *load = dyn_cast<LoadInst>(user);
          if (!load || !threadStandardOutput(c, load)) return false;
        }
    for (Function &fn : *c.getModule())
      for (Instruction &inst : instructions(fn))
        if (auto *call = dyn_cast<CallBase>(&inst)) {
          auto *callee = call->getCalledFunction();
          if (!callee || !callee->getMetadata("vereda.linked.model")) continue;
          StringRef name = callee->getName();
          if (is_contained<StringRef>({"fmemopen", "open_memstream", "open_wmemstream"}, name))
            return false;
          if (is_contained<StringRef>({"fopen", "fopen64", "fdopen", "tmpfile",
                                      "tmpfile64", "popen"}, name) &&
              !threadOpenedOutput(call)) return false;
        }
    return true;
  }

  bool threadOutputStream(CallBase &c, Value *stream, Term guard, memory::State &st,
                          bool nullable = false) {
    // fflush(NULL) flushes all streams without accessing a FILE object.
    if (nullable && !threadFlushAllStreams(c)) return false;
    if (nullable && isa_and_nonnull<ConstantPointerNull>(stream)) return true;
    if (threadStandardOutput(c, stream)) return true;
    if (!stream || !threadOpenedOutput(stream)) return false;
    // The hidden, internally locked FILE state has no program observers.
    // Validate the supplied handle as for an ordinary explicit stream access.
    Term p = enc.value(stream);
    if (nullable) guard = t.land(guard, t.lnot(mem.equal(p, mem.null())));
    if (!privateAddress(p))
      threadAccessCheck(c, p, 1, false, guard);
    else
      accessChecks(c, guard, p, Type::getInt8Ty(c.getContext()), st);
    return true;
  }

  void threadBufferReads(CallBase &c, Value *buffer, uint64_t bytes, Term guard,
                         memory::State &st) {
    if (!bytes) return;
    Term p = enc.value(buffer);
    if (mutexStorage(buffer, p))
      throw Unsupported("raw mutex storage access");
    if (privateAddress(p)) {
      accessChecks(c, guard, p, ArrayType::get(Type::getInt8Ty(c.getContext()), bytes), st);
      return;
    }
    for (uint64_t i = 0; i < bytes; ++i)
      threadAccess(c, mem.advance(p, t.bv(i, mem.pointerBits())),
                   Type::getInt8Ty(c.getContext()), {}, false, guard, st);
  }

  // Byte i is read only if it is within the requested length and, for
  // strings, all preceding SC reads returned nonzero. Include the first
  // byte beyond a known object so an overrun reaches the usual checks.
  void threadVariableOutput(CallBase &c, Value *buffer, Term length, bool string,
                            Term guard, memory::State &st) {
    Term p = enc.value(buffer);
    if (mutexStorage(buffer, p))
      throw Unsupported("raw mutex storage access");
    unsigned bits = mem.pointerBits();
    Type *byte = Type::getInt8Ty(c.getContext());
    auto *size = t.constant(mem.size(mem.object(p)));
    auto *off = t.constant(mem.offset(p));
    uint64_t bound = MaxSymbolicStringRead;
    bool checkedEnd = false;
    if (size && off) {
      uint64_t room = off->ugt(*size) ? 0 : (*size - *off).getLimitedValue();
      checkedEnd = room <= MaxStringRead;
      bound = checkedEnd ? room + 1 : MaxStringRead;
    }
    bool local = privateAddress(p);
    for (uint64_t i = 0; i < bound; ++i) {
      Term active = t.land(guard, t.ult(t.bv(i, bits), length));
      if (t.isFalse(active)) return;
      Term at = mem.advance(p, t.bv(i, bits)), value;
      if (local) {
        accessChecks(c, active, at, byte, st);
        if (string) value = mem.load(st, at, byte);
      } else {
        value = threadAccess(c, at, byte, {}, false, active, st);
      }
      if (string)
        guard = t.land(active, t.lnot(t.eq(value, t.bv(0, 8))));
    }
    // If a shared length or terminator is unresolved until SC linking,
    // require the completed graph to prove that the prefix was enough.
    if (!checkedEnd)
      synchronizationInvalid.push_back(t.land(guard, t.ugt(length, t.bv(bound, bits))));
  }

  bool threadPrint(CallBase &c, unsigned formatIndex, Term guard, memory::State &st) {
    StringRef format;
    if (!getConstantStringInfo(c.getArgOperand(formatIndex), format)) return false;
    SmallVector<PrintString, 4> strings;
    auto fields = formatArguments(format, false, &strings);
    if (!fields || *fields >= c.arg_size() - formatIndex) return false;
    for (unsigned i = formatIndex + 1; i < c.arg_size(); ++i) {
      Type *ty = c.getArgOperand(i)->getType();
      bool string = any_of(strings, [&](const auto &field) {
        return field.argument == i - formatIndex;
      });
      if (string ? !ty->isPointerTy() : !(ty->isIntegerTy() || ty->isFloatingPointTy()))
        return false;
    }
    for (auto field : strings)
      if (field.precisionArgument &&
          !c.getArgOperand(formatIndex + field.precisionArgument)->getType()->isIntegerTy(32))
        return false;
    threadBufferReads(c, c.getArgOperand(formatIndex), format.size() + 1, guard, st);
    for (auto field : strings) {
      Term limit = t.bv(field.limit, mem.pointerBits());
      if (field.precisionArgument) {
        Term precision = enc.value(c.getArgOperand(formatIndex + field.precisionArgument));
        // A negative precision means no limit.
        limit = enc.resize(precision, mem.pointerBits(), true);
      }
      threadVariableOutput(c, c.getArgOperand(formatIndex + field.argument), limit, true, guard, st);
    }
    return true;
  }

  void threadScanStore(CallBase &c, Value *arg, Term value, Term assigned, memory::State &st) {
    Term p = enc.value(arg);
    if (mutexStorage(arg, p))
      throw Unsupported("raw mutex storage access");
    Type *ty = IntegerType::get(c.getContext(), value.width());
    memory::State written = st;
    if (privateAddress(p)) {
      storeChecks(c, assigned, p, value.width() / 8, st);
      mem.store(written, p, value, ty);
    } else {
      // A shared prefix write can also update the local forwarding shadow.
      // A failed conversion must preserve both that shadow and the ledger.
      threadAccess(c, p, ty, value, true, assigned, written);
    }
    st = mem.ite(assigned, written, st);
  }

  // A field width counts the optional sign and any base prefix. For %i a
  // hexadecimal spelling can fit more than decimal even after its prefix.
  // The leading zero for octal and the C23 binary prefix cannot improve it.
  Term scanIntegerFits(const Conversion &cv, Term value) {
    if (!cv.width) return t.boolean(true);
    auto largest = [](uint64_t digits, unsigned base) {
      uint64_t v = 0;
      while (digits--) {
        if (v >= UINT64_MAX / base) return UINT64_MAX;
        v = v * base + base - 1;
      }
      return v;
    };
    auto magnitude = [&](uint64_t width) {
      unsigned base = cv.conv == 'o' ? 8 : cv.conv == 'x' || cv.conv == 'X' ? 16 : 10;
      uint64_t limit = largest(width, base);
      if (cv.conv == 'i' && width > 2)
        limit = std::max(limit, largest(width - 2, 16));
      return limit;
    };
    unsigned bits = value.width();
    // Bound the spelling, not the signed result. A positive magnitude
    // can set the sign bit after conversion (128 with %3hhd). Once all
    // bit patterns are possible, match sequential scanf's havoc.
    uint64_t high = magnitude(cv.width);
    if (high >= (UINT64_MAX >> (64 - bits))) return t.boolean(true);
    uint64_t low = magnitude(cv.width - 1);
    Term fits = t.ule(value, t.bv(high, bits));
    return low ? t.lor(fits, t.uge(value, t.bv(-low, bits))) : fits;
  }

  bool threadDecimalScan(CallBase &c, StringRef name, Term guard, memory::State &st) {
    Value *source = c.getArgOperand(0);
    StringRef literal;
    if (getConstantStringInfo(source, literal) && literal.size() < MaxStringRead) {
      threadBufferReads(c, c.getArgOperand(1), 3, guard, st);
      threadBufferReads(c, source, literal.size() + 1, guard, st);
      return scanString(c, "%d", name, guard, st).has_value();
    }
    auto *load = dyn_cast<LoadInst>(source);
    if (!scanArgv || !load || c.getFunction() != threadMain || trace.thread) return false;
    int64_t offset = 0;
    unsigned bytes = mem.pointerBits() / 8;
    if (GetPointerBaseWithConstantOffset(load->getPointerOperand(), offset, c.getDataLayout()) != scanArgv ||
        offset < 0 || offset % bytes || offset / bytes > MaxArgs)
      return false;
    unsigned index = offset / bytes;
    if (!threadProves(guard, t.slt(t.bv(index, scanArgc.width()), scanArgc)))
      return false;
    threadBufferReads(c, c.getArgOperand(1), 3, guard, st);
    // Empty, unmatched and decimal strings realize EOF, zero and one
    // assignment respectively. Every int has a spelling within MaxArgBytes.
    // Repeated scans of the same immutable argument agree.
    auto &[result, value] = argumentScans[index];
    if (!result) {
      result = enc.fresh(c.getType(), "sscanf_result");
      value = enc.fresh(c.getType(), "sscanf_decimal");
      t.addConstraint(t.land(t.sge(result, t.bv(-1, 32)), t.sle(result, t.bv(1, 32))));
    }
    enc.bind(&c, result);
    threadScanStore(c, c.getArgOperand(2), value, t.land(guard, t.eq(result, t.bv(1, 32))), st);
    return true;
  }

  // Returns the path condition after the call: unchanged, strengthened by an
  // assume, or false when the callee does not return.
  Term call(Frame &frame, CallBase &c, Term guard, memory::State &st) {
    shadows.erase(&c);
    // Inline asm that ir did not turn into IR, and did not mark as one that
    // may call or jump into the program. As GCC's contract for asm has it,
    // it writes its outputs and no other memory, unless it clobbers
    // "memory". Its register outputs get nondet values. The object an
    // indirect output points into becomes unknown, as one a bodyless call
    // is given a pointer to. With a "memory" clobber the asm is such a call
    // given its pointer operands: the objects they point into become
    // unknown, and so do the globals the program declares without defining,
    // memory outside the program and what pointers stored in any of them
    // reach. Also include each global its text names and every exposed data
    // object, whose address the asm may read as an integer. Under memory-safety
    // checking such an asm stays refused. Making an object unknown does not
    // check that the write, whose address and size the asm's text alone
    // gives, is inside a live object.
    if (c.isInlineAsm()) {
      if (mutexOnly)
        throw Unsupported("inline assembly with synchronization ledger");
      auto memory = ir::asmMemory(c);
      if (!memory || c.getMetadata("vereda.asm.undeclared.write"))
        throw Unsupported("inline asm that may write memory at " + ir::location(c).display());
      SmallVector<Term, 8> written;
      for (Value *output : memory->outputs)
        written.push_back(enc.value(output));
      // Indirect inputs also access memory and need a threaded event.
      if (threads && (memory->clobber || memory->indirect))
        throw Unsupported("inline assembly in threaded program");
      if (memory->mayWrite()) {
        if (accessChecked())
          throw Unsupported("inline asm that may write memory at " + ir::location(c).display());
        if (memory->clobber) {
          written.clear();
          for (Value *a : c.args())
            if (a->getType()->isPointerTy())
              written.push_back(enc.value(a));
          // A clobber can read an address from integer bytes anywhere
          // in its input graph, including external memory. Pointer edges
          // omit those bytes. Even a narrow register can hold a low
          // address, so neither operand type nor width limits exposure.
          if (opts.induction && mem.hasHistory()) {
            // A single historical tag represents multiple earlier objects.
            claim(checks::Property::Unwinding, ir::location(c),
                  "historical allocation reachable by inline asm", "", 0, guard, {&c, &historyCheck});
            return t.boolean(false);
          }
          mem.appendExposedObjects(written);
          for (auto *g : ir::asmMutableGlobals(c))
            written.push_back(enc.value(g));
          for (GlobalVariable *g : externs)
            written.push_back(enc.value(g));
          written.push_back(mem.outside());
          localeUnknown = true;
        }
        mem.havocCall(st, written, {}, memory->clobber);
        if (memory->clobber && errnoObject)
          mem.havoc(st, enc.value(errnoObject));
      }
      if (!c.getType()->isVoidTy())
        enc.bind(&c, enc.fresh(c.getType(), "asm@" + ir::location(c).str(), true));
      return guard;
    }
    Function *callee = ir::calledFunction(c);
    if (!callee)
      throw Unsupported("indirect call at " + ir::location(c).display());
    StringRef name = ir::libraryName(*callee);
    // The formatter can merge several strings before parsing a conversion.
    // Its fallback may then have a symbolic but impossible guard. Check it
    // before the callback refusal, which also sees this marker as external.
    if (callee->isDeclaration() && name == "__vereda_format_unsupported") {
      // In an inductive step the parser can start with arbitrary storage.
      // Keep its cheap refusal so the driver can retry without retaining
      // a large speculative parser walk.
      if (!opts.induction && unreachable(guard))
        return t.boolean(false);
      throw Unsupported("unmodelled buffered formatting conversion");
    }
    if (opts.refuseCallbacks && !t.isFalse(guard) && analysis::mayCallBack(c))
      throw Unsupported("call to " + llvm::demangle(callee->getName().str()) + " at " +
                        ir::location(c).display() +
                        ", which may call a function whose address is taken");
    // ir converts supported argument and result types. An incomplete call
    // keeps its absent formals for enter() to bind to fresh values.
    if (!callee->isDeclaration() &&
        (c.getType() != callee->getReturnType() ||
         any_of(callee->args(), [&](const Argument &arg) {
           return arg.getArgNo() < c.arg_size() && !ir::calledArgument(c, arg);
         })))
      throw Unsupported("call to " + llvm::demangle(callee->getName().str()) +
                        " with a mismatched signature at " + ir::location(c).display());
    // A spelling alone does not give a program-defined function library
    // semantics. Keep this gate shared by threaded dispatch and its prefix.
    const bool library = ir::hasLibrarySemantics(*callee);
    auto tag = [&] { return name.str() + "@" + ir::location(c).str(); };

    auto cutThreadPrefix = [&](StringRef why) {
      if (opts.incomplete) *opts.incomplete = why.str();
      return t.boolean(false);
    };
    // Before spawn the ordinary sequential semantics is exact. Do not
    // invent results for unsupported pthread operations (notably TLS).
    if (opts.sequentialThreadPrefix && library && name.starts_with("sem_"))
      return cutThreadPrefix("execution beyond unsupported call " + name.str());
    if (opts.sequentialThreadPrefix && library && name.starts_with("pthread_")) {
      bool init = name == "pthread_mutex_init" || name == "pthread_cond_init";
      if (init && c.use_empty() && c.arg_size() == 2 &&
          c.getArgOperand(0)->getType()->isPointerTy() &&
          isa<ConstantPointerNull>(c.getArgOperand(1))) {
        MDNode *extent = c.getMetadata("vereda.pthread-init-size");
        auto *size = extent && extent->getNumOperands() == 1
            ? mdconst::dyn_extract<ConstantInt>(extent->getOperand(0)) : nullptr;
        if (!size) return cutThreadPrefix("unsupported pthread initialization storage");
        uint64_t bytes = size->getZExtValue();
        Term p = enc.value(c.getArgOperand(0));
        if (!t.isTrue(enc.assuming(mem.readable(st, p, bytes))))
          return cutThreadPrefix("pthread initialization needs live in-bounds storage");
        for (auto [global, into] : mem.readOnly(p))
          if (!t.isFalse(enc.assuming(into)))
            return cutThreadPrefix("pthread initialization needs writable disjoint storage");
        // Reinitializing overlapping storage is not a valid prefix step.
        for (auto [previous, size] : prefixOpaqueObjects) {
          if (t.isFalse(t.eq(mem.object(p), mem.object(previous)))) continue;
          const APInt *left = t.constant(mem.offset(p));
          const APInt *right = t.constant(mem.offset(previous));
          if (!left || !right) return cutThreadPrefix("pthread initialization needs writable disjoint storage");
          uint64_t l = left->getLimitedValue(), r = right->getLimitedValue();
          if (l <= r ? r - l < bytes : l - r < size)
            return cutThreadPrefix("pthread initialization needs writable disjoint storage");
        }
        // Initialization has no callback or effect on other user objects.
        // Its opaque bytes may not subsequently supply a prefix read.
        prefixOpaqueObjects.emplace_back(p, bytes);
        return guard;
      }
      return cutThreadPrefix("execution beyond unsupported call " + name.str());
    }

    if (opts.sequentialThreadPrefix && library && name.starts_with("__VERIFIER_atomic_"))
      return cutThreadPrefix("execution beyond verifier atomic marker or missing body");

    // Library summaries may read bytes without emitting LLVM loads.
    if (opts.sequentialThreadPrefix && library && !prefixOpaqueObjects.empty())
      for (Value *arg : c.args())
        if (!name.starts_with("__vereda_check_") && arg->getType()->isPointerTy() &&
            prefixOpaque(enc.value(arg)))
          return cutThreadPrefix("opaque pthread storage passed to " + name.str());

    if (library && name == "__vereda_unsupported_concurrency") {
      if (threads)
        throw Unsupported("excluded operation in threaded program at " + ir::location(c).display());
      return guard;
    }

    if (name == "__vereda_sync_barrier_block" && callee->isDeclaration()) {
      if (!c.arg_empty() || !c.getType()->isVoidTy())
        throw Unsupported("invalid single-thread barrier blocking marker");
      if (opts.property == Property::Termination) {
        static const char blockedBarrier = 0;
        claim(checks::Property::NonTermination, ir::location(c),
              "single thread blocked in pthread_barrier_wait", "", 0,
              guard, {&c, &blockedBarrier});
      }
      return guard;
    }
    if (library && name == "__vereda_threaded") {
      enc.bind(&c, t.bv(threads ? 1 : 0, 32));
      return guard;
    }
    if (mutexOnly)
      for (Value *arg : c.args())
        if (arg->getType()->isPointerTy())
          if (auto *g = dyn_cast<GlobalVariable>(getUnderlyingObject(arg));
              g && is_contained<StringRef>({"stdout", "stderr"}, g->getName()))
            standardStreamsIntact = false;
    if (mutexOnly && abstractSynchronization && callee->isDeclaration() &&
        is_contained<StringRef>({"__vereda_mutex_init", "pthread_mutex_init",
            "pthread_mutex_lock", "pthread_mutex_trylock", "pthread_mutex_unlock",
            "pthread_mutex_destroy", "pthread_mutexattr_init", "pthread_mutexattr_settype",
            "pthread_mutexattr_gettype", "pthread_mutexattr_destroy", "pthread_cond_init",
            "pthread_cond_signal", "pthread_cond_broadcast", "pthread_cond_destroy",
            "__vereda_sync_cond_check", "__vereda_sync_cond_resume"}, name)) {
      // This projection admits fixed, live global synchronization objects.
      // Other storage needs a lifetime/provenance invariant at the cut.
      bool fixed = false;
      StringRef family = name.starts_with("pthread_mutexattr_") ? "pthread_mutexattr_t"
                       : name.contains("cond") ? "pthread_cond_t" : "pthread_mutex_t";
      if (c.arg_size() && c.getArgOperand(0)->getType()->isPointerTy())
        for (const GlobalVariable &g : c.getModule()->globals())
          if (ir::globalMutex(g, family) && !g.isConstant() &&
              t.isTrue(mem.equal(enc.value(c.getArgOperand(0)), mem.global(&g))))
            fixed = true;
      if (!fixed || (opts.property != Property::UnreachCall && opts.property != Property::NoOverflow))
        throw Unsupported("synchronization induction needs a fixed global object and scalar property");
      // The arbitrary header forgets all synthetic state as well as bytes.
      // Independent results and no blocking overapproximate every mutex
      // owner/depth transition, including transitions through invalid states.
      if (c.arg_size() && c.getArgOperand(0)->getType()->isPointerTy())
        abstractSyncObjects.push_back(mem.object(enc.value(c.getArgOperand(0))));
      if (name == "pthread_mutexattr_gettype" && c.arg_size() == 2) {
        Term output = enc.value(c.getArgOperand(1));
        sequentialMutexAccess(output, 4, guard);
        auto *type = Type::getInt32Ty(c.getContext());
        accessChecks(c, guard, output, type, st);
        mem.store(st, output, enc.fresh(type, "abstract_mutex_type"), type);
      }
      if (!c.getType()->isVoidTy())
        enc.bind(&c, enc.fresh(c.getType(), "abstract_sync_result"));
      return guard;
    }
    if (!threads && callee->isDeclaration() && name == "pthread_self" && c.arg_empty() &&
        c.getType()->isIntegerTy(mem.pointerBits())) {
      // The one thread has one identity, which glibc's handles make nonzero.
      Term self = t.symbol("pthread_self", s.mkBVSort(mem.pointerBits()));
      t.addConstraint(t.lnot(t.eq(self, t.bv(0, mem.pointerBits()))));
      enc.bind(&c, self);
      return guard;
    }
    if ((threads || mutexOnly) && library && name == "__vereda_mutex_init")
      return mutexCall(c, "pthread_mutex_init", guard, st);
    if (mutexOnly && callee->isDeclaration() &&
        (name.starts_with("pthread_mutex_") || name.starts_with("pthread_mutexattr_")))
      return threadCall(c, name, guard, st);
    if (mutexOnly && library && (name.starts_with("__vereda_sync_cond_") ||
        is_contained<StringRef>({"pthread_cond_init", "pthread_cond_signal",
                                "pthread_cond_broadcast", "pthread_cond_destroy"}, name)))
      return otherSyncCall(c, name, guard, st);
    if (threads && library) {
      if (callee->isDeclaration() && name.starts_with("__vereda_unknown_target")) {
        // A shared function pointer gets its value only after SC reads
        // are linked. Reject the encoding if any prefix reaches this arm.
        synchronizationInvalid.push_back(guard);
        if (!c.getType()->isVoidTy())
          enc.bind(&c, enc.fresh(c.getType(), "unresolved"));
        return t.boolean(false);
      }
      if (callee->isDeclaration() && name == "sleep" && c.arg_size() == 1 &&
          c.getArgOperand(0)->getType()->isIntegerTy(32) && c.getType()->isIntegerTy(32)) {
        // With no signal delivery or wall clock, any delay is scheduling.
        enc.bind(&c, t.bv(0, 32));
        return guard;
      }
      if (callee->isDeclaration() && name == "fputc" && c.use_empty() &&
          c.arg_size() == 2 && c.getType()->isIntegerTy(32) &&
          c.getArgOperand(0)->getType()->isIntegerTy(32) &&
          threadOutputStream(c, c.getArgOperand(1), guard, st))
        return guard;
      if (callee->isDeclaration() && name == "fwrite" &&
          c.arg_size() == 4 && c.getType()->isIntegerTy(mem.pointerBits()) &&
          c.getArgOperand(0)->getType()->isPointerTy() &&
          c.getArgOperand(1)->getType() == c.getType() &&
          c.getArgOperand(2)->getType() == c.getType() &&
          threadOutputStream(c, c.getArgOperand(3), guard, st)) {
        Term size = enc.value(c.getArgOperand(1)), count = enc.value(c.getArgOperand(2));
        Term zero = t.bv(0, mem.pointerBits());
        Term empty = t.lor(t.eq(size, zero), t.eq(count, zero));
        // Saturate overflow so a wrapped product cannot suppress a read.
        Term length = t.ite(t.umulo(size, count), t.bv(-1, mem.pointerBits()), t.mul(size, count));
        if (auto *n = t.constant(length); n && n->ule(MaxStringRead))
          threadBufferReads(c, c.getArgOperand(0), n->getZExtValue(), guard, st);
        else
          threadVariableOutput(c, c.getArgOperand(0), length, false, guard, st);
        if (!c.use_empty()) {
          Term written = enc.fresh(c.getType(), "fwrite");
          threadRequire(guard, t.ule(written, count));
          enc.bind(&c, t.ite(empty, zero, written));
        }
        return guard;
      }
      if (callee->getMetadata("vereda.linked.model") && name == "fflush" &&
          c.arg_size() == 1 && c.getType()->isIntegerTy(32) &&
          threadOutputStream(c, c.getArgOperand(0), guard, st, true)) {
        Term result = enc.fresh(c.getType(), "fflush");
        threadRequire(guard, t.lor(t.eq(result, t.bv(0, 32)), t.eq(result, t.bv(-1, 32))));
        enc.bind(&c, result);
        return guard;
      }
      // LLVM folds simple printf and fprintf formats into these calls.
      if (callee->getMetadata("vereda.linked.model") &&
          ((name == "puts" && c.arg_size() == 1) || (name == "fputs" && c.arg_size() == 2)) &&
          c.getType()->isIntegerTy(32) && c.getArgOperand(0)->getType()->isPointerTy()) {
        if (!threadOutputStream(c, name == "puts" ? nullptr : c.getArgOperand(1), guard, st))
          throw Unsupported("nonstandard threaded output stream");
        threadVariableOutput(c, c.getArgOperand(0), t.bv(-1, mem.pointerBits()), true, guard, st);
        if (!c.use_empty()) {
          Term result = enc.fresh(c.getType(), "puts");
          threadRequire(guard, t.sge(result, t.bv(-1, 32)));
          enc.bind(&c, result);
        }
        return guard;
      }
      unsigned formatIndex = name == "fprintf" ? 1 : 0;
      if (callee->isDeclaration() && (name == "printf" || name == "fprintf") &&
          c.use_empty() && c.getType()->isIntegerTy(32) && c.arg_size() > formatIndex &&
          c.getArgOperand(formatIndex)->getType()->isPointerTy() &&
          threadOutputStream(c, formatIndex ? c.getArgOperand(0) : nullptr, guard, st) &&
          threadPrint(c, formatIndex, guard, st))
        return guard;
      if (decimalScan(c) && threadDecimalScan(c, name, guard, st))
        return guard;
      if (callee->isDeclaration() &&
          is_contained<StringRef>({"scanf", "__isoc99_scanf", "__isoc23_scanf"}, name) &&
          c.getType()->isIntegerTy(32) && c.getFunctionType()->getNumParams() == 1 &&
          c.arg_size() >= 2 && c.getArgOperand(0)->getType()->isPointerTy()) {
        StringRef format;
        if (getConstantStringInfo(c.getArgOperand(0), format) &&
            formatArguments(format, true).value_or(UINT_MAX) < c.arg_size() &&
            all_of(drop_begin(c.args()), [&](Value *arg) {
              return arg->getType()->isPointerTy() && !mutexStorage(arg, enc.value(arg));
            })) {
          bool complete;
          auto fields = conversions(format, &complete);
          if (complete && all_of(fields, [](const Conversion &cv) {
                return StringRef("diouxX").contains(cv.conv) &&
                       is_contained<StringRef>({"", "h", "hh", "l", "ll", "j", "z", "t", "q", "L"}, cv.length);
              })) {
            bool shared = any_of(drop_begin(c.args()), [&](Value *arg) {
              return !privateAddress(enc.value(arg));
            });
            return scan(c, format, name, "scanf", guard, st, shared);
          }
        }
      }
      if (ir::endsProcess(name)) {
        bool normal = name != "abort";
        processExit(guard, st, normal);
        if (normal && tracksLeaks() &&
            !t.isTrue(captureLeakRoots(frame, c, st, guard, nullptr)))
          throw Unsupported("unresolved thread exit roots");
        return t.boolean(false);
      }
      if (name == "__vereda_uninitialised" && c.arg_size() == 1 &&
          c.getArgOperand(0)->getType()->isPointerTy()) {
        Term p = enc.value(c.getArgOperand(0));
        if (privateAddress(p) && mutexStorage(c.getArgOperand(0), p) &&
            none_of(mutexObjects, [&](auto pair) { return mem.object(pair.first) == mem.object(p); }) &&
            none_of(syncObjects, [&](const auto &o) { return o.object == mem.object(p); }))
          return guard;
      }
      if (name.starts_with("__vereda_sync_") || name.starts_with("sem_") ||
          is_contained<StringRef>({"pthread_cond_init", "pthread_cond_signal", "pthread_cond_broadcast",
                                   "pthread_cond_destroy"}, name))
        return otherSyncCall(c, name, guard, st);
      bool syncModel = name == "pthread_mutex_init" && !callee->isDeclaration();
      syncModel |= is_contained<StringRef>({"pthread_once", "pthread_cond_wait",
          "pthread_cond_timedwait", "pthread_barrier_init", "pthread_barrier_wait",
          "pthread_barrier_destroy"}, name);
      if (name.starts_with("pthread_") && !syncModel)
        return threadCall(c, name, guard, st);
      if (name == "__VERIFIER_atomic_begin" || name == "__VERIFIER_atomic_end") {
        if (c.arg_size() != 0 || !c.getType()->isVoidTy())
          throw Unsupported("invalid verifier atomic marker signature");
        return atomicTransition(c, name == "__VERIFIER_atomic_begin", guard);
      }
      if (name == "free" && callee->isDeclaration()) {
        if (c.arg_size() != 1 || !c.getArgOperand(0)->getType()->isPointerTy() ||
            !c.getType()->isVoidTy())
          throw Unsupported("threaded free signature");
        // Reachability checks read the completed free ledger. Cleanup
        // still uses the walk's heap, which a threaded free leaves untouched.
        if (cleansLeaks())
          throw Unsupported("threaded free under a leak check");
        Term invalid = enc.fresh(Type::getInt1Ty(c.getContext()), "sc_invalid_free");
        threadFrees.push_back({enc.value(c.getArgOperand(0)), guard, trace.clock, invalid});
        trace.heapAliases = false;
        if (opts.property == Property::ValidMemSafety)
          assertion(c, t.land(guard, invalid), "dereference failure: invalid pointer freed", "",
                    &threadFrees, checks::Property::InvalidFree);
        else
          synchronizationInvalid.push_back(t.land(guard, invalid));
        return t.land(guard, t.lnot(invalid));
      }
      if ((name.starts_with("__VERIFIER_atomic_") && callee->isDeclaration()) ||
          name == "__VERIFIER_nondet_memory" ||
          is_contained<StringRef>({"realloc", "free", "alloca",
                                   "__vereda_excluded_process_operation"}, name))
        throw Unsupported("unsupported threaded call " + name.str());
      if (callee->isDeclaration() && !callee->isIntrinsic() &&
          !is_contained<StringRef>({"malloc", "calloc", "__vereda_library_held"}, name) &&
          !ir::isSanitizerReport(name) &&
          !(name.starts_with("__VERIFIER_nondet_") && c.arg_size() == 0) &&
          !name.starts_with("__vereda_check_") &&
          !ir::reportsError(name, c.arg_size()) &&
          !is_contained<StringRef>({"__VERIFIER_assert", "__VERIFIER_assume",
                                    "__vereda_uninitialised"}, name))
        throw Unsupported("unmodelled threaded call " + name.str());
      if (!callee->isDeclaration() && callee->getMetadata("vereda.linked.model") &&
          ir::threadByteModel(name)) {
        // Private ranges have no SC observers. Use the ordinary byte-array
        // transfer once both ranges are proved live and in bounds. A shared
        // constant source is also immutable, so it needs no read events.
        StringRef transfer = name;
        transfer.consume_front("__vereda_thread_");
        bool fill = transfer == "memset";
        bool copy = transfer == "memcpy" || transfer == "memmove";
        if ((fill || copy) && c.arg_size() == 3) {
          Term dst = enc.value(c.getArgOperand(0));
          auto len = single(enc.value(c.getArgOperand(2)), guard);
          bool source = fill;
          if (copy) {
            auto *global = dyn_cast<GlobalVariable>(c.getArgOperand(1)->stripPointerCasts());
            Term src = enc.value(c.getArgOperand(1));
            source = (privateAddress(src) ||
                      (global && global->isConstant() && global->hasInitializer() &&
                       !global->isExternallyInitialized())) &&
                     !mutexStorage(c.getArgOperand(1), src) && len &&
                     threadProves(guard, mem.readable(st, src, *len));
          }
          if (source && len && privateAddress(dst) &&
              !mutexStorage(c.getArgOperand(0), dst) &&
              threadProves(guard, mem.readable(st, dst, *len)) &&
              memoryFunction(c, transfer, guard, st)) {
            Term from = copy ? enc.value(c.getArgOperand(1)) : Term();
            if (*len && (copy || !t.isTrue(t.eq(enc.value(c.getArgOperand(1)), t.bv(0, 32)))))
              threadCopies.push_back({dst, from, *len});
            return guard;
          }
        }
        // Walk all remaining transfers byte by byte so shared accesses
        // keep their SC events, provenance and race checks.
        return enter(frame, c, *callee, guard, st);
      }
      if (callee->getMetadata("vereda.linked.model") && !callee->isIntrinsic() &&
          !name.starts_with("__VERIFIER_") && !name.starts_with("__vereda_check_") &&
          name != "reach_error" && name != "puts" && name != "strcpy" && !syncModel &&
          !ir::argumentMemoryModel(*callee))
        throw Unsupported("library model outside threaded memory domain: " + name.str());
      if (name.starts_with("llvm.mem") || name.starts_with("llvm.va"))
        throw Unsupported("aggregate memory in threaded program");
    }

    if (mutexOnly && abstractSynchronization && name.starts_with("llvm.mem"))
      throw Unsupported("bulk memory access after synchronization header havoc");
    if (mutexOnly && name.starts_with("llvm.mem"))
      for (Value *arg : c.args())
        if (arg->getType()->isPointerTy())
          for (auto [mutex, identity] : mutexObjects)
            if (!threadProves(guard, t.lnot(t.eq(mem.object(enc.value(arg)), mem.object(mutex)))))
              throw Unsupported("raw mutex storage access through memory intrinsic");
    if (mutexOnly && name.starts_with("llvm.mem"))
      for (Value *arg : c.args())
        if (arg->getType()->isPointerTy())
          for (const auto &object : syncObjects)
            if (!threadProves(guard, t.lnot(t.eq(mem.object(enc.value(arg)), object.object))))
              throw Unsupported("raw synchronization storage access through memory intrinsic");
    if (callee->isIntrinsic()) {
      // A constrained operation with dynamic rounding rounds as fesetround
      // last set (models/fenv.c), or to nearest where nothing calls it.
      if (auto *op = dyn_cast<ConstrainedFPIntrinsic>(&c);
          op && op->getRoundingMode() == RoundingMode::Dynamic) {
        const GlobalVariable *g = c.getModule()->getNamedGlobal("__vereda_rounding");
        enc.setRounding(g ? mem.load(st, mem.global(g), g->getValueType()) : Term());
      }
      if (name.starts_with("llvm.stacksave")) {
        Term saved = enc.fresh(c.getType(), "stacksave");
        enc.bind(&c, saved);
        frame.stackSaves[saved.id()] = frame.dynamicLocals.size();
        return guard;
      }
      // A pointer query takes every one of them as possibly ended.
      if (queriesPointers && name.starts_with("llvm.stackrestore"))
        for (const Term &p : frame.dynamicLocals)
          mem.setMayHaveEnded(p);
      if (name.starts_with("llvm.stackrestore") && accessChecked()) {
        // A variable-length array's life ends where its block does (C17
        // 6.2.4p7), which is where clang restores the stack pointer it
        // saved before allocating the array; an alloca made since goes with
        // it, as natively. One made on another path was never allocated on
        // this one, so ending it too changes nothing.
        Term pointer = enc.value(c.getArgOperand(0));
        auto saved = frame.stackSaves.find(pointer.id());
        if (saved == frame.stackSaves.end()) // a choice the path has decided
          saved = frame.stackSaves.find(enc.assuming(pointer).id());
        if (saved == frame.stackSaves.end())
          throw Unsupported("llvm.stackrestore of no single llvm.stacksave of its call");
        for (Term p : ArrayRef(frame.dynamicLocals).drop_front(saved->second)) {
          if (threads) endStack(p, guard);
          mem.setLive(st, p, false);
        }
        return guard;
      }
      if (enc.intrinsic(c) || memoryFunction(c, name, guard, st))
        return guard;
      if (name.starts_with("llvm.lifetime")) {
        auto *a = dyn_cast<AllocaInst>(c.getArgOperand(0));
        if (a && trackExitRoots) {
          Term p = enc.value(a);
          bool start = name.starts_with("llvm.lifetime.start");
          for (auto &[local, live] : frame.leakLocals)
            live = t.ite(t.land(guard, t.eq(mem.object(p), mem.object(local))),
                         t.boolean(start), live);
        }
        bool shared = a && sharedSites.contains(a);
        if (shared && name.starts_with("llvm.lifetime.end"))
          endStack(enc.value(a), guard);
        bool reusableStack = opts.induction && mem.reuseStack;
        bool captured = a && !threads && !mutexOnly && capturedStackLocal(*a);
        if (!shared && (!a || (!reusableStack && !captured && !endsLife(*a))))
          return guard;
        bool start = name.starts_with("llvm.lifetime.start");
        Term p = enc.value(a);
        std::vector<uint64_t> locals;
        // A local whose life may have ended starts the next one as a new
        // object (C17 6.2.4p6: each entry into its block makes one), so that
        // pointers into the old one stay expired.
        if (start && a->isStaticAlloca() && !t.isFalse(mem.expired(st, p, locals)) &&
            renews(cast<IntrinsicInst>(c), *a))
          newLocal(frame, *a, t.bv(a->getDataLayout().getTypeAllocSize(a->getAllocatedType()),
                            mem.pointerBits()),
                   guard, st);
        else
          mem.setLive(st, p, start);
        return guard;
      }
      if (name.starts_with("llvm.dbg") || name == "llvm.assume")
        return guard;
      if (name == "llvm.trap") // __builtin_trap: an abnormal end, not an error, as in ESBMC
        return t.boolean(false);
      switch (callee->getIntrinsicID()) {
      case Intrinsic::returnaddress: {
        auto *level = dyn_cast<ConstantInt>(c.getArgOperand(0));
        if (!level)
          throw Unsupported("llvm.returnaddress with a nonconstant depth");
        // LLVM permits zero when the address cannot be identified and calls
        // nonzero depths unreliable. Keep only level zero stable in this
        // activation; higher depths conservatively get a fresh value.
        auto fresh = [&] {
          return enc.fresh(IntegerType::get(c.getContext(), mem.pointerBits()), tag());
        };
        if (level->isZero() && !frame.returnAddress)
          frame.returnAddress = fresh();
        Term address = level->isZero() ? frame.returnAddress : fresh();
        // Code addresses exclude data objects without fixing a code layout
        // or assuming nonnullness or distinct addresses across activations.
        enc.bind(&c, mem.fromCodeAddress(address));
        return guard;
      }
      case Intrinsic::vastart: vaStart(c, st); return guard;
      case Intrinsic::vacopy: // a va_list holds no pointer into itself
        mem.copy(st, enc.value(c.getArgOperand(0)), enc.value(c.getArgOperand(1)),
                 isX86_64(c) ? 24 : 4);
        return guard;
      case Intrinsic::vaend:
      case Intrinsic::experimental_noalias_scope_decl: // names a scope for !noalias metadata
      case Intrinsic::prefetch: return guard;
      default: break;
      }
      if (name == "llvm.ubsantrap") { // a clang sanitizer check failed
        auto *code = cast<ConstantInt>(c.getArgOperand(0));
        std::string comment = ir::checkComment(c, ir::sanitizerCheck(code->getZExtValue()));
        // A division trap that checks only the divisor, as the check
        // __ubsan_handle_divrem_overflow_abort makes below.
        bool zero = comment == ir::DivisionByZero;
        if (counts(!zero)) {
          StringRef s(comment);
          assertion(c, guard, comment, "", nullptr,
                    zero ? checks::Property::DivisionByZero
                    : s.starts_with("arithmetic overflow")     ? checks::Property::ArithmeticOverflow
                    : s.starts_with("undefined behavior on shift") ? checks::Property::Shift
                                                                  : checks::Property::Assertion);
        }
        return t.boolean(false);
      }
      throw Unsupported("intrinsic " + name.str());
    }
    // --error-label: reaching the label fails as ESBMC's assert(false) there
    // does, which goes on under --multi-property as an assertion does. Under
    // unreach-call it is the error location the property names; where no
    // check counts it, it is nothing.
    CheckCall action = checkCall(opts.property, *callee, c.arg_size());
    if (action == CheckCall::Label) {
      if (opts.property != Property::UnreachCall && !(opts.assertions && counts(false)))
        return guard;
      assertion(c, guard, "error label", "");
      return opts.multiProperty ? guard : t.boolean(false);
    }
    if (action == CheckCall::Target) {
      assertion(c, guard, name.str(), "");
      return t.boolean(false);
    }
    if (name == "__ubsan_handle_divrem_overflow_abort") {
      Term divisor = enc.value(c.getArgOperand(2));
      unsigned width = ir::divremOperandBits(c);
      if (!width)
        throw Unsupported("integer division sanitizer with an unknown type descriptor");
      if (width > mem.pointerBits())
        divisor = mem.load(st, mem.fromAddress(divisor), IntegerType::get(c.getContext(), width));
      Term zero = enc.assuming(t.eq(divisor, t.bv(0, divisor.width())));
      if (counts(false) && !t.isFalse(zero))
        assertion(c, t.land(guard, zero), "division by zero", "", &divisorCheck,
                  checks::Property::DivisionByZero);
      if (counts(true) && !t.isTrue(zero))
        assertion(c, t.land(guard, t.lnot(zero)),
                  ir::checkComment(c, "arithmetic overflow on division"), "", nullptr,
                  checks::Property::ArithmeticOverflow);
      return t.boolean(false);
    }
    // Rust lowers assertions and checked arithmetic and indexing to panic calls.
    // Recognise Rust symbols only, including when their bodies are linked in.
    if (name.starts_with("_R") || name.starts_with("_ZN")) {
      RustCallInfo info = rustCallInfo(callee);
      if (info.kind == RustCallInfo::Kind::Exit)
        return t.boolean(false);
      bool stops = info.kind == RustCallInfo::Kind::LibraryPanic &&
                   (c.doesNotReturn() || isa_and_nonnull<UnreachableInst>(c.getNextNode()));
      if (info.kind == RustCallInfo::Kind::Panic || stops) {
        bool overflow = info.panic == RustCallInfo::PanicKind::Overflow;
        bool bounds = info.panic == RustCallInfo::PanicKind::Bounds;
        const char *message = overflow ? "arithmetic overflow"
                              : bounds ? "array bounds violated" : "Rust panic";
        checks::Property kind = overflow ? checks::Property::ArithmeticOverflow
                                : bounds ? checks::Property::ArrayBounds
                                         : checks::Property::Assertion;
        if (counts(overflow) && (overflow || bounds || opts.assertions))
          assertion(c, guard, message, "", nullptr, kind);
        return t.boolean(false);
      }
    }
    using ir::StringOperation;
    auto operation = library ? ir::stringOperation(name) : StringOperation::None;
    if (opts.induction && mem.hasHistory() && library &&
        isHistoricalStringSummaryCall(c, *callee)) {
      if (auto after = historicalStringCall(c, *callee, guard, st))
        return *after;
    }
    // memcmp reads all n bytes of both objects (C17 7.24.4.1), whether the
    // walker reads them whole below or the model's loop does.
    if (operation == StringOperation::Compare && c.arg_size() == 3 &&
        c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isPointerTy() &&
        c.getArgOperand(2)->getType()->isIntegerTy()) {
      Term a = enc.value(c.getArgOperand(0)), b = enc.value(c.getArgOperand(1));
      Term n = enc.value(c.getArgOperand(2));
      lifeChecks(c, guard, n, {a, b}, st);
      lengthCheck(c, guard, n, {a, b}, "dereference failure: memcmp length exceeds object bounds",
                  checks::Property::MemcmpBounds);
    }
    // memcmp, bcmp and memchr from the models or bodyless: the walker reads
    // the range whole, which costs no unwinding (#67), and the model's loop
    // runs only when it cannot. A program's own memcmp is walked as written.
    if ((operation == StringOperation::Compare || operation == StringOperation::Find) &&
        stringFunction(c, operation == StringOperation::Find, guard, st)) {
      if (operation == StringOperation::Find)
        lifeChecks(c, guard, enc.value(c.getArgOperand(2)), {enc.value(c.getArgOperand(0))}, st);
      return guard;
    }
    if (operation == StringOperation::Length && strlenFunction(c, guard, st))
      return guard;
    // The strings a library call reads where nothing the walker enters reads
    // them: the models of puts, fputs and perror read only the first byte, to
    // cost no unwinding, and the other calls are bodyless or their models
    // ignore the string.
    if (library) {
      bool first = callee->isDeclaration() ||
                   !is_contained<StringRef>({"puts", "fputs", "perror"}, name);
      Term read = t.land(guard, logged(c, st));
      for (unsigned i : ir::stringOperands(c))
        stringRead(c, read, enc.value(c.getArgOperand(i)), st, {.first = first});
      // fputws reads its string to the end before it looks at the stream.
      if (callee->isDeclaration() && c.arg_size() == 2 &&
          is_contained<StringRef>({"fputws", "fputws_unlocked"}, name) &&
          c.getArgOperand(0)->getType()->isPointerTy())
        stringRead(c, read, enc.value(c.getArgOperand(0)), st, {.first = true, .unit = 4});
      for (unsigned i : ir::stringArrayOperands(c))
        stringArrayRead(c, guard, c.getArgOperand(i), st);
    }
    if (callee->getMetadata("vereda.closed.formatter"))
      if (auto formatted = bufferedIntegers(c, name, guard, st))
        return *formatted;
    // Only threaded walks enter the byte-loop transfer models. A sequential
    // walk, the prefix before a refused thread included, keeps the summary.
    if (!threads && callee->getMetadata("vereda.linked.model") &&
        memoryFunction(c, name, guard, st))
      return guard;
    if (!callee->isDeclaration())
      return enter(frame, c, *callee, guard, st);
    // A bodyless setjmp would return a nondet value and longjmp would return
    // normally, which neither under- nor over-approximates the jump (#10).
    // Only a reached call refuses, so dead code does not cost the verdict.
    if (name == "setjmp" || name == "_setjmp" || name == "__sigsetjmp" || name == "sigsetjmp" ||
        name == "longjmp" || name == "_longjmp" || name == "siglongjmp" ||
        name == "__longjmp_chk")
      throw Unsupported("call to " + llvm::demangle(name.str()) + " at " +
                        ir::location(c).display());
    // Threads are not modelled yet (#49): the thread function would never
    // run, so a violation only it reaches would be missed.
    if (name == "pthread_create")
      throw Unsupported("call to " + llvm::demangle(name.str()) + " at " +
                        ir::location(c).display());
    // These write a formatted string, or what they scan, through a va_list,
    // which a bodyless call does not do (models/printf.c has the ones that
    // print to memory), so they refuse too.
    if (writesThroughVaList(name))
      throw Unsupported("call to " + llvm::demangle(name.str()) + " at " +
                        ir::location(c).display());
    // From ir's lowering of longjmp: a jump no frame on the stack resumes.
    // Inner frames return for their caller to try; the outermost has none.
    if (name == "__vereda_longjmp_unmatched") {
      if (stack.size() > 1)
        return guard;
      if (counts(false))
        assertion(c, guard, "longjmp to a jmp_buf whose setjmp is not active", "");
      return t.boolean(false);
    }
    // From models/stdio.c: pclose of a stream popen did not open, which
    // POSIX leaves undefined, reported at the program's call to pclose.
    if (name == "__vereda_pclose_not_popen") {
      if (!counts(false))
        return guard;
      assertion(c.getDebugLoc() || !site ? c : *site, guard,
                "pclose of a stream popen did not open", "");
      return t.boolean(false);
    }
    if (name == "__vereda_unsupported_lock")
      throw Unsupported("invalid or unsupported inline asm LOCK prefix at " +
                        ir::location(c).display());
    if (name == "__vereda_unsupported_asm_transfer")
      throw Unsupported("inline asm that may call or jump into the program at " +
                        ir::location(c).display());
    if (name == "__vereda_callback_unsupported")
      throw Unsupported("library call that may run a function of the program at " +
                        ir::location(c).display());
    // From models/signal.c.
    if (name == "__vereda_signal_unsupported")
      throw Unsupported("signal whose handling is not modelled at " +
                        ir::location(site ? *site : c).display());
    // A failing assert follows, then SIGABRT's handler, which is not run. The
    // assert is the violation when it is checked.
    if (name == "__vereda_assert_handled") {
      if (opts.assertions && counts(false))
        return guard;
      throw Unsupported("handler of SIGABRT after a failing assert");
    }
    if (name == "__vereda_input_unsupported")
      throw Unsupported("recv or recvfrom flags");
    if (name == "__vereda_longjmp_unsupported")
      throw Unsupported("longjmp back past a value its setjmp needs in " +
                        llvm::demangle(c.getFunction()->getName().str()));
    if (name == "malloc" || name == "calloc") {
      allocateHeap(c, name, guard, st);
      return guard;
    }
    if (name == "free" || name == "__vereda_check_free")
      return free(c, guard, st, name == "free");
    if (memoryFunction(c, name, guard, st))
      return guard;

    // Bodyless verifier functions, as ESBMC treats them by default: a defined
    // one is an ordinary call, except reach_error under unreach-call, above.
    if (name == "__VERIFIER_nondet_memory" || name == "__vereda_input_memory") {
      Term p = enc.value(c.getArgOperand(0)), len = enc.value(c.getArgOperand(1));
      bool input = name == "__vereda_input_memory";
      if (input) {
        Term touched = t.land(guard, t.lnot(t.eq(len, t.bv(0, len.width()))));
        const Instruction &at = c.getDebugLoc() || !site ? c : *site;
        // Filtered properties must not acquire writes()'s readonly
        // precondition. Counted checks still report the invalid write.
        storeChecks(at, touched, p, 1, st, counts(false));
        lengthCheck(c, guard, len, {p}, "dereference failure: input length exceeds object bounds",
                    checks::Property::ArrayBounds);
      }
      std::optional<uint64_t> n = single(len, guard);
      std::optional<uint64_t> bound;
      if (!n || (input && *n > memory::Memory::MaxBytes)) {
        Term extent = enc.resize(len, mem.pointerBits(), false);
        bound = rangeBound(extent, guard, {p});
        if (!n && !mem.canSkipLengthQuery(p, bound))
          n = single(len, guard, true);
      }
      if (t.isFalse(guard))
        return guard;
      if (n && (!input || *n <= memory::Memory::MaxBytes)) {
        if (*n && !input)
          writes(c, guard, p);
        mem.havoc(st, p, *n);
      } else { // symbolic lengths, or input extents too large for the byte path
        len = enc.resize(len, mem.pointerBits(), false);
        if (!input)
          writes(c, t.land(guard, t.lnot(t.eq(len, t.bv(0, len.width())))), p);
        mem.havoc(st, p, len, bound);
      }
      return guard;
    }
    if (name.starts_with("__VERIFIER_nondet_")) {
      const CachedNondetSite &nondet = cachedNondetSite(c, name);
      // In a summarised iteration, element k of values fresh per iteration,
      // an array per call: camada gives two symbols of one name one term, and
      // two calls can share a location (a macro, IR without debug info).
      Term v;
      auto *part = opts.inputProbe ? std::get_if<InputProbe::Leak>(&opts.inputProbe->policy) : nullptr;
      // Heap alternatives refer to the entry activation. A recursive call
      // may visit the same instruction first, with an independent input.
      bool eligible = !part || (stack.size() == 1 && !summary);
      if (auto *fixed = opts.inputProbe && eligible ? opts.inputProbe->next(c) : nullptr)
        v = enc.value(fixed);
      else if (!opts.cycleInputs.empty() && c.getType()->isIntegerTy(32)) {
        v = t.bv(opts.cycleInputs.front(), 32);
        opts.cycleInputs = opts.cycleInputs.drop_front();
      } else
        v = summary
                ? t.select(
                      t.symbol(nondet.tag + "#" + std::to_string(summaryCount) +
                                   "." + std::to_string(summary->nondets++),
                               s.mkArraySort(s.mkBVSort(summary->index.width()),
                                             enc.sort(c.getType()))),
                      summary->index)
                : enc.fresh(c.getType(), nondet.tag, true);
      if (summary && summary->filtered && c.getType()->isIntegerTy() &&
          !c.getType()->isIntegerTy(1) && c.getType()->getIntegerBitWidth() <= 64)
        summary->inputs.push_back(v);
      // Outside loops the entry activation visits a site at most once.
      if (opts.cleanupInputs && stack.size() == 1 && c.getType()->isIntegerTy() &&
          !c.getMetadata("vereda.uninitialised") &&
          !info(*c.getFunction()).li.getLoopFor(c.getParent()))
        if (auto *call = dyn_cast<CallInst>(&c);
            call && !llvm::is_contained(opts.cleanupInputs->sites, call))
          opts.cleanupInputs->sites.push_back(call);
      enc.bind(&c, v);
      // All values in the interval have separate, complete proofs. Keep
      // the original guard on paths that never visit the input.
      if (part && eligible && part->last && !part->consumed && part->input.first == &c) {
        part->consumed = true;
        Term lo = enc.value(part->input.second), hi = enc.value(part->last);
        Term outside = t.ult(t.sub(hi, lo), t.sub(v, lo));
        enc.learn(outside, enc.facts);
        guard = t.land(guard, outside);
      }
      // For the witness, which reads the value's type from the callee: not
      // for a call whose result type differs from it. One declared without
      // a prototype, as in many SV-COMP tasks, is variadic and called
      // without the "...", but returns the same type.
      if (!opts.induction && opts.witness && c.getType() == callee->getReturnType())
        trace.add(Step::Call, guard, nondet.locId, nondet.textId, v);
      return guard;
    }
    if (name == "__VERIFIER_assume") {
      if (!opts.induction)
        trace.add(Step::Assumption, guard, ir::location(c), ir::callArgumentText(c));
      Term holds = enc.isTrue(c.getArgOperand(0));
      enc.learn(holds, enc.facts);
      return t.land(guard, holds);
    }
    if (name == "__ubsan_handle_invalid_builtin_abort") {
      auto *data = dyn_cast<GlobalVariable>(c.getArgOperand(0)->stripPointerCasts());
      auto *init = data && data->hasInitializer() ? dyn_cast<ConstantStruct>(data->getInitializer())
                                                 : nullptr;
      auto *kind = init ? dyn_cast<ConstantInt>(init->getOperand(1)) : nullptr;
      if (!kind || kind->getZExtValue() > 2)
        throw Unsupported("unknown builtin precondition");
      // Clang also instruments __builtin_assume(false); it remains an assumption.
      if (kind->getZExtValue() < 2 && counts(false))
        assertion(c, guard, "__builtin_clz/ctz of zero is undefined", "", nullptr,
                  checks::Property::CountZero);
      return t.boolean(false);
    }
    if (name == "__ubsan_handle_float_cast_overflow_abort") {
      if (counts(false))
        assertion(c, guard,
                  ir::checkComment(c, "floating-point conversion out of range on typecast"), "",
                  nullptr, checks::Property::FloatCastOverflow);
      return t.boolean(false);
    }
    if (name == "__vereda_check_call") {
      if (!accessChecked())
        return guard;
      Term p = enc.value(c.getArgOperand(0));
      Term null = enc.assuming(mem.equal(p, mem.null()));
      memory::Memory::InvalidCode bad = mem.invalidCode(p);
      Term data = enc.assuming(bad.data), offset = enc.assuming(bad.offset);
      Term invalid = enc.assuming(bad.invalid);
      const Instruction &at = c.getDebugLoc() || !site ? c : *site;
      if (!t.isFalse(null))
        assertion(at, t.land(guard, null), "dereference failure: NULL pointer", "",
                  &nullCheck[0], checks::Property::NullDereference);
      if (!t.isFalse(data))
        assertion(at, t.land(guard, data),
                  "dereference failure: Data object accessed with code type", "",
                  nullptr, checks::Property::CodeDereference);
      if (!t.isFalse(offset))
        assertion(at, t.land(guard, offset),
                  "dereference failure: nonzero offset in function pointer", "",
                  &callOffsetCheck, checks::Property::CodeDereference);
      if (!t.isFalse(invalid))
        assertion(at, t.land(guard, invalid), "dereference failure: invalid code pointer", "",
                  &callInvalidCheck, checks::Property::InvalidPointer);
      if (opts.multiProperty)
        return guard;
      Term holds = t.lnot(t.lor(t.lor(null, invalid), t.lor(data, offset)));
      enc.learn(holds, enc.facts);
      return t.land(guard, holds);
    }
    // Only counted checks reach this point in their handlers. In
    // multi-property mode a failure leaves later properties reachable.
    auto countedCheck = [&](Term holds, checks::Property property, const char *comment) {
      holds = enc.assuming(holds);
      if (t.isTrue(holds))
        return guard;
      assertion(c, t.land(guard, t.lnot(holds)),
                property == checks::Property::FloatCastOverflow
                    ? ir::checkComment(c, comment) : comment,
                "", nullptr, property);
      if (opts.multiProperty)
        return guard;
      enc.learn(holds, enc.facts);
      return t.land(guard, holds);
    };
    if (name == "__vereda_check_alignment") {
      uint64_t align = cast<ConstantInt>(c.getArgOperand(1))->getZExtValue();
      // As below: an uncounted check must not prune the paths violating it.
      if (align <= 1 || !counts(false))
        return guard;
      Term holds = mem.aligned(enc.value(c.getArgOperand(0)), align);
      return countedCheck(holds, checks::Property::Alignment,
                          "dereference failure: Incorrect alignment when accessing data object");
    }
    if (name == "__ubsan_handle_nonnull_arg" || name == "__vereda_check_nonnull") {
      if (!accessChecked())
        return guard;
      Term null = name == "__vereda_check_nonnull"
                      ? enc.assuming(mem.equal(enc.value(c.getArgOperand(0)), mem.null()))
                      : t.boolean(true);
      Term violated = t.land(guard, null);
      if (!t.isFalse(violated))
        assertion(c, violated, "null pointer passed as argument, which is declared to never be null",
                  "", nullptr, checks::Property::NullDereference);
      // A recovering handler has already reached a definite failure, just
      // as assert(false) has. Keep exploring it only in multi-property mode.
      // A symbolic raw precondition remains no assumption.
      if (!opts.multiProperty && t.isTrue(null))
        return t.boolean(false);
      return guard;
    }
    if (name == "__vereda_check_divisor" || name == "__vereda_check_count_zero" ||
        name == "__vereda_check_float_cast_overflow") {
      // An uncounted check is no assumption either: it would prune the
      // paths that violate it, hiding the property behind them.
      if (!counts(false))
        return guard;
      Term holds = enc.isTrue(c.getArgOperand(0));
      if (name == "__vereda_check_divisor")
        return countedCheck(holds, checks::Property::DivisionByZero, "division by zero");
      if (name == "__vereda_check_count_zero")
        return countedCheck(holds, checks::Property::CountZero,
                            "__builtin_clz/ctz of zero is undefined");
      return countedCheck(holds, checks::Property::FloatCastOverflow,
                          "floating-point conversion out of range on typecast");
    }
    // A relational comparison of two pointers (ir's checkPointerRelations),
    // which must point into one object, its end included as the object
    // and offset pointers have it. Object 0 is two, as ESBMC has them: null,
    // and the addresses outside the program.
    if (name == "__vereda_check_same_object") {
      if (!counts(false))
        return guard;
      Term p = enc.value(c.getArgOperand(0)), q = enc.value(c.getArgOperand(1));
      Term holds = t.land(t.eq(mem.object(p), mem.object(q)),
                          t.eq(mem.equal(p, mem.null()), mem.equal(q, mem.null())));
      return countedCheck(holds, checks::Property::SameObject,
                          "Relational comparison between pointers is only valid for pointers "
                          "to the same object");
    }
    // An element count whose byte extent cannot fit any addressable object,
    // an index whose scaled offset cannot (2), or a constant subscript
    // outside the declared bounds before clang folds the address (3).
    // This is an access bound, not unsigned arithmetic overflow. Like the
    // bulk-memory length checks, recording it does not restrict later paths.
    if (name == "__vereda_check_memory_extent") {
      auto *kind = c.arg_size() == 2 ? dyn_cast<ConstantInt>(c.getArgOperand(1)) : nullptr;
      if (!kind || kind->getValue().ugt(3))
        throw Unsupported("invalid memory extent check selector");
      if (accessChecked()) {
        Term fits = enc.isTrue(c.getArgOperand(0));
        uint64_t what = kind->getZExtValue();
        Term violated = t.land(guard, t.lnot(fits));
        if (!t.isFalse(violated))
          assertion(c.getDebugLoc() || !site ? c : *site, violated,
                    what == 3   ? "array bounds violated: constant index outside array bounds"
                    : what == 2 ? "array bounds violated: pointer arithmetic overflow"
                    : what == 1 ? "dereference failure: memset length exceeds object bounds"
                                : "dereference failure: memcpy length exceeds object bounds",
                    "", nullptr,
                    what >= 2   ? checks::Property::ArrayBounds
                    : what == 1 ? checks::Property::MemsetBounds
                                : checks::Property::MemcpyBounds);
      }
      return guard;
    }
    // A getelementptr's offset from a root, the third argument added to the
    // second (ir's checkIndexWraps): neither that sum nor the root's own
    // offset plus it may wrap. Null stands for a root whose offset ir added
    // in. The root's offset counts only in the objects whose accesses are
    // bounds checked (Memory::checked): a wrap elsewhere, as in object 0,
    // where the offset is an address, hides from no check.
    if (name == "__vereda_check_offset") {
      if (accessChecked()) {
        Term p = enc.value(c.getArgOperand(0));
        Term a = enc.value(c.getArgOperand(1)), b = enc.value(c.getArgOperand(2));
        Term into = mem.checked(p), sum = t.saddo(a, b);
        Term violated = t.land(
            guard, t.lor(t.decide(sum, {}) == 0 ? t.boolean(false) : sum, // the ranges fit
                         t.land(into, t.saddo(mem.offset(p), t.add(a, b)))));
        if (!t.isFalse(violated))
          assertion(c.getDebugLoc() || !site ? c : *site,
                    t.land(guard, enc.assuming(t.given(violated, guard, true))),
                    "array bounds violated: pointer arithmetic overflow", "", nullptr,
                    checks::Property::ArrayBounds);
      }
      return guard;
    }
    // What a contract says of a pointer: whether size bytes at p lie in a
    // live object, and the object and the offset p points to.
    if (ir::isPointerQuery(name)) {
      if (opts.induction)
        throw Unsupported(name.str() + " under k-induction");
      bool allocated = name == "__VERIFIER_is_allocated";
      if (c.arg_size() != (allocated ? 2 : 1) || !c.getArgOperand(0)->getType()->isPointerTy() ||
          !c.getType()->isIntegerTy())
        throw Unsupported("signature of " + name.str());
      unsigned bits = c.getType()->getIntegerBitWidth();
      Term p = enc.value(c.getArgOperand(0));
      // A number cut to fewer bits would make two objects one.
      if (!allocated && bits < std::max(mem.object(p).width(), mem.pointerBits()))
        throw Unsupported("signature of " + name.str());
      if (allocated) {
        // No object has more bytes than a pointer can count.
        Term given = enc.value(c.getArgOperand(1));
        Term len = enc.resize(given, mem.pointerBits(), false);
        Term fits = t.eq(enc.resize(len, given.width(), false), given);
        if (given.width() <= mem.pointerBits())
          fits = t.boolean(true);
        Term unknown = enc.fresh(Type::getInt1Ty(c.getContext()), "is_allocated");
        Term holds = enc.assuming(t.land(fits, mem.allocated(st, p, len, unknown)));
        enc.bind(&c, bits == 1 ? holds : t.ite(holds, t.bv(1, bits), t.bv(0, bits)));
      } else {
        // Two pointers whose objects are unknown may share one or not.
        Term known = name == "__VERIFIER_pointer_object" ? mem.object(p) : mem.offset(p);
        enc.bind(&c, enc.assuming(t.ite(mem.objectUnknown(p), enc.fresh(c.getType(), "pointer_query"),
                                        enc.resize(known, bits, false))));
      }
      return guard;
    }
    // A load, memcpy, memmove or memset that nothing may need the result of
    // (ir's checkUnusedLoads): its checks, for the number of bytes the
    // second argument says.
    if (name == "__vereda_check_access") {
      Term p = enc.value(c.getArgOperand(0));
      auto *length = dyn_cast<ConstantInt>(c.getArgOperand(1));
      if (!length) {
        if (threads && opts.property == Property::ValidMemSafety && !privateAddress(p))
          throw Unsupported("unused copy of a symbolic length in a threaded program");
        Term n = enc.value(c.getArgOperand(1));
        lifeChecks(c, guard, n, {p}, st);
        lengthCheck(c, guard, n, {p},
                    "dereference failure: memory access length exceeds object bounds",
                    checks::Property::MemcpyBounds);
        return guard;
      }
      uint64_t bytes = length->getZExtValue();
      if (threads && opts.property == Property::ValidMemSafety && !privateAddress(p))
        threadAccessCheck(c, p, bytes, false, guard);
      else
        accessChecks(c, guard, p, ArrayType::get(Type::getInt8Ty(c.getContext()), bytes), st);
      return guard;
    }
    // A load or store through c's pointer argument follows (ir's
    // checkDereferences), or a memory operation of the length the third
    // says: where it is not 0, it must not be into the null object, which
    // ir says it may be by the second argument, read from bytes nothing
    // wrote (Memory::garbage), nor into a heap object the path already
    // freed. The fourth picks the null check's wording.
    if (name == "__vereda_check_deref") {
      if (!counts(false) && opts.property != Property::ValidMemSafety)
        return guard;
      static constexpr const char *nullComment[] = {
          "dereference failure: NULL pointer", "dereference failure: NULL pointer on DST",
          "dereference failure: NULL pointer on SRC", "dereference failure: NULL pointer on memcmp",
          "dereference failure: NULL pointer on memchr"};
      Term p = enc.value(c.getArgOperand(0)), length = enc.value(c.getArgOperand(2));
      unsigned kind = cast<ConstantInt>(c.getArgOperand(3))->getZExtValue();
      Term touched = t.lnot(t.eq(length, t.bv(0, length.width())));
      if (t.isFalse(touched))
        return guard;
      // Path facts discharge repeated null tests. Memory::side consults the
      // same facts when selecting the live arm of a nullable pointer.
      Term null = cast<ConstantInt>(c.getArgOperand(1))->isOne()
                      ? t.land(touched, enc.assuming(mem.equal(p, mem.null())))
                      : t.boolean(false);
      Term freed = t.land(touched, mem.freed(st, p));
      Term invalid = t.land(touched, mem.garbage(p));
      if (opts.induction && liveHistory(c)) {
        // A loop-local allocation or null cannot be uninitialised, even
        // though the arbitrary pointer domain also contains garbage tags.
        if (historicalExtent(c.getArgOperand(0), inductionLoop))
          freed = invalid = t.boolean(false);
        else
          freed = t.land(freed, t.lnot(mem.historical(p)));
      }
      // In a model, at the program's call to it.
      const Instruction &at = c.getDebugLoc() || !site ? c : *site;
      Term holds = t.boolean(true);
      if (!t.isFalse(null)) {
        assertion(at, t.land(guard, null), nullComment[kind], "", &nullCheck[kind],
                  checks::Property::NullDereference);
        holds = t.lnot(null);
      }
      if (!t.isFalse(freed)) {
        assertion(at, t.land(guard, enc.assuming(t.given(freed, guard, true))), "dereference failure: invalidated dynamic object",
                  "", &freedCheck[kind], checks::Property::UseAfterFree);
        holds = t.land(holds, t.lnot(freed));
      }
      if (!t.isFalse(invalid)) {
        assertion(at, t.land(guard, enc.assuming(t.given(invalid, guard, true))), "dereference failure: invalid pointer", "",
                  &invalidCheck[kind], checks::Property::InvalidPointer);
        holds = t.land(holds, t.lnot(invalid));
      }
      if (opts.multiProperty || t.isTrue(holds)) // goes on past a failure, as an assertion does
        return guard;
      enc.learn(holds, enc.facts);
      return t.land(guard, holds);
    }
    // Under termination, a bodyless reach_error is an unknown function that
    // returns, not the end of the run.
    if (name == "reach_error" && opts.property == Property::Termination)
      return guard;
    if (action == CheckCall::Report) {
      if (opts.assertions && counts(false))
        assertion(c, guard, name.str(), "");
      // A failed assert ends the program, which valid-memcleanup checks as
      // ESBMC does.
      if (isAssertFail(name, c.arg_size()))
        leaks(frame, c, guard, st, true);
      // Under --multi-property the path goes on past the failure, as ESBMC's does.
      return opts.multiProperty ? guard : t.boolean(false);
    }
    if (action == CheckCall::Predicate) {
      if (!opts.assertions)
        return guard;
      // assert without <assert.h> is an implicitly declared function; ESBMC's
      // front end treats it as the assertion it was meant to be.
      Term holds = enc.isTrue(c.getArgOperand(0));
      if (!counts(false)) {
        enc.learn(holds, enc.facts);
        return t.land(guard, holds);
      }
      assertion(c, t.land(guard, t.lnot(holds)), name.str(), ir::callArgumentText(c));
      if (!opts.multiProperty && t.isFalse(holds))
        return t.boolean(false);
      return guard;
    }
    if (name == "__getopt_exchange" && isModel(*c.getFunction()) && c.arg_size() == 2 && !threads &&
        !mem.hasHistory() && permuteArguments(c, guard, st))
      return guard;
    if (name == "__vereda_getopt_rule" && isModel(*c.getFunction()) && c.arg_size() == 2 &&
        c.getType()->isIntegerTy(32) && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isIntegerTy(32)) {
      // A closed optstring gives a finite map from short option codes to
      // argument rules. Unknown text keeps both argument possibilities.
      Term rule = t.bv(2, 32);
      auto bytes = stringBytes(c.getContext(), enc.value(c.getArgOperand(0)), st);
      if (bytes && bytes->terminated &&
          all_of(bytes->bytes, [&](Term b) { return t.constant(b); })) {
        SmallVector<unsigned char> text;
        for (Term b : bytes->bytes)
          text.push_back(t.constant(b)->getZExtValue());
        // The first occurrence wins. A semicolon following W requests
        // long-option processing, which the model admits separately.
        Term code = enc.value(c.getArgOperand(1));
        rule = t.bv(3, 32);
        for (size_t i = text.size() - 1; i-- > 0;) {
          if (text[i] == ':' || text[i] == ';') continue;
          unsigned kind = text[i + 1] != ':' ? 0 : text[i + 2] == ':' ? 2 : 1;
          Term match = t.eq(t.extract(code, 7, 0), t.bv(text[i], 8));
          rule = t.ite(match, t.bv(kind, 32), rule);
        }
      }
      enc.bind(&c, rule);
      return guard;
    }
    if (name == "__vereda_object_size") { // for the realloc model
      Term p = enc.value(c.getArgOperand(0));
      Term room = enc.resize(t.sub(mem.size(mem.object(p)), mem.offset(p)),
                             c.getType()->getIntegerBitWidth(), false);
      // Two pointers with the same historical tag can refer to allocations
      // of different sizes. As for a load, forget each observation.
      if (opts.induction && mem.hasHistory() && coversHistory(c) &&
          mayBeHistorical(c.getArgOperand(0))) {
        Term old = mem.historical(p);
        if (!t.isFalse(old)) {
          auto extent = opts.property == Property::ValidMemSafety
                            ? historicalExtent(c.getArgOperand(0)) : std::nullopt;
          Term observed = extent ? enc.resize(t.bv(extent->first - extent->second, mem.pointerBits()),
                                              c.getType()->getIntegerBitWidth(), false)
                                 : enc.fresh(c.getType(), "history.room");
          // For a base address every possible non-null origin has this size.
          // Keep null's ordinary meaning in the arbitrary header state.
          if (extent && !extent->second)
            room = t.ite(mem.equal(p, mem.null()), room, observed);
          else
            room = t.ite(old, observed, room);
        }
      }
      enc.bind(&c, room);
      return guard;
    }
    if (name == "__vereda_c_locale") { // for buffered wide output conversions
      unsigned bits = c.getType()->getIntegerBitWidth();
      enc.bind(&c, t.ite(cLocale(*c.getModule(), st), t.bv(1, bits), t.bv(0, bits)));
      return guard;
    }
    if (name == "__vereda_uninitialised") // keeps LLVM from folding reads of the local
      return guard;
    if (name == "__vereda_library_held") { // for the stdio models: an open stream
      mem.setLibraryHeld(enc.value(c.getArgOperand(0)));
      return guard;
    }
    if (name == "__vereda_havoc") { // for the models: the object p points into is unknown
      writes(c, guard, enc.value(c.getArgOperand(0)));
      mem.havoc(st, enc.value(c.getArgOperand(0)));
      return guard;
    }
    // abort ends the program too, and valid-memcleanup checks it as SV-COMP
    // and ESBMC do.
    if (ir::endsProcess(name)) {
      leaks(frame, c, guard, st, name == "abort");
      return t.boolean(false);
    }
    // A struct result stays unsupported: the bodyless functions returning
    // one are mostly libgcc's complex arithmetic (__muldc3), whose result C
    // defines, so a nondet one would give wrong FAILEDs.
    if (c.getType()->isStructTy())
      throw Unsupported("call to " + llvm::demangle(name.str()) + " returning a struct at " +
                        ir::location(c).display());
    // An unknown external returns an unconstrained value and may write all
    // of each object it gets a pointer to (the bodyless ioctl the model
    // calls for requests outside its table), except a constant and what its
    // attributes, which LLVM infers for the C library and ir gives the
    // strings ir::stringOperands names, say it only reads. With a constant format without positional
    // arguments, scanf writes its variadic arguments as scan says, and
    // printf, syslog, err and warn only those of their %n conversions, as
    // printed says (err and warn print their format with vfprintf after the
    // program name, and syslog with vsnprintf after its header). Unless its
    // attributes say it writes only its arguments' memory, it may also
    // write errno, every global the program declares without defining
    // (optind, environ, a variable of a file not given) and the memory
    // outside the program, as they belong to code Vereda does not see, and
    // the objects reached through pointers stored in an object it gets
    // (#114), which LLVM counts as such other memory too. Outside the C
    // library, such a function may also change the locale. The mutex and
    // condition-variable calls write only the lock or condition they get,
    // which the program does not read, so they write nothing here and keep
    // the rest of an object holding one.
    // Its implementation may also release a passed pointer. A source holder
    // cannot safely name a freed allocation; omit heap aliases for this trace.
    trace.heapAliases = false;
    unsigned params = c.getFunctionType()->getNumParams(), end = c.arg_size();
    StringRef f;
    bool wide = ir::takesWideFormat(name);
    bool format = c.getFunctionType()->isVarArg() && params && !wide &&
                  getConstantStringInfo(c.getArgOperand(params - 1), f);
    SmallVector<std::pair<Term, std::string>, 4> formats;
    bool unresolvedFormat = false;
    bool inputFormat = name.ends_with("scanf");
    bool outputFormat = ir::printsFormat(name);
    if (!format && c.getFunctionType()->isVarArg() && params &&
        c.getArgOperand(params - 1)->getType()->isPointerTy() &&
        is_contained(ir::stringOperands(c), params - 1) &&
        (inputFormat || outputFormat)) {
      // Resolve pointer choices and mutable format buffers from the current
      // memory, rather than treating every variadic pointer as an opaque write.
      std::function<void(Term, Term)> collect = [&](Term p, Term when) {
        Term condition, yes, no;
        if (pointerChoice(p, condition, yes, no)) {
          collect(yes, t.land(when, condition));
          collect(no, t.land(when, t.lnot(condition)));
          return;
        }
        if (t.isFalse(when))
          return;
        // The format read has already emitted the invalid-pointer check.
        // In multi-property mode retain that check without trying to decode
        // bytes from a null or dead object after the failed access.
        if (t.isTrue(mem.equal(p, mem.null())) || t.isTrue(dead(p, st))) {
          formats.emplace_back(when, "");
          return;
        }
        auto bytes = stringBytes(c.getContext(), p, st, UINT64_MAX,
                                 MaxStringRead);
        if (bytes && !bytes->terminated && all_of(bytes->bytes, [&](Term b) {
              return t.constant(b) && !t.constant(b)->isZero();
            })) {
          formats.emplace_back(
              when,
              ""); // The preceding full string read reports its missing end.
          return;
        }
        if (!bytes || !bytes->terminated) {
          unresolvedFormat = true;
          return;
        }
        // Constant bytes extend the text in a loop; only a choice between
        // bytes forks, and past MaxFormatSplits forks the format stays
        // unresolved (the opaque call's havoc) rather than growing the
        // stack and the format list with every choice.
        static constexpr unsigned MaxFormatSplits = 64;
        unsigned splits = 0;
        std::function<void(size_t, Term, std::string)> decode =
            [&](size_t i, Term path, std::string text) {
              for (; !t.isFalse(path) && !unresolvedFormat; ++i) {
                if (i == bytes->bytes.size()) {
                  unresolvedFormat = true;
                  return;
                }
                Term byte = enc.assuming(t.given(bytes->bytes[i], path, true));
                if (const APInt *v = t.constant(byte)) {
                  if (v->isZero()) {
                    formats.emplace_back(path, std::move(text));
                    return;
                  }
                  text += char(v->getZExtValue());
                  continue;
                }
                Term condition, yes, no;
                if (t.choice(byte, condition, yes, no) && ++splits <= MaxFormatSplits) {
                  decode(i, t.land(path, condition), text);
                  decode(i, t.land(path, t.lnot(condition)), std::move(text));
                } else {
                  // An arbitrary byte has no finite format grammar to summarize.
                  // Retain the opaque call's destination havoc, as for main.
                  unresolvedFormat = true;
                }
                return;
              }
            };
        decode(0, when, "");
      };
      collect(enc.value(c.getArgOperand(params - 1)), logged(c, st));
      format = !unresolvedFormat;
      if (unresolvedFormat)
        formats.clear();
    }
    // A wide format's strings are checked here. The call itself stays an
    // opaque one, so its %n stores and result keep every value.
    if (std::string text; wide && outputFormat && c.getFunctionType()->isVarArg() && params &&
                          wideFormat(c.getArgOperand(params - 1), text)) {
      memory::State after = st, input = st;
      printed(c, text, tag(), guard, after, input, true);
    }
    bool scanf = format && inputFormat;
    bool print = format && outputFormat;
    // With fewer arguments than the format consumes the behaviour is
    // undefined (C17 7.21.6.1p2, 7.21.6.2p2): the C library would read past
    // those passed, as a function with a body does (#1398).
    // Only for the C library's own: glibc's headers rename the scanf ones.
    StringRef plain = name;
    if (!plain.consume_front("__isoc99_"))
      plain.consume_front("__isoc23_");
    if (is_contained<StringRef>({"printf", "fprintf", "dprintf", "scanf", "fscanf", "sscanf"},
                                plain) &&
        (scanf || print) && opts.pointerCheck &&
        (counts(false) || opts.property == Property::ValidMemSafety))
      if (auto needs = formatArguments(f, scanf); needs && end - params < *needs)
        assertion(c.getDebugLoc() || !site ? c : *site, guard,
                  "dereference failure: array bounds violated by a format with too few arguments",
                  "", &formatCheck, checks::Property::ArrayBounds);
    // These are modelled here, so they need no warning.
    if (!scanf && !print) {
      if (name.starts_with("__vereda_unknown_target")) {
        // In a model, at the program's call to it.
        const Instruction &at = c.getDebugLoc() || !site ? c : *site;
        if (warnedUnknownTarget.insert(&at).second)
          util::warning("call through a pointer to no function of the program at " +
                        ir::location(at).display());
      } else if (warned.insert(callee).second) {
        util::warning("no body for function " + llvm::demangle(name.str()));
      }
    }
    if (scanf || print)
      end = params;
    // Wide conversion reachability observes the input before the I/O summary.
    // printed mirrors preceding %n writes into this snapshot in format order.
    std::optional<memory::State> printInput;
    if (print)
      printInput = st;
    if (!c.onlyReadsMemory() && !writesOnlyLock(name)) {
      MemoryEffects effects = c.getMemoryEffects();
      bool other = isModSet(effects.getModRef(IRMemLocation::Other));
      // Library formatted I/O has no callback into arbitrary retained user
      // memory. Its explicit stream, standard stream and conversion stores
      // account for its effects; errno is handled separately below. Treating
      // it as an opaque external also erased %n targets on output failure.
      bool libraryFormat =
          (scanf || print) && callee->getReturnType()->isIntegerTy(32) &&
          callee->getCallingConv() == CallingConv::C &&
          c.getCallingConv() == CallingConv::C &&
          c.getFunctionType() == callee->getFunctionType() &&
          is_contained<StringRef>(
              {"printf", "fprintf", "dprintf", "scanf", "fscanf", "sscanf"},
              plain);
      if (libraryFormat || (!threads && attributeArgsOnly(c, *callee)))
        other = false;
      // A pointer it only reads through may still hold pointers it follows.
      SmallVector<Term, 8> written, read;
      for (unsigned i = 0; i < end; ++i) {
        // A character string is read as bytes, never traversed as a graph
        // of pointers. Arbitrary header bytes can carry provenance tags;
        // following those tags used to havoc sscanf's source after printing.
        if (libraryFormat && is_contained(ir::stringOperands(c), i))
          continue;
        Value *a = c.getArgOperand(i);
        auto *g = dyn_cast<GlobalVariable>(a->stripPointerCasts());
        if (a->getType()->isPointerTy())
          (c.onlyReadsMemory(i) || (g && g->isConstant()) ? read : written)
              .push_back(enc.value(a));
      }
      if (libraryFormat && (plain == "printf" || plain == "scanf"))
        if (GlobalVariable *stream = c.getModule()->getNamedGlobal(
                plain == "printf" ? "stdout" : "stdin"))
          written.push_back(
              mem.load(st, mem.global(stream), stream->getValueType()));
      if (other) {
        LibFunc lib;
        localeUnknown |= !statics.tlii.getLibFunc(name, lib);
        for (GlobalVariable *g : externs)
          written.push_back(enc.value(g));
        written.push_back(mem.outside());
      }
      if ((other || libraryFormat) && opts.induction && mem.hasHistory() &&
          !name.starts_with("__vereda_unknown_target") &&
          opaqueReachesHistory(c)) {
        // A bodyless call may follow links without an explicit LLVM
        // load. The overapproximating graph includes every possible
        // retained target, independent of the current arrival guard.
        SmallVector<Term, 8> args(written.begin(), written.end());
        args.append(read);
        for (Term target : mem.loopCallObjects(st, args))
          if (!t.isFalse(mem.historical(target))) {
            claim(checks::Property::Unwinding, ir::location(c),
                  "historical allocation reachable by opaque call", "", 0, guard, {&c, &historyCheck});
            return t.boolean(false);
          }
      }
      if (mutexOnly) {
        bool standardOutput = false;
        if (name == "fwrite" && c.use_empty() && c.arg_size() == 4) {
          auto *stream = dyn_cast<LoadInst>(c.getArgOperand(3));
          auto *global = stream ? dyn_cast<GlobalVariable>(
              stream->getPointerOperand()->stripPointerCasts()) : nullptr;
          StringRef text;
          standardOutput = standardStreamsIntact && global &&
              is_contained<StringRef>({"stdout", "stderr"}, global->getName()) &&
              getConstantStringInfo(c.getArgOperand(0), text);
        }
        if (other && !standardOutput)
          throw Unsupported("opaque call may modify mutex state");
        if (!standardOutput) {
          for (Term pointer : written)
            for (const auto &object : syncObjects)
              if (!threadProves(guard, t.lnot(t.eq(mem.object(pointer), object.object))))
                throw Unsupported("opaque call may modify synchronization storage");
          for (Term pointer : written)
            for (auto [mutex, identity] : mutexObjects)
              if (!threadProves(guard, t.lnot(t.eq(mem.object(pointer), mem.object(mutex)))))
                throw Unsupported("opaque call may modify mutex storage");
        }
      }
      mem.havocCall(st, written, read, other || libraryFormat);
      if (errnoObject && isModSet(effects.getModRef(IRMemLocation::ErrnoMem)))
        mem.havoc(st, enc.value(errnoObject));
    }
    if (!formats.empty()) {
      Term after = t.boolean(false);
      SmallVector<std::pair<Term, Term>, 4> results;
      memory::State before = st;
      for (const auto &[when, text] : formats) {
        memory::State branch = before;
        Term branchGuard = t.land(guard, when);
        if (scanf) {
          after = t.lor(after, scan(c, text, name, tag(), branchGuard, branch));
          results.emplace_back(when, enc.value(&c));
        } else {
          memory::State input = *printInput;
          results.emplace_back(
              when, printed(c, text, tag(), branchGuard, branch, input));
        }
        st = mem.ite(when, branch, st);
      }
      if (!c.getType()->isVoidTy())
        enc.bind(&c, t.choose(results));
      return scanf ? after : guard;
    } else if (scanf) {
      return scan(c, f, name, tag(), guard, st);
    } else if (print) {
      Term result = printed(c, f, tag(), guard, st, *printInput);
      if (!c.getType()->isVoidTy())
        enc.bind(&c, result);
      return guard;
    }
    if (!c.getType()->isVoidTy()) {
      Term ret = (opts.induction && mem.hasHistory() && c.getType()->isPointerTy() &&
                  name.starts_with("__vereda_unknown_target"))
                     ? mem.headerPointer()
                     : enc.fresh(c.getType(), tag(), true);
      // C17 7.21.8.2: fwrite returns at most nmemb, and 0 when size or
      // nmemb is 0.
      if (name == "fwrite" && c.arg_size() == 4 &&
          c.getArgOperand(1)->getType() == c.getType() &&
          c.getArgOperand(2)->getType() == c.getType()) {
        Term size = enc.value(c.getArgOperand(1)), count = enc.value(c.getArgOperand(2));
        Term zero = t.bv(0, size.width());
        ret = t.ite(t.lor(t.eq(size, zero), t.eq(count, zero)), zero,
                    t.ite(t.ule(ret, count), ret, count));
      }
      enc.bind(&c, ret);
    }
    return guard;
  }

  // Whether glibc's syslog or vsyslog, bodyless at c, gets past its check of
  // the priority against the mask setlogmask set (models/libc.c), which it
  // makes before reading the format: LOG_MASK(LOG_PRI(pri)) & mask. Without
  // a call to setlogmask every priority is allowed; other calls are true.
  Term logged(const CallBase &c, memory::State &st) {
    const Function *f = ir::calledFunction(c);
    const GlobalVariable *g = c.getModule()->getNamedGlobal("__vereda_log_mask");
    if (!g || !f || !f->isDeclaration() ||
        !is_contained<StringRef>({"syslog", "vsyslog"}, f->getName()) || !c.arg_size() ||
        !c.getArgOperand(0)->getType()->isIntegerTy(32))
      return t.boolean(true);
    Term mask = mem.load(st, mem.global(g), g->getValueType());
    Term pri = t.bvand(enc.value(c.getArgOperand(0)), t.bv(7, 32));
    return t.eq(t.extract(t.lshr(mask, pri), 0, 0), t.bv(1, 1));
  }

  // The same locale state serves bodyless and buffered output models.
  Term cLocale(const Module &m, memory::State &st, StringRef category = "__vereda_c_ctype") {
    Term known = t.boolean(!localeUnknown);
    if (const GlobalVariable *g = m.getNamedGlobal(category))
      known = t.land(known, t.lnot(t.eq(mem.load(st, mem.global(g), g->getValueType()),
                                      t.bv(0, 32))));
    return known;
  }

  // Whether a wide conversion can reach the next printf conversion. Known
  // C-locale characters are exact; unresolved input, precision or suffixes
  // keep both outcomes. This models only output failure, not string bounds.
  Term widePrinted(CallBase &c, Value *a, bool string, Term precision,
                   const std::string &tag, memory::State &st) {
    auto unknown = [&] { return enc.fresh(Type::getInt1Ty(c.getContext()), tag + ".wide_ok"); };
    Term cLocale = this->cLocale(*c.getModule(), st);
    // A C-locale wchar outside ASCII and the tag block must fail. A locale may permit
    // it, but can also have failed or selected an incompatible encoding.
    auto nonAscii = [&] {
      return t.isTrue(cLocale) ? t.boolean(false) : t.land(t.lnot(cLocale), unknown());
    };
    // glibc's conversions skip the Unicode tag characters U+E0000..U+E007F:
    // they write nothing and do not fail.
    auto converts = [&](Term ch) {
      return t.lor(t.ule(ch, t.bv(127, ch.width())),
                   t.ule(t.sub(ch, t.bv(0xE0000, ch.width())), t.bv(0x7F, ch.width())));
    };
    if (!string)
      return t.lor(enc.assuming(converts(enc.value(a))), nonAscii());
    uint64_t remaining = UINT64_MAX;
    if (precision) {
      const APInt *v = t.constant(precision);
      if (!v)
        return unknown();
      if (!v->isNegative())
        remaining = v->getZExtValue();
      if (!remaining)
        return t.boolean(true);
    }
    Term p = enc.value(a);
    const APInt *size = t.constant(mem.size(mem.object(p))), *off = t.constant(mem.offset(p));
    if (!size || !off || off->ugt(*size))
      return unknown();
    uint64_t available =
        std::min((*size - *off).udiv(4).getLimitedValue(), memory::Memory::MaxBytes / 4);
    Type *i32 = Type::getInt32Ty(c.getContext());
    // glibc (2.42) converts in pieces of at most 256 bytes, each reading at
    // most one character more than it may write, so no character after the
    // precision's last byte is read. In the C locale an ASCII character
    // writes one byte and a tag character none.
    for (uint64_t i = 0; remaining;) {
      uint64_t limit = std::min<uint64_t>(256, remaining), out = 0;
      for (uint64_t k = 0; k <= limit && out < limit; ++k, ++i) {
        if (i == available)
          return unknown();
        Term ch = mem.load(st, mem.advance(p, t.bv(4 * i, mem.pointerBits())), i32);
        const APInt *v = t.constant(ch);
        if (!v) // what follows is not examined
          return t.lor(t.land(enc.assuming(converts(ch)), unknown()), nonAscii());
        if (v->isZero())
          return t.boolean(true);
        if (v->ule(127))
          ++out;
        else if (v->ult(0xE0000) || v->ugt(0xE007F))
          return nonAscii();
        else if (!t.isTrue(cLocale))
          return unknown();
      }
      // A piece of tag characters alone makes glibc read the byte before its
      // buffer (wcsrtombs.c): printf then aborts or stops the conversion.
      if (!out)
        return unknown();
      remaining -= out;
    }
    return t.boolean(true);
  }

  // The fewest and the most bytes glibc writes, before padding to the field
  // width, for a %p, %s, %ls, %lc or floating conversion of the argument a;
  // none when no bound is known: a string that is not a constant and has no
  // constant precision or known end, a precision that is not a constant, a
  // type the conversion does not take. %p is implementation-defined (C17
  // 7.21.6.1p8): glibc, which the models follow, writes (nil) or 0x and the
  // hex digits, after a sign for the + and space flags. The decimal point is
  // one byte in the C locale and counts as MB_LEN_MAX bytes (16) in any
  // other; so does each thousands separator the grouping flag puts there,
  // a single character in a locale glibc's localedef builds, between groups
  // of at least one digit. With checked set, the string of a %s is checked
  // to end inside its object (stringRead), so it has at most the bytes left
  // in it but one. With scan set, a string that is not a constant ends at
  // the latest at the first character of its object known to be zero in st.
  std::optional<std::pair<uint64_t, uint64_t>>
  conversionLength(char conv, StringRef l, Value *a, Term precision, bool alternate, bool sign,
                   bool grouped, uint64_t ptr, bool cNumeric, bool checked, bool scan,
                   memory::State &st) {
    using Range = std::pair<uint64_t, uint64_t>;
    const APInt *v = precision ? t.constant(precision) : nullptr;
    if (precision && (!v || v->getBitWidth() != 32))
      return std::nullopt;
    // A negative precision counts as none (C17 7.21.6.1p5).
    std::optional<uint64_t> prec;
    if (v && !v->isNegative())
      prec = v->getZExtValue();
    Type *ty = a->getType();
    if (conv == 'p' && l.empty() && !precision && ty->isPointerTy())
      return Range(3, 2 + 2 * ptr + sign);
    // A wide string writes at most its precision in bytes (C17 7.21.6.1p8),
    // and MB_LEN_MAX bytes per character before its null one.
    bool wide = (conv == 's' && l == "l") || conv == 'S';
    if ((conv == 's' && l.empty()) || wide) {
      if (!ty->isPointerTy())
        return std::nullopt;
      StringRef s;
      if (!wide && getConstantStringInfo(a, s)) {
        uint64_t n = std::min<uint64_t>(s.size(), prec.value_or(UINT64_MAX));
        return Range(n, n);
      }
      if (prec)
        return Range(0, *prec);
      Term q = enc.value(a);
      const APInt *size = t.constant(mem.size(mem.object(q)));
      const APInt *off = t.constant(mem.offset(q));
      if (!size || !off || off->uge(*size))
        return std::nullopt;
      // Only for a pointer into a live object, as strlenFunction requires:
      // the bytes of any other say nothing about what printf reads.
      const APInt *obj = t.constant(mem.object(q));
      if (scan && obj && !obj->isZero() && (*size - *off).ule(memory::Memory::MaxBytes) &&
          t.isFalse(dead(q, st))) {
        unsigned bytes = wide ? 4 : 1; // wchar_t on Linux
        Type *ch = Type::getIntNTy(a->getContext(), 8 * bytes);
        for (uint64_t i = 0, e = (*size - *off).getZExtValue() / bytes; i < e; ++i)
          if (t.isTrue(t.eq(enc.assuming(mem.load(
                                st, mem.advance(q, t.bv(i * bytes, mem.pointerBits())), ch)),
                            t.bv(0, 8 * bytes))))
            return Range(0, wide ? 16 * i : i);
      }
      if (checked && !wide)
        return Range(0, (*size - *off).getZExtValue() - 1);
      return std::nullopt;
    }
    if ((conv == 'c' && l == "l") || conv == 'C')
      return Range(0, 16);
    bool extended = ty->isX86_FP80Ty() || ty->isFP128Ty();
    if (!StringRef("fFeEgGaA").contains(conv) ||
        !(ty->isDoubleTy() ? l.empty() || l == "l" : extended && l == "L"))
      return std::nullopt;
    // A sign, then for f the integer digits of the largest value (DBL_MAX
    // has 309, LDBL_MAX 4933), for e one digit and e+ddd (four digits for
    // long double), for g the longer of both styles, for a 0xh and p+dddd
    // (five digits for long double), each with the point and the precision.
    bool hex = conv == 'a' || conv == 'A';
    uint64_t p = prec.value_or(!hex ? 6 : ty->isDoubleTy() ? 13 : ty->isX86_FP80Ty() ? 15 : 28);
    uint64_t radix = cNumeric ? 1 : 16;
    uint64_t point = p || alternate ? radix : 0, exponent = extended ? 6 : 5;
    // The integer digits with a separator after each but the last; %e and
    // %a have one.
    auto digits = [&](uint64_t n) { return grouped && !cNumeric ? n + 16 * (n - 1) : n; };
    switch (conv) {
    case 'f':
    case 'F':
      return Range(1, 1 + digits(extended ? 4933 : 309) + point + p);
    case 'e':
    case 'E':
      return Range(1, 2 + point + p + exponent);
    case 'g':
    case 'G':
      return Range(1, 1 + digits(std::max<uint64_t>(p, 1)) + radix + exponent);
    default:
      return Range(1, 4 + point + p + 1 + exponent);
    }
  }

  // The %n conversions of a printf-family call with the constant format f
  // (C17 7.21.6.1): each stores the number of characters written so far in
  // the integer its argument points to, of the size its length modifier
  // gives, checked as a store. Literal text and %c give an exact count;
  // bounded conversions (integers, and those conversionLength knows) give a
  // range. Integer digits also retain their dependence on the argument.
  // Other lengths stay nondet, as they may pass INT_MAX, where
  // glibc stores -1. A *
  // width or precision takes an argument of its own, and glibc's %m none.
  // With wideOutput set, f is a wide format (wideFormat), and characters
  // written are wide ones.
  Term printed(CallBase &c, StringRef f, const std::string &tag, Term guard,
               memory::State &st, memory::State &input, bool wideOutput = false) {
    unsigned arg = c.getFunctionType()->getNumParams();
    uint64_t ptr = c.getDataLayout().getPointerSize();
    LibFunc lib;
    const Function *callee = c.getCalledFunction();
    bool libc = callee && callee->isDeclaration() &&
                callee->getCallingConv() == CallingConv::C && c.getCallingConv() == CallingConv::C &&
                c.getFunctionType() == callee->getFunctionType() &&
                callee->getReturnType()->isIntegerTy(32) &&
                (wideOutput || statics.tlii.getLibFunc(*callee, lib));
    Term reached = t.land(guard, logged(c, input));
    // Whether every character converted so far, from wide to multibyte or
    // back, is ASCII: another may fail, and the call then ends there.
    Term sure = t.boolean(true);
    SmallVector<std::tuple<Value *, bool, Term>, 2> wide;
    std::optional<uint64_t> count = 0;
    std::optional<uint64_t> upper = 0;
    uint64_t lower = 0;
    constexpr uint64_t limit = uint64_t(INT_MAX) + 1;
    Term boundedCount;
    Term exactCount = t.bv(0, 64);
    bool boundedOutput = false;
    // The numeric locale chooses the decimal point and the separators of
    // the grouping flag; the C locale has a one-byte point and no separator.
    bool cNumeric = t.isTrue(cLocale(*c.getModule(), input, "__vereda_c_numeric"));
    bool cMessages = t.isTrue(cLocale(*c.getModule(), input, "__vereda_c_messages"));
    auto length = [&](uint64_t lo, std::optional<uint64_t> hi, Term exact = {}) {
      if (!exact && hi && lo == *hi)
        exact = t.bv(lo, 32);
      exactCount = exactCount && exact
                       ? t.add(exactCount, enc.resize(exact, 64, false))
                       : Term();
      lower = std::min(limit, lower + lo);
      upper = upper && hi ? std::optional(std::min(limit, *upper + *hi)) : std::nullopt;
      boundedCount = {};
    };
    for (size_t i = 0; i < f.size(); ++i) {
      if (f[i] != '%' || i + 1 == f.size() || f[++i] == '%') {
        if (count)
          ++*count;
        length(1, 1);
        continue;
      }
      auto position = formatPosition(f, i);
      bool grouped = false, localizedDigits = false, alternate = false,
           sign = false;
      for (; i < f.size() && StringRef("-+ #0'I").contains(f[i]); ++i)
        grouped |= f[i] == '\'', localizedDigits |= f[i] == 'I',
            alternate |= f[i] == '#', sign |= f[i] == '+' || f[i] == ' ';
      bool star = i < f.size() && f[i] == '*';
      std::optional<uint64_t> fieldWidth;
      Term field;
      unsigned widthArg = arg;
      if (star) {
        size_t afterStar = i + 1;
        auto at = formatPosition(f, afterStar);
        widthArg = at ? c.getFunctionType()->getNumParams() + *at - 1 : arg++;
        i = afterStar;
      }
      if (star && widthArg < c.arg_size() &&
          c.getArgOperand(widthArg)->getType()->isIntegerTy(32)) {
        Term value = enc.value(c.getArgOperand(widthArg));
        field =
            t.ite(t.slt(value, t.bv(0, 32)), t.sub(t.bv(0, 32), value), value);
        if (const APInt *v = t.constant(value)) {
          int64_t w = v->getSExtValue();
          fieldWidth = w < 0 ? uint64_t(-w) : uint64_t(w);
        }
      }
      uint64_t width = 0, boundedWidth = 0;
      for (; i < f.size() && isDigit(f[i]); ++i) {
        width = width * 10 + (f[i] - '0');
        boundedWidth = std::min(limit, boundedWidth * 10 + (f[i] - '0'));
      }
      if (!star && boundedWidth > INT_MAX) {
        reached = t.boolean(false); // glibc rejects an overflowing decimal
                                    // field during parsing.
        break;
      }
      if (!star)
        fieldWidth = boundedWidth;
      if (fieldWidth)
        field = t.bv(*fieldWidth, 32);
      Term precision;
      if (i < f.size() && f[i] == '.') {
        ++i;
        if (i < f.size() && f[i] == '*') {
          ++i;
          auto at = formatPosition(f, i);
          unsigned precisionArg =
              at ? c.getFunctionType()->getNumParams() + *at - 1 : arg++;
          if (precisionArg < c.arg_size())
            precision = enc.value(c.getArgOperand(precisionArg));
        } else {
          uint64_t digits = 0;
          for (; i < f.size() && isDigit(f[i]); ++i)
            digits = std::min<uint64_t>(limit, digits * 10 + (f[i] - '0'));
          if (digits > INT_MAX) {
            reached = t.boolean(false);
            break;
          }
          precision = t.bv(digits, 32);
        }
      }
      size_t from = i;
      for (; i < f.size() && StringRef("hljztLq").contains(f[i]); ++i)
        ;
      if (i == f.size())
        break;
      StringRef l = f.slice(from, i);
      if (f[i] == 'm') {
        // glibc writes strerror(errno) as %s would. The C locale leaves it
        // untranslated: at most 49 bytes, "Invalid or incomplete multibyte
        // or wide character" (2.42), and 25 for a number it does not know.
        const APInt *v = precision ? t.constant(precision) : nullptr;
        count.reset();
        if (libc && cMessages && fieldWidth && (!precision || (v && v->getBitWidth() == 32))) {
          uint64_t most = v && !v->isNegative() ? std::min<uint64_t>(49, v->getZExtValue()) : 49;
          length(*fieldWidth, std::max(most, *fieldWidth));
          boundedOutput = true;
        } else {
          length(0, std::nullopt);
        }
        continue;
      }
      unsigned valueArg =
          position ? c.getFunctionType()->getNumParams() + *position - 1
                   : arg++;
      if (valueArg >= c.arg_size())
        break;
      Value *a = c.getArgOperand(valueArg);
      if (f[i] != 'n') {
        // A string is read through its end or its precision. One of the
        // other width than the output is converted on the way.
        bool string = f[i] == 's' || f[i] == 'S', wideArg = l == "l" || f[i] == 'S' || f[i] == 'C';
        bool checked = string && (l.empty() || wideArg) && a->getType()->isPointerTy() &&
                       (!precision || precision.width() == 32);
        if (checked) {
          // swprintf ends once its buffer is full, known here only from the
          // most the conversions before this one may have written.
          Term certain = sure;
          if (wideOutput && callee && callee->getName() == "swprintf") {
            Term room = enc.value(c.getArgOperand(1));
            certain = upper ? t.land(sure, t.ugt(room, t.bv(*upper, room.width())))
                            : t.boolean(false);
          }
          stringRead(c, t.land(guard, reached), enc.value(a), input,
                     {.precision = precision, .first = true, .unit = wideArg ? 4u : 1u,
                      .converts = wideArg != wideOutput, .sure = &certain});
          sure = t.land(sure, certain);
        } else if (f[i] != 's' && f[i] != 'S' && !wideOutput && wideArg &&
                   (f[i] == 'c' || f[i] == 'C') && a->getType()->isIntegerTy(32)) {
          sure = t.land(sure, t.ule(enc.value(a), t.bv(127, 32)));
        }
        // Whether stringRead checks that the string ends inside its object,
        // or makes the run incomplete where it cannot (unchecked).
        checked &= accessChecked();
        // Examined at the next %n, so none after the last.
        if (!wideOutput && wideArg && (string || f[i] == 'c' || f[i] == 'C'))
          wide.push_back({a, f[i] == 's' || f[i] == 'S', precision});
        if (f[i] == 'c' && l.empty() && !star && count)
          *count += std::max<uint64_t>(width, 1);
        else
          count.reset();
        if (f[i] == 'c' && l.empty() && field) {
          Term n = t.ite(t.ult(field, t.bv(1, 32)), t.bv(1, 32), field);
          length(std::max<uint64_t>(fieldWidth.value_or(0), 1),
                 std::max<uint64_t>(fieldWidth.value_or(limit), 1), n);
          boundedOutput = true;
        } else if (libc && StringRef("diuoxX").contains(f[i]) &&
                   a->getType()->isIntegerTy() && (ptr == 4 || ptr == 8) &&
                   field &&
                   (l.empty() || l == "hh" || l == "h" || l == "l" ||
                    l == "ll" || l == "q" || l == "j" || l == "z" ||
                    l == "t")) {
          const APInt *v = precision ? t.constant(precision) : nullptr;
          if (precision && precision.width() != 32) {
            length(0, std::nullopt);
          } else {
            uint64_t prec = !precision || (v && v->isNegative()) ? 1
                            : v ? v->getZExtValue()
                                : INT_MAX;
            Term precValue = !precision ? t.bv(1, 32)
                                        : t.ite(t.slt(precision, t.bv(0, 32)),
                                                t.bv(1, 32), precision);
            unsigned bits = l == "hh" ? 8 : l == "h" ? 16
                            : l == "ll" || l == "q" || l == "j" ? 64
                            : l.empty() ? 32 : 8 * ptr;
            bool decimal = StringRef("diu").contains(f[i]);
            uint64_t digits = decimal ? bits == 8 ? 3 : bits == 16 ? 5 : bits == 32 ? 10 : 20
                              : f[i] == 'o' ? (bits + 2) / 3 : (bits + 3) / 4;
            uint64_t prefix = f[i] == 'd' || f[i] == 'i' ? 1
                              : alternate ? f[i] == 'o' ? 1 : 2 : 0;
            uint64_t lo = prec || (alternate && f[i] == 'o') ? 1 : 0;
            // Outside the C locale the grouping flag puts a separator of at
            // most MB_LEN_MAX bytes after each digit but the last, as in
            // conversionLength.
            uint64_t most = std::max(digits, prec);
            if (localizedDigits && !cNumeric)
              most *= 16; // One multibyte alternative digit, at most MB_LEN_MAX
                          // bytes.
            if (grouped && !cNumeric)
              most += 16 * (most - 1);
            Term exact;
            // Count digits with comparisons against powers of the radix.
            // This retains the argument's relation to the path condition,
            // including an induction hypothesis, without unrolling division.
            Term value = enc.value(a);
            if (((!grouped && !localizedDigits) || cNumeric) &&
                value.width() >= bits) {
              if (value.width() > bits)
                value = t.extract(value, bits - 1, 0);
              Term zero = t.bv(0, bits);
              Term negative = t.slt(value, zero);
              bool signedDecimal = f[i] == 'd' || f[i] == 'i';
              Term magnitude = signedDecimal ? t.ite(negative, t.sub(zero, value), value) : value;
              Term nonzero = t.lnot(t.eq(magnitude, zero));
              exact = t.bv(1, 32);
              uint64_t radix = decimal ? 10 : f[i] == 'o' ? 8 : 16;
              uint64_t max = bits == 64 ? UINT64_MAX : (uint64_t(1) << bits) - 1;
              for (uint64_t power = radix; power <= max;) {
                exact = t.add(exact, t.ite(t.uge(magnitude, t.bv(power, bits)),
                                         t.bv(1, 32), t.bv(0, 32)));
                if (power > max / radix)
                  break;
                power *= radix;
              }
              exact =
                  t.ite(t.land(t.eq(precValue, t.bv(0, 32)), t.lnot(nonzero)),
                        t.bv(0, 32), exact);
              if (alternate && f[i] == 'o') {
                // # supplies a leading zero unless precision already does;
                // even zero with precision zero still writes one zero.
                exact = t.ite(nonzero, t.add(exact, t.bv(1, 32)), t.bv(1, 32));
              }
              exact = t.ite(t.ult(exact, precValue), precValue, exact);
              if (signedDecimal)
                exact = t.add(exact, t.ite(sign ? t.boolean(true) : negative,
                                          t.bv(1, 32), t.bv(0, 32)));
              else if (alternate && (f[i] == 'x' || f[i] == 'X'))
                exact = t.add(exact, t.ite(nonzero, t.bv(2, 32), t.bv(0, 32)));
              exact = t.ite(t.ult(exact, field), field, exact);
            }
            length(std::max(lo, fieldWidth.value_or(0)),
                   std::max(fieldWidth.value_or(limit), most + prefix), exact);
            boundedOutput = true;
          }
        } else if (libc && !wideOutput && f[i] == 's' && l.empty() && wide.empty() &&
                   a->getType()->isPointerTy() && field) {
          auto bytes = stringBytes(c.getContext(), enc.value(a), input,
                                   UINT64_MAX, MaxStringRead);
          Term size;
          if (bytes && bytes->terminated) {
            size = t.bv(bytes->bytes.size(), 32);
            for (size_t j = bytes->bytes.size(); j-- > 0;)
              size = t.ite(t.eq(bytes->bytes[j], t.bv(0, 8)), t.bv(j, 32), size);
            if (precision)
              size = t.ite(
                  t.land(t.sge(precision, t.bv(0, 32)), t.ult(precision, size)),
                  precision, size);
            size = t.ite(t.ult(size, field), field, size);
          }
          auto range =
              conversionLength(f[i], l, a, precision, alternate, sign, grouped,
                               ptr, cNumeric, checked, f.substr(i).contains('%'), input);
          length(fieldWidth.value_or(0),
                 range ? std::optional(std::max(range->second,
                                                fieldWidth.value_or(limit)))
                       : std::nullopt,
                 size);
          boundedOutput = true;
        } else if (auto n = libc && fieldWidth && !(wideOutput && string)
                                ? conversionLength(
                                      f[i], l, a, precision, alternate, sign,
                                      grouped, ptr, cNumeric, checked,
                                      f.substr(i).contains('%'), input)
                                : std::nullopt) {
          length(std::max(n->first, *fieldWidth), std::max(n->second, *fieldWidth));
          boundedOutput = true;
        } else {
          length(0, std::nullopt);
        }
        continue;
      }
      for (auto [w, string, precision] : wide)
        reached = t.land(reached, widePrinted(c, w, string, precision, tag, input));
      wide.clear();
      if (!count && (exactCount || (upper && *upper <= INT_MAX)) &&
          boundedOutput) {
        // A stream error can stop before %n, leaving even an initially
        // negative target unchanged. Do not lose that path when bounding it.
        reached = t.land(reached, enc.fresh(Type::getInt1Ty(c.getContext()), tag + ".output_ok"));
        boundedOutput = false;
      }
      if (t.isFalse(reached))
        break;
      if (!a->getType()->isPointerTy()) // undefined behaviour, not checked
        continue;
      uint64_t n = l == "hh" ? 1 : l == "h" ? 2 : l == "ll" || l == "L" || l == "q" || l == "j" ? 8
                 : l.empty() ? 4 : ptr; // l, z and t: the pointer width on Linux
      Type *ty = Type::getIntNTy(c.getContext(), 8 * n);
      Term p = enc.value(a);
      storeChecks(c, t.land(guard, reached), p, n, st);
      // A count too large for the integer wraps, as glibc stores it. Preserve
      // the incoming bytes on paths where an earlier conversion failed.
      Term value;
      if (count) {
        value = *count > INT_MAX
                    ? t.bv(-1, 8 * n)
                    : t.bv(APInt(8 * n, *count, false, /*implicitTrunc=*/true));
      } else if (exactCount) {
        // glibc's buffer-done operation reports an overflowing count as -1;
        // %n stores that signed count, including through longer destinations.
        value = t.ite(t.ugt(exactCount, t.bv(INT_MAX, 64)), t.bv(-1, 8 * n),
                      enc.resize(exactCount, 8 * n, false));
      } else if (upper && *upper <= INT_MAX) {
        if (!boundedCount) {
          boundedCount = enc.fresh(Type::getInt32Ty(c.getContext()), tag);
          t.addConstraint(t.land(t.uge(boundedCount, t.bv(lower, 32)),
                                t.ule(boundedCount, t.bv(*upper, 32))));
        }
        value = n < 4 ? t.extract(boundedCount, 8 * n - 1, 0)
                     : n > 4 ? t.zext(boundedCount, 8 * n - 32) : boundedCount;
        exactCount = t.zext(boundedCount, 32);
      } else {
        value = enc.fresh(ty, tag);
      }
      memory::State written = st, writtenInput = input;
      mem.store(written, p, value, ty);
      mem.store(writtenInput, p, value, ty);
      st = mem.ite(reached, written, st);
      input = mem.ite(reached, writtenInput, input);
    }
    if (c.getType()->isVoidTy() || wideOutput)
      return {};
    Term result = enc.fresh(c.getType(), tag + ".result", true);
    // Stream failure must have a negative return, including a failure before
    // a %n store. Successful output shares the count used by every %n.
    if (exactCount) {
      Term ok = t.land(reached, t.ule(exactCount, t.bv(INT_MAX, 64)));
      ok = t.land(
          ok, enc.fresh(Type::getInt1Ty(c.getContext()), tag + ".complete"));
      result = t.ite(ok, enc.resize(exactCount, 32, false), t.bv(-1, 32));
    } else {
      t.addConstraint(
          t.lor(t.lnot(guard), t.lor(reached, t.slt(result, t.bv(0, 32)))));
    }
    return result;
  }

  // A finite destination lets integer buffered output be encoded byte by
  // byte without unwinding the formatter's implementation loops. The field
  // lengths remain symbolic; the object's extent bounds only actual stores.
  // Other conversions continue through the C model.
  std::optional<Term> bufferedIntegers(CallBase &c, StringRef name, Term guard,
                                       memory::State &st) {
    if (name != "snprintf" && name != "sprintf")
      return std::nullopt;
    unsigned fixed = name == "snprintf" ? 3 : 2;
    if (c.arg_size() < fixed)
      return std::nullopt;
    StringRef f;
    if (!getConstantStringInfo(c.getArgOperand(fixed - 1), f))
      return std::nullopt;
    // Validate before making any effects. Reuse printf's argument grammar.
    unsigned need = 0;
    auto fieldFits = [&](size_t &i) {
      uint64_t value = 0;
      for (; i < f.size() && isDigit(f[i]); ++i) {
        if (value > (uint64_t(INT_MAX) - (f[i] - '0')) / 10)
          return false;
        value = value * 10 + f[i] - '0';
      }
      return true;
    };
    for (size_t i = 0; i < f.size(); ++i) {
      if (f[i] != '%')
        continue;
      if (++i == f.size())
        return std::nullopt;
      if (f[i] == '%')
        continue;
      formatPosition(f, i);
      while (i < f.size() && StringRef("-+ #0").contains(f[i]))
        ++i;
      if (i < f.size() && f[i] == '*') {
        ++need;
        ++i;
        formatPosition(f, i);
      }
      if (!fieldFits(i))
        return std::nullopt;
      if (i < f.size() && f[i] == '.') {
        ++i;
        if (i < f.size() && f[i] == '*') {
          ++need;
          ++i;
          formatPosition(f, i);
        }
        if (!fieldFits(i))
          return std::nullopt;
      }
      size_t lengthStart = i;
      while (i < f.size() && StringRef("hljztq").contains(f[i]))
        ++i;
      if (i < f.size() && f[i] == 'c' && i != lengthStart)
        return std::nullopt;
      if (i == f.size() || !StringRef("diuoxXnc").contains(f[i]))
        return std::nullopt;
      ++need;
    }
    if (auto actual = formatArguments(f, false))
      need = *actual;
    if (c.arg_size() - fixed < need)
      return std::nullopt; // The C model retains the missing-argument check.
    Term dest = enc.value(c.getArgOperand(0));
    const APInt *size = t.constant(mem.size(mem.object(dest))),
                *off = t.constant(mem.offset(dest));
    // A historical destination has no single extent. snprintf's own
    // bound covers all its stores even when the pointer also has concrete
    // alternatives. Never read summary bytes back for the inverse cache.
    bool historical = opts.induction && mem.hasHistory() && !t.isFalse(mem.historical(dest));
    uint64_t room;
    if (historical) {
      const APInt *bound = fixed == 3 ? t.constant(enc.value(c.getArgOperand(1))) : nullptr;
      if (!bound || bound->ugt(memory::Memory::MaxBytes))
        return std::nullopt;
      room = bound->getZExtValue();
    } else {
      if (!size || !off || off->ugt(*size) ||
          (*size - *off).ugt(memory::Memory::MaxBytes))
        return std::nullopt;
      room = (*size - *off).getZExtValue();
    }
    // The byte summary replaces the model's format loads as well as its
    // stores, so retain the format's terminator and initialization checks.
    stringRead(c, guard, enc.value(c.getArgOperand(fixed - 1)), st, {});
    unsigned w = mem.pointerBits(), arg = fixed;
    Type *i8 = Type::getInt8Ty(c.getContext());
    Term zero = t.bv(0, 64), one = t.bv(1, 64), len = zero;
    Term n = fixed == 3 ? enc.resize(enc.value(c.getArgOperand(1)), 64, false)
                        : t.bv(w == 32 ? UINT32_MAX : UINT64_MAX, 64);
    Term hasBuffer = t.lnot(t.eq(n, zero));
    Term cap = t.ite(hasBuffer, t.sub(n, one), zero);
    Term active = guard;
    auto maximum = [&](Term a, Term b) { return t.ite(t.ult(a, b), b, a); };
    auto minimum = [&](Term a, Term b) { return t.ite(t.ult(a, b), a, b); };
    // An item of the format, a literal byte or a whole conversion with its
    // padding, starts at least `first` bytes into the text and ends at most
    // `most` bytes into it on this path, so it can only store between them.
    // After an item of unknown length the text's length may wrap, so every
    // byte up to `limit` stays reachable.
    auto known = [&](const Term &v) { return enc.known(enc.facts, v); };
    uint64_t first = 0, least = 0, most = 0, limit = room;
    if (auto r = t.range(enc.assuming(n), known))
      limit = std::min(limit, r->hi);
    auto item = [&](Term size) {
      auto r = t.range(enc.assuming(size), known);
      first = least;
      least = SaturatingAdd(least, r ? r->lo : 0);
      most = SaturatingAdd(most, r ? r->hi : UINT64_MAX);
      if (most == UINT64_MAX)
        first = least = 0;
    };
    auto append = [&](Term count, auto character) {
      Term end = t.add(len, count);
      Term writesBytes =
          t.land(active, t.land(t.ult(len, cap), t.lnot(t.eq(count, zero))));
      storeChecks(c, writesBytes, mem.advance(dest, enc.resize(len, w, false)),
                  1, st);
      // The first and last byte cover the contiguous store range. Use the
      // ordinary store check so its property identity and diagnostic survive
      // replacing the C formatter's loop with this summary.
      Term last = t.sub(minimum(cap, end), one);
      storeChecks(c, writesBytes,
                  mem.advance(dest, enc.resize(last, w, false)), 1, st);
      for (uint64_t k = first; k < std::min(most, limit); ++k) {
        Term index = t.bv(k, 64);
        Term touched = t.land(
            active, t.land(t.ult(index, cap),
                           t.land(t.uge(index, len), t.ult(index, end))));
        if (t.isFalse(touched))
          continue;
        memory::State written = st;
        mem.store(written, mem.advance(dest, t.bv(k, w)),
                  character(t.sub(index, len)), i8);
        st = mem.ite(touched, written, st);
      }
      len = end;
    };
    auto repeat = [&](Term count, char ch) {
      append(count, [&](Term) { return t.bv((unsigned char)ch, 8); });
    };
    auto argument = [&](std::optional<unsigned> position = std::nullopt) {
      unsigned index = position ? fixed + *position - 1 : arg++;
      return enc.value(c.getArgOperand(index));
    };
    auto decimal = [&](size_t &i) {
      uint64_t result = 0;
      for (; i < f.size() && isDigit(f[i]); ++i) {
        assert(result <= (uint64_t(INT_MAX) - (f[i] - '0')) / 10 &&
               "field checked before effects");
        result = result * 10 + f[i] - '0';
      }
      return t.bv(result, 64);
    };
    for (size_t i = 0; i < f.size(); ++i) {
      if (f[i] != '%' || f[++i] == '%') {
        item(one);
        repeat(one, f[i]);
        continue;
      }
      auto position = formatPosition(f, i);
      bool plus = false, space = false, alternate = false, zeroFill = false;
      Term left = t.boolean(false);
      while (StringRef("-+ #0").contains(f[i])) {
        if (f[i] == '-')
          left = t.boolean(true);
        plus |= f[i] == '+';
        space |= f[i] == ' ';
        alternate |= f[i] == '#';
        zeroFill |= f[i] == '0';
        ++i;
      }
      Term width;
      if (f[i] == '*') {
        ++i;
        auto at = formatPosition(f, i);
        Term v = enc.resize(argument(at), 64, true), negative = t.slt(v, zero);
        left = t.lor(left, negative);
        width = t.ite(negative, t.sub(zero, v), v);
      } else
        width = decimal(i);
      Term precision = one, specified = t.boolean(false);
      if (f[i] == '.') {
        ++i;
        if (f[i] == '*') {
          ++i;
          auto at = formatPosition(f, i);
          Term v = enc.resize(argument(at), 64, true);
          specified = t.sge(v, zero);
          precision = t.ite(specified, v, one);
        } else {
          precision = decimal(i);
          specified = t.boolean(true);
        }
      }
      size_t from = i;
      while (StringRef("hljztq").contains(f[i]))
        ++i;
      StringRef l = f.slice(from, i);
      char cv = f[i];
      unsigned bits = l == "hh"                           ? 8
                      : l == "h"                          ? 16
                      : l == "ll" || l == "q" || l == "j" ? 64
                      : l.empty()                         ? 32
                                                          : w;
      Value *a = c.getArgOperand(position ? fixed + *position - 1 : arg++);
      if (cv == 'n') {
        if (!a->getType()->isPointerTy())
          throw Unsupported("nonpointer buffered count argument");
        Term p = enc.value(a);
        storeChecks(c, active, p, bits / 8, st);
        memory::State written = st;
        Term count = t.ite(t.ugt(len, t.bv(INT_MAX, 64)), t.bv(-1, bits),
                           enc.resize(len, bits, false));
        mem.store(written, p, count, Type::getIntNTy(c.getContext(), bits));
        st = mem.ite(active, written, st);
        continue;
      }
      if (!a->getType()->isIntegerTy())
        throw Unsupported("noninteger buffered conversion argument");
      Term v = enc.resize(enc.value(a), bits, false);
      bool signedDecimal = cv == 'd' || cv == 'i';
      Term negative = signedDecimal ? enc.assuming(t.slt(v, t.bv(0, bits)))
                                    : t.boolean(false);
      Term magnitude = t.ite(negative, t.sub(t.bv(0, bits), v), v);
      unsigned radix = cv == 'o' ? 8 : cv == 'x' || cv == 'X' ? 16 : 10;
      Term nd = one, nonzero = t.lnot(t.eq(magnitude, t.bv(0, bits)));
      SmallVector<uint64_t, 24> powers{1};
      uint64_t max = bits == 64 ? UINT64_MAX : (uint64_t(1) << bits) - 1;
      for (uint64_t power = radix; power <= max;) {
        powers.push_back(power);
        nd = t.ite(enc.assuming(t.given(t.uge(magnitude, t.bv(power, bits)),
                                          guard, true)),
                   t.bv(powers.size(), 64), nd);
        if (power > max / radix)
          break;
        power *= radix;
      }
      nd = t.ite(t.land(t.eq(precision, zero), t.lnot(nonzero)), zero, nd);
      Term digits = maximum(nd, precision);
      if (alternate && cv == 'o')
        digits = maximum(digits, t.ite(nonzero, t.add(nd, one), one));
      Term sign =
          signedDecimal
              ? t.ite(plus || space ? t.boolean(true) : negative, one, zero)
              : zero;
      Term prefix = alternate && (cv == 'x' || cv == 'X')
                        ? t.ite(nonzero, t.bv(2, 64), zero)
                        : zero;
      Term text = t.add(t.add(digits, sign), prefix);
      Term total = maximum(width, text), fill = t.sub(total, text);
      Term padZeros =
          t.land(t.boolean(zeroFill), t.land(t.lnot(left), t.lnot(specified)));
      if (cv == 'c') {
        if (!l.empty())
          throw Unsupported("wide buffered character conversion");
        Term total = maximum(width, one), fill = t.sub(total, one);
        item(total);
        repeat(t.ite(left, zero, fill), ' ');
        append(one, [&](Term) { return enc.resize(enc.value(a), 8, false); });
        repeat(t.ite(left, fill, zero), ' ');
        continue;
      }
      item(total);
      repeat(t.ite(t.lor(left, padZeros), zero, fill), ' ');
      append(sign, [&](Term) {
        return t.ite(negative, t.bv('-', 8), t.bv(plus ? '+' : ' ', 8));
      });
      append(prefix, [&](Term at) {
        return t.ite(t.eq(at, zero), t.bv('0', 8), t.bv(cv, 8));
      });
      repeat(t.add(t.sub(digits, nd), t.ite(padZeros, fill, zero)), '0');
      SmallVector<Term, 24> digitValues;
      // Split decimal uint64 values at 10^9, as the C model does. Keeping
      // the digit divisions at 32 bits avoids a chain of wide divisions.
      Term quotient = magnitude, middle, top;
      if (bits == 64 && radix == 10) {
        Term high = t.udiv(magnitude, t.bv(1000000000, 64));
        top = t.udiv(magnitude, t.bv(1000000000000000000ULL, 64));
        middle =
            t.extract(t.sub(high, t.mul(top, t.bv(1000000000, 64))), 31, 0);
        quotient = t.extract(
            t.sub(magnitude, t.mul(high, t.bv(1000000000, 64))), 31, 0);
        top = t.extract(top, 31, 0);
      }
      for (size_t k = 0; k < powers.size(); ++k) {
        if (middle && k == 9)
          quotient = middle;
        if (top && k == 18)
          quotient = top;
        digitValues.push_back(enc.resize(
            t.urem(quotient, t.bv(radix, quotient.width())), bits, false));
        quotient = t.udiv(quotient, t.bv(radix, quotient.width()));
      }
      append(nd, [&](Term at) {
        Term exponent = t.sub(t.sub(nd, one), at), digit = t.bv(0, bits);
        for (auto [k, value] : enumerate(digitValues))
          digit = t.ite(t.eq(exponent, t.bv(k, 64)), value, digit);
        Term d = enc.resize(digit, 8, false);
        return t.ite(t.ult(d, t.bv(10, 8)), t.add(d, t.bv('0', 8)),
                     t.add(d, t.bv((cv == 'X' ? 'A' : 'a') - 10, 8)));
      });
      repeat(t.ite(left, fill, zero), ' ');
    }
    Term end = minimum(cap, len), touched = t.land(active, hasBuffer);
    Term p = mem.advance(dest, enc.resize(end, w, false));
    storeChecks(c, touched, p, 1, st);
    memory::State written = st;
    mem.store(written, p, t.bv(0, 8), i8);
    st = mem.ite(touched, written, st);
    if (errnoObject) {
      memory::State overflowed = st;
      mem.store(overflowed, enc.value(errnoObject), t.bv(EOVERFLOW, 32),
                errnoObject->getValueType());
      st =
          mem.ite(t.land(guard, t.ugt(len, t.bv(INT_MAX, 64))), overflowed, st);
    }
    enc.bind(&c, t.ite(t.land(t.ule(len, t.bv(INT_MAX, 64)), active),
                       enc.resize(len, 32, false), t.bv(-1, 32)));
    // Remember a complete single integer's inverse conversion. A later
    // sscanf can use the original value without rediscovering the decimal
    // division identities in the solver. Match every byte, not the address:
    // writes, aliases, merged paths and loop havoc invalidate this fact.
    if (!historical && is_contained<StringRef>(
            {"%d", "%i", "%u", "%ld", "%lu", "%lld", "%llu"}, f) &&
        c.arg_size() == fixed + 1) {
      Term value = enc.value(c.getArgOperand(fixed));
      unsigned bits = f.size() == 2 ? 32 : f.size() == 3 ? w : 64;
      uint64_t most = bits == 32 ? 12 : 21;
      if (value.width() >= bits && room >= most &&
          t.isTrue(
              enc.assuming(t.given(t.uge(n, t.bv(most, 64)), guard, true)))) {
        IntegerText text{
            std::string(f), enc.resize(value, bits, false), active, {}};
        for (uint64_t j = 0; j < room; ++j)
          text.bytes.push_back(mem.load(st, mem.advance(dest, t.bv(j, w)), i8));
        integerTexts.push_back(std::move(text));
      }
    }
    return guard;
  }

  // Integer and narrow character sscanf conversions read the actual bytes.
  // The finite object supplies the loop bound; neither the value nor its decimal length
  // is guessed. Cursor, matching failure, EOF and assignment suppression are
  // shared across conversions, including literals and %n.
  std::optional<Term> scanString(CallBase &c, StringRef f, StringRef name,
                                 Term guard, memory::State &st) {
    if (!name.ends_with("sscanf"))
      return std::nullopt;
    // Eligibility is decided before any conversion writes memory or emits
    // checks. Calls outside this grammar keep the established havoc model.
    bool complete;
    auto items = conversions(f, &complete);
    if (!complete)
      return std::nullopt;
    for (const Conversion &cv : items)
      if (cv.alloc || !StringRef("diuoxXncs[").contains(cv.conv) ||
          (StringRef("cs[").contains(cv.conv) && !cv.length.empty())) {
        return std::nullopt;
      }
    Term source = enc.value(c.getArgOperand(0));
    if (c.arg_size() == 3 && c.getArgOperand(2)->getType()->isPointerTy()) {
      const APInt *size = t.constant(mem.size(mem.object(source))),
                  *off = t.constant(mem.offset(source));
      if (size && off && off->ule(*size)) {
        for (const IntegerText &text : llvm::reverse(integerTexts)) {
          if (text.format != f || (*size - *off) != text.bytes.size() ||
              !t.isTrue(enc.assuming(t.given(text.guard, guard, true))))
            continue;
          bool same = true;
          for (auto [j, b] : enumerate(text.bytes))
            if (!t.isTrue(t.eq(
                    b, mem.load(st,
                                mem.advance(source, t.bv(j, mem.pointerBits())),
                                Type::getInt8Ty(c.getContext()))))) {
              same = false;
              break;
            }
          if (!same)
            continue;
          Term dest = enc.value(c.getArgOperand(2));
          storeChecks(c, guard, dest, text.value.width() / 8, st);
          memory::State written = st;
          mem.store(written, dest, text.value,
                    Type::getIntNTy(c.getContext(), text.value.width()));
          st = mem.ite(guard, written, st);
          enc.bind(&c, t.bv(1, 32));
          return guard;
        }
      }
    }
    source = enc.assuming(t.given(source, guard, true));
    auto input = stringBytes(c.getContext(), source, st, MaxStringRead, UINT64_MAX);
    if (!input) {
      // A symbolic suffix can end at different indices on different paths.
      // Require an actual zero inside the object on every path into the call.
      auto *obj = t.constant(mem.object(source));
      if (!obj || obj->isZero())
        return std::nullopt;
      Term size = mem.size(mem.object(source)), off = mem.offset(source);
      auto known = [&](const Term &x) { return enc.known(enc.facts, x); };
      auto sizes = t.range(size, known), offsets = t.range(off, known);
      if (!sizes || !offsets || offsets->lo >= sizes->hi ||
          sizes->hi - offsets->lo > MaxStringRead)
        return std::nullopt;
      input.emplace();
      input->room = sizes->hi - offsets->lo;
      Term room = t.sub(size, off), found = t.boolean(false);
      Type *i8 = Type::getInt8Ty(c.getContext());
      for (uint64_t j = 0; j < input->room; ++j) {
        Term at = t.bv(j, mem.pointerBits());
        Term ch = enc.assuming(mem.load(st, mem.advance(source, at), i8));
        input->bytes.push_back(ch);
        found = t.lor(found, t.land(t.ult(at, room), t.eq(ch, t.bv(0, 8))));
        if (t.isTrue(found))
          break;
      }
      Term terminated = t.land(t.ult(off, size), found);
      input->terminated = unreachable(t.land(guard, t.lnot(terminated)));
    } else if (!input->terminated) {
      // The end may be at an index the program chose, as after b[n] = 0.
      Term found = t.boolean(false);
      for (Term b : input->bytes)
        found = t.lor(found, t.eq(b, t.bv(0, 8)));
      input->terminated = unreachable(t.land(guard, t.lnot(found)));
    }
    if (!input->terminated)
      return std::nullopt;
    // The end of an argument's block is the walk's choice (MaxArgBytes), not
    // the program's: unless a zero comes earlier, nothing the program has
    // says where the spaces and digits of a number may stop.
    bool integers = any_of(items, [](const Conversion &cv) {
      return StringRef("diuoxX").contains(cv.conv);
    });
    if (integers && input->bytes.size() == input->room &&
        is_contained(argumentBlocks, mem.object(source)))
      return std::nullopt;
    for (Term &b : input->bytes)
      b = enc.assuming(t.given(b, guard, true));
    // A cursor counts at most twice the bytes, so it needs few bits: each
    // position compared costs the solver one comparison of that width.
    unsigned w = mem.pointerBits(), arg = c.getFunctionType()->getNumParams();
    unsigned cursor = Log2_64(input->bytes.size()) + 2;
    Term pos = t.bv(0, cursor), active = t.boolean(true), assigned = t.bv(0, 32);
    Term eof = t.boolean(false);
    auto number = [&](uint64_t n) { return t.bv(n, cursor); };
    // The byte k past at. Every k shares the comparisons with at.
    auto byte = [&](Term at, uint64_t k = 0) {
      Term ch = t.bv(0, 8);
      for (auto [i, b] : enumerate(drop_begin(input->bytes, k)))
        ch = t.ite(t.eq(at, number(i)), b, ch);
      return ch;
    };
    auto is = [&](Term ch, char c) {
      return t.eq(ch, t.bv((unsigned char)c, 8));
    };
    auto space = [&](Term ch) {
      return t.lor(is(ch, ' '),
                   t.land(t.uge(ch, t.bv(9, 8)), t.ule(ch, t.bv(13, 8))));
    };
    // Whether a field of this width that began at begin reaches position at.
    auto within = [&](Term at, Term begin, uint64_t width) {
      return width && width < input->bytes.size()
                 ? t.ult(t.sub(at, begin), number(width))
                 : t.boolean(true);
    };
    // The position after the characters from start on that match. Each source
    // position is looked at once: a run begins only at start, so a mismatch
    // never restarts it farther along. A sign and a base prefix before start
    // count against the field's width.
    auto run = [&](Term start, Term begin, uint64_t width,
                   function_ref<Term(Term)> matches) {
      Term end = start, reading = t.boolean(false);
      for (auto [j, ch] : enumerate(input->bytes)) {
        Term match = t.land(matches(ch), within(number(j), begin, width));
        reading = t.land(t.lor(reading, t.eq(start, number(j))), match);
        end = t.ite(reading, number(j + 1), end);
      }
      return end;
    };
    auto skipSpace = [&] { pos = run(pos, pos, 0, space); };
    auto stop = [&](Term ok, Term empty) {
      eof = t.lor(eof, t.land(active, t.land(t.lnot(ok), empty)));
      active = t.land(active, ok);
    };
    for (size_t i = 0; i < f.size(); ++i) {
      if (isSpace(f[i])) {
        skipSpace();
        continue;
      }
      if (f[i] != '%' || (i + 1 < f.size() && f[i + 1] == '%')) {
        char literal = f[i];
        if (literal == '%') {
          ++i;
          skipSpace(); // %% is a conversion (C17 7.21.6.2p8)
        }
        Term ch = byte(pos);
        stop(is(ch, literal), is(ch, 0));
        pos = t.ite(active, t.add(pos, number(1)), pos);
        continue;
      }
      ++i;
      auto position = formatPosition(f, i);
      if (position)
        arg = c.getFunctionType()->getNumParams() + *position - 1;
      bool suppressed = i < f.size() && f[i] == '*';
      i += suppressed;
      uint64_t width = 0;
      for (; i < f.size() && isDigit(f[i]); ++i)
        width = width > (UINT64_MAX - 9) / 10 ? UINT64_MAX
                                              : width * 10 + f[i] - '0';
      size_t from = i;
      while (i < f.size() && StringRef("hljztLq").contains(f[i]))
        ++i;
      assert(i < f.size() && "conversion checked before effects");
      StringRef l = f.slice(from, i);
      char cv = f[i];
      unsigned bits = l == "hh"                                       ? 8
                      : l == "h"                                      ? 16
                      : l == "ll" || l == "L" || l == "q" || l == "j" ? 64
                      : l.empty()                                     ? 32
                                                                      : w;
      StringRef set;
      bool inverted = false;
      if (cv == '[') {
        size_t first = ++i;
        inverted = i < f.size() && f[i] == '^';
        i += inverted;
        if (i < f.size() && f[i] == ']')
          ++i;
        while (i < f.size() && f[i] != ']')
          ++i;
        assert(i < f.size() && "scanset checked before effects");
        set = f.slice(first + inverted, i);
      }
      if (StringRef("cs[").contains(cv)) {
        if (!suppressed && arg >= c.arg_size())
          break;
        Value *a = suppressed ? nullptr : c.getArgOperand(arg++);
        Term p = a && a->getType()->isPointerTy() ? enc.value(a) : Term{};
        if (cv == 's')
          skipSpace();
        Term start = pos, empty = is(byte(pos), 0);
        uint64_t field = cv == 'c' && !width ? 1 : width;
        pos = run(start, start, field, [&](Term ch) {
          Term match = t.lnot(is(ch, 0));
          if (cv == 's')
            match = t.land(match, t.lnot(space(ch)));
          if (cv == '[') {
            Term member = t.boolean(false);
            for (size_t k = 0; k < set.size(); ++k) {
              if (set[k] == '-' && k && k + 1 < set.size() &&
                  (unsigned char)set[k - 1] <= (unsigned char)set[k + 1]) {
                member = t.lor(
                    member,
                    t.land(t.uge(ch, t.bv((unsigned char)set[k - 1], 8)),
                           t.ule(ch, t.bv((unsigned char)set[k + 1], 8))));
              } else
                member = t.lor(member, is(ch, set[k]));
            }
            match = t.land(match, inverted ? t.lnot(member) : member);
          }
          return match;
        });
        Term count = enc.resize(t.sub(pos, start), w, false);
        stop(t.lnot(t.eq(count, t.bv(0, w))), empty);
        if (p && !t.isFalse(active)) {
          Term touched = t.land(guard, active);
          Term bytes = cv == 'c' ? count : t.add(count, t.bv(1, w));
          storeChecks(c, touched, p, 1, st);
          lengthCheck(c, touched, bytes, {p},
                      "dereference failure: array bounds violated by scanf length",
                      checks::Property::ArrayBounds);
          memory::State written = st;
          Term from = mem.advance(source, enc.resize(start, w, false));
          if (auto *n = t.constant(count))
            mem.copy(written, p, from, n->getZExtValue());
          else
            mem.copy(written, p, from, count, input->bytes.size());
          if (cv != 'c')
            mem.store(written, mem.advance(p, count), t.bv(0, 8),
                      Type::getInt8Ty(c.getContext()));
          st = mem.ite(touched, written, st);
        }
        if (!suppressed)
          assigned = t.ite(active, t.add(assigned, t.bv(1, 32)), assigned);
        continue;
      }
      Term value;
      if (cv == 'n') {
        value = enc.resize(pos, bits, false);
      } else {
        skipSpace();
        Term ch = byte(pos), empty = is(ch, 0);
        Term begin = pos;
        Term negative = is(ch, '-');
        Term sign = t.lor(negative, is(ch, '+'));
        pos = t.ite(t.land(active, sign), t.add(pos, number(1)), pos);
        ch = byte(pos);
        Term leadingZero = is(ch, '0');
        Term prefix = t.boolean(false), binary = prefix;
        // C23's %i reads 0b too; glibc gives that function its own name.
        bool c23 = cv == 'i' && c.getCalledOperand()->getName().contains("isoc23");
        if (cv == 'i' || cv == 'x' || cv == 'X') {
          Term next = byte(pos, 1);
          if (c23)
            binary = t.lor(is(next, 'b'), is(next, 'B'));
          prefix = t.land(leadingZero,
                          t.lor(binary, t.lor(is(next, 'x'), is(next, 'X'))));
          prefix = t.land(prefix, within(t.add(pos, number(1)), begin, width));
        }
        // Match glibc's conversion through long or long long before
        // narrowing to the destination. A result outside the destination
        // type is undefined in C17 (7.21.6.2p10).
        unsigned precision = std::max(w, bits);
        const bool letters = cv == 'i' || cv == 'x' || cv == 'X';
        const unsigned least = c23 ? 2 : cv == 'i' || cv == 'o' ? 8 : letters ? 16 : 10;
        const unsigned largest = letters ? 16 : least;
        // What f gives for the base the field turns out to have.
        auto byBase = [&](function_ref<Term(unsigned)> f) {
          return cv == 'i' ? t.ite(prefix, t.ite(binary, f(2), f(16)),
                                   t.ite(leadingZero, f(8), f(10)))
                           : f(least);
        };
        Term base = byBase([&](unsigned n) { return t.bv(n, 8); });
        pos = t.ite(t.land(active, prefix), t.add(pos, number(2)), pos);
        // The digit ch stands for, and whether it is one of the base.
        auto digit = [&](Term ch) -> std::pair<Term, Term> {
          Term value = t.sub(ch, t.bv('0', 8)), valid = t.ule(value, t.bv(9, 8));
          if (letters) {
            Term letter = t.sub(t.bvor(ch, t.bv(0x20, 8)), t.bv('a', 8));
            value = t.ite(valid, value, t.add(letter, t.bv(10, 8)));
            valid = t.lor(valid, t.ule(letter, t.bv(5, 8)));
          }
          return {value, t.land(valid, t.ult(value, base))};
        };
        Term start = pos;
        Term some = t.land(digit(byte(start)).second, within(start, begin, width));
        pos = run(start, begin, width, [&](Term ch) { return digit(ch).second; });
        stop(some, empty);
        if (suppressed)
          continue;
        // Zeros in front add nothing. After them the type's largest value
        // bounds the digits that count: low and high are the least number
        // the digits read so far can spell, and the least they cannot.
        Term first = run(start, begin, width, [&](Term ch) { return is(ch, '0'); });
        Term magnitude = t.bv(0, precision), overflow = t.boolean(false);
        Term reading = t.boolean(true);
        const APInt max = APInt::getMaxValue(precision), wide = max.zext(2 * precision);
        APInt low(2 * precision, 1), high = low;
        bool wraps = false;
        for (uint64_t k = 0; !width || k < width; ++k) {
          auto [value, match] = digit(byte(first, k));
          reading = t.land(
              reading, t.land(match, within(t.add(first, number(k)), begin, width)));
          if (t.isFalse(reading))
            break;
          if (k)
            low *= least;
          if (low.ugt(wide)) {
            overflow = t.lor(overflow, reading);
            break;
          }
          if (!wraps)
            high *= largest;
          wraps = (high - 1).ugt(wide);
          // Until the digits can wrap, count in the bits they need.
          unsigned need = wraps ? precision : (high - 1).getActiveBits();
          magnitude = enc.resize(magnitude, need, false);
          value = enc.resize(value, need, false);
          if (wraps) {
            // magnitude * base + value > max, without a wider product.
            Term most = byBase([&](unsigned n) { return t.bv(max.udiv(n)); });
            Term rest = byBase([&](unsigned n) { return t.bv(max.urem(n), precision); });
            overflow = t.lor(
                overflow, t.land(reading, t.lor(t.ugt(magnitude, most),
                                                t.land(t.eq(magnitude, most),
                                                       t.ugt(value, rest)))));
          }
          Term next = t.add(t.mul(magnitude, enc.resize(base, need, false)), value);
          magnitude = t.ite(reading, next, magnitude);
        }
        magnitude = enc.resize(magnitude, precision, false);
        Term result = t.ite(negative, t.sub(t.bv(0, precision), magnitude), magnitude);
        Term limit = t.bv(APInt::getMaxValue(precision));
        if (cv == 'd' || cv == 'i') {
          limit = t.ite(negative, t.bv(APInt::getSignedMinValue(precision)),
                        t.bv(APInt::getSignedMaxValue(precision)));
          overflow = t.lor(overflow, t.ugt(magnitude, limit));
        }
        value = enc.resize(t.ite(overflow, limit, result), bits, false);
      }
      if (suppressed)
        continue;
      if (arg >= c.arg_size())
        break; // The shared argument-count check reports the missing argument.
      Value *a = c.getArgOperand(arg++);
      if (threads) {
        // Only the single %d conversion reaches this path in a thread.
        threadScanStore(c, a, value, t.land(guard, active), st);
      } else if (a->getType()->isPointerTy()) {
        Term p = enc.value(a);
        storeChecks(c, t.land(guard, active), p, bits / 8, st);
        memory::State written = st;
        mem.store(written, p, value, Type::getIntNTy(c.getContext(), bits));
        st = mem.ite(t.land(guard, active), written, st);
      }
      if (cv != 'n')
        assigned = t.ite(active, t.add(assigned, t.bv(1, 32)), assigned);
    }
    enc.bind(&c, t.ite(t.land(eof, t.eq(assigned, t.bv(0, 32))), t.bv(-1, 32),
                       assigned));
    return guard;
  }

  // The variadic arguments of scanf, fscanf and sscanf for a constant format
  // f (C17 7.21.6.2): each conversion writes the bytes its type takes, a
  // bounded string through its symbolic terminator, an unbounded string
  // through the end of the object, an unknown conversion
  // the whole object, and the result r says how many were assigned: the
  // first r, or none for EOF. Each write is checked as a store of its size,
  // of a byte for a string of no width or an unknown conversion; such a
  // string from a stream is checked to fit too, as some input will not. A %n is
  // written only when the conversions before it were, if any.
  Term scan(CallBase &c, StringRef f, StringRef name, const std::string &tag,
            Term guard, memory::State &st, bool sharedInput = false) {
    if (auto parsed = scanString(c, f, name, guard, st))
      return *parsed;
    Term entered = guard;
    // Stream input is fresh per call. There is no shared stream state
    // to order, and stdin does not synchronize caller-owned destinations.
    unsigned arg = c.getFunctionType()->getNumParams();
    Term r = enc.fresh(c.getType(), tag);
    enc.bind(&c, r);
    const DataLayout &dl = c.getDataLayout();
    unsigned bits = r.width(), ptr = dl.getPointerSize(), assigned = 0;
    bool unlimited = opts.unlimitedScanfCheck && !name.ends_with("sscanf") &&
                     !name.ends_with("swscanf");
    for (const Conversion &cv : conversions(f)) {
      if (cv.position)
        arg = c.getFunctionType()->getNumParams() + *cv.position - 1;
      if (arg >= c.arg_size())
        break;
      if (cv.suppressed)
        continue;
      Value *a = c.getArgOperand(arg++);
      Term done = cv.conv == 'n' ? t.sge(r, t.bv(assigned ? int64_t(assigned) : -1, bits))
                                       : t.sgt(r, t.bv(assigned++, bits));
      if (!a->getType()->isPointerTy()) // undefined behaviour, not checked
        continue;
      StringRef l = cv.length;
      bool big = l == "ll" || l == "L" || l == "q"; // glibc: long long, or long double
      unsigned wide = l == "l" ? 4 : 1;
      std::optional<uint64_t> n; // none: the whole object
      if (cv.alloc)
        n = ptr;
      else if (StringRef("diouxXn").contains(cv.conv))
        n = l == "hh" ? 1 : l == "h" ? 2 : big || l == "j" ? 8
          : l.empty() ? 4 : ptr; // l, z and t: the pointer width on Linux
      else if (StringRef("aAeEfFgG").contains(cv.conv))
        n = big ? dl.getTypeAllocSize(Type::getX86_FP80Ty(c.getContext())) : l == "l" ? 8 : 4;
      else if (cv.conv == 'p')
        n = ptr;
      else if (cv.conv == 'c')
        n = (cv.width ? cv.width : 1) * wide;
      if (sharedInput) {
        // Only integer fields reach this path. Give each assignment a
        // distinct clock even when the same destination is used twice.
        threadInstruction(c, guard);
        mem.setContext(guard);
        Term value = enc.fresh(IntegerType::get(c.getContext(), 8 * *n), "scanf_integer");
        Term active = t.land(guard, done);
        threadRequire(active, scanIntegerFits(cv, value));
        threadScanStore(c, a, value, active, st);
        continue;
      }
      Term p = enc.value(a);
      if (l == "m" && (cv.conv == 's' || cv.conv == '[')) {
        // A successful POSIX %ms or %m[ assigns a fresh heap string.
        // Include its terminator in the size so a wrapped extent cannot
        // pass the lower bound. Failed conversions leave the slot alone.
        unsigned w = mem.pointerBits();
        Term size = enc.fresh(IntegerType::get(c.getContext(), w), tag + "_size");
        Term bytes = t.sub(size, t.bv(1, w));
        Term range = t.land(t.ugt(size, t.bv(1, w)), mem.fits(size));
        if (cv.width && (w == 64 || cv.width < UINT32_MAX))
          range = t.land(range, t.ule(bytes, t.bv(cv.width, w)));
        guard = t.land(guard, t.implies(done, range));
        Term touched = t.land(guard, done);
        storeChecks(c, touched, p, ptr, st);
        memory::State written = st;
        size_t first = mem.objectCount();
        mem.observing = observedUnattributed();
        Term buffer = mem.allocate(size, HeapAlign, touched, true, memory::Memory::Kind::Heap, &written);
        trace.heapObjects(first, mem.objectCount());
        mem.havoc(written, buffer);
        mem.store(written, mem.advance(buffer, bytes), t.bv(0, 8), Type::getInt8Ty(c.getContext()));
        mem.store(written, p, buffer, PointerType::getUnqual(c.getContext()));
        st = mem.ite(done, written, st);
        continue;
      }
      if (!cv.alloc && (cv.conv == 's' || cv.conv == '[') && cv.width) {
        // A successful string conversion assigns a nonempty prefix and a
        // terminator, leaving the rest of the destination unchanged (C17
        // 7.21.6.2p12). The count is independent for each conversion; done
        // still guards every effect, including EOF and partial assignment.
        unsigned w = mem.pointerBits();
        if (cv.width >= (w == 32 ? UINT32_MAX : UINT64_MAX) / wide)
          throw Unsupported("scanf string width exceeds the address space");
        Term count = enc.fresh(IntegerType::get(c.getContext(), w), tag + "_length");
        Term range = t.land(t.uge(count, t.bv(1, w)), t.ule(count, t.bv(cv.width, w)));
        guard = t.land(guard, t.lor(t.lnot(done), range));
        Term bytes = t.mul(count, t.bv(wide, w));
        Term touched = t.land(guard, done);
        storeChecks(c, touched, p, 1, st);
        lengthCheck(c, touched, t.add(bytes, t.bv(wide, w)), {p},
                    "dereference failure: array bounds violated by scanf length",
                    checks::Property::ArrayBounds);
        memory::State written = st;
        mem.havoc(written, p, bytes, cv.width * wide);
        Type *ch = IntegerType::get(c.getContext(), 8 * wide);
        mem.store(written, mem.advance(p, bytes), t.bv(0, 8 * wide), ch);
        st = mem.ite(done, written, st);
        continue;
      }
      // A string of no width, or an unknown conversion, writes at least a
      // byte, the string's null.
      storeChecks(c, t.land(guard, done), p, n.value_or(1), st);
      // If the exact parser declined this input, a one-byte store
      // cannot establish that an unbounded field and its zero fit.
      if (!n && (cv.conv == 's' || cv.conv == '[') && l.empty() &&
          name.ends_with("sscanf") && !t.isFalse(t.land(guard, done)))
        unchecked("unresolved sscanf field length at " + ir::location(c).display());
      if (!n && (cv.conv == 's' || cv.conv == '[') && unlimited) {
        // From a stream it takes as many characters as the input has, so
        // some input overflows any object, as ESBMC's unlimited scanf
        // check reports; sscanf's source bounds its count.
        unsigned w = mem.pointerBits();
        Term count = enc.fresh(IntegerType::get(c.getContext(), w), tag + "_length");
        lengthCheck(c, t.land(guard, done), t.mul(t.add(count, t.bv(1, w)), t.bv(wide, w)), {p},
                    "dereference failure: array bounds violated by scanf length",
                    checks::Property::ArrayBounds);
      }
      if (!n && (cv.conv == 's' || cv.conv == '['))
        n = single(t.sub(mem.size(mem.object(p)), mem.offset(p)), guard, true);
      if (t.isFalse(guard))
        return guard;
      memory::State written = st;
      mem.havoc(written, p, n);
      st = mem.ite(done, written, st);
    }
    Term range = t.land(t.sge(r, t.bv(-1, bits)), t.sle(r, t.bv(assigned, bits)));
    if (sharedInput) {
      // A prefix may have stopped after an earlier assignment.
      threadRequire(entered, range);
    }
    return t.land(guard, range);
  }

  // Walks a defined callee in a new frame.
  Term enter(Frame &caller, CallBase &c, Function &callee, Term guard, memory::State &st) {
    unsigned depth = std::count(stack.begin(), stack.end(), &callee);
    if (depth > 0) {
      bool cut = false, past = false;
      if (opts.unwind && depth >= opts.unwind) {
        unsigned &number = recursionNumber[&c];
        if (!number)
          number = ++recursionsIn[c.getFunction()];
        if (canCheckpoint(guard))
          checkpoint(caller, nullptr, 0, &c, guard, st);
        else if (!stopped && !t.isFalse(guard))
          truncatedInner = true;
        unwound(Unwound::Recursion, number, ir::location(c), guard, &c);
        cut = true;
        // Under --multi-property the path goes on past the call, as ESBMC's
        // does: the result is free and the callee's effects are skipped.
        // Under --incremental-bmc a larger bound walks the call instead.
        past = !threads && opts.multiProperty && opts.unwindingAssertions && !incremental;
      } else if (!opts.unwind && unreachable(guard)) {
        cut = true;
      }
      if (cut) {
        if (!c.getType()->isVoidTy())
          enc.bind(&c, enc.fresh(c.getType(), "unwound"));
        return past ? guard : t.boolean(false);
      }
    }

    SmallVector<Term, 4> actuals;
    unsigned matched = std::min<unsigned>(c.arg_size(), callee.arg_size());
    for (unsigned i = 0; i < matched; ++i)
      actuals.push_back(enc.value(c.getArgOperand(i)));
    CallState context;
    // A cache belongs to this transition only. Include the guard since
    // terms can simplify under facts from the path to the call.
    if (auto it = callResults.find(&callee); it != callResults.end()) {
      std::vector<const void *> key{guard.id()};
      for (Term value : actuals)
        key.push_back(value.id());
      Term &result = it->second[std::move(key)];
      if (result) {
        enc.bind(&c, result);
        return guard;
      }
      context.cacheSlot = &result;
    }
    context.call = &c;
    context.reachError = reachError;
    context.site = site;
    if (c.getDebugLoc())
      site = &c;
    // A recursive call rebinds the caller's own values; keep them.
    if (depth > 0) {
      context.bindingsMark = enc.markBindings();
      if (opts.uninitCheck) {
        auto save = [&](const Value *v) {
          if (copyOnly(v))
            context.shadows.push_back({v, shadows.lookup(v)});
        };
        for (Argument &arg : callee.args())
          save(&arg);
        for (Instruction &inst : instructions(callee))
          save(&inst);
      }
    }
    SmallVector<Shadow, 4> passed;
    for (unsigned i = 0; i < matched; ++i)
      passed.push_back(shadows.lookup(c.getArgOperand(i)));
    SmallVector<Term, 4> locals;
    const DataLayout &dl = mem.layout();
    SmallVector<Term, 4> leakLocals;
    for (Argument &arg : callee.args()) {
      unsigned i = arg.getArgNo();
      if (i >= actuals.size()) {
        enc.bind(&arg, enc.fresh(arg.getType(), "missing.argument@" + ir::location(c).str()));
        shadows.erase(&arg);
        continue;
      }
      Term val = actuals[i];
      if (Type *byValTy = c.getParamByValType(i) ? c.getParamByValType(i)
                                                 : arg.getParamByValType()) {
        uint64_t size = dl.getTypeAllocSize(byValTy).getFixedValue();
        uint64_t align = dl.getABITypeAlign(byValTy).value();
        if (MaybeAlign a = c.getParamAlign(i))
          align = std::max(align, a->value());
        if (MaybeAlign a = arg.getParamAlign())
          align = std::max(align, a->value());
        mem.observing = observed(&arg);
        Term copy = mem.allocate(t.bv(size, mem.pointerBits()), align, guard, exposed(&arg),
                                  memory::Memory::Kind::Stack, &st, {}, true);
        mem.setRootType(copy, byValTy);
        mem.copy(st, copy, val, size);
        if (accessChecked() && provenanceCaptured(&arg))
          locals.push_back(copy);
        if (trackExitRoots)
          leakLocals.push_back(copy);
        val = copy;
      }
      enc.bind(&arg, val);
      if (passed[i].empty())
        shadows.erase(&arg);
      else
        shadows[&arg] = passed[i];
    }

    if (callee.getName() == "reach_error")
      reachError = &c;
    if (callee.isVarArg())
      varArgs.push_back(passVarArgs(c, callee, guard, st));
    context.facts = enc.facts; // the callee's blocks set their own
    context.mem = st;
    if (t.isFalse(guard))
      return leave(Frame(), context, st);
    pendingCall = PendingCall{&callee, guard, std::move(st), std::move(context), std::move(locals),
                              std::move(leakLocals), meteringGrowth, instructionMeter};
    return {};
  }

  Term leave(const Frame &frame, const CallState &context, memory::State &st) {
    CallBase &c = *context.call;
    enc.facts = frame.returns.empty() ? context.facts : common(frame.returns);
    if (ir::calledFunction(c)->isVarArg())
      varArgs.pop_back();
    reachError = context.reachError;
    site = context.site;

    // Each return's guard past their union, which holds wherever the result
    // and the memory are used, as block() merges arrivals.
    Term after = t.boolean(false), result;
    for (const Return &r : frame.returns)
      after = t.lor(after, r.guard);
    if (!frame.returns.empty()) {
      SmallVector<std::pair<Term, const memory::State *>, 8> memArms;
      SmallVector<std::pair<Term, Term>, 8> valArms;
      memArms.reserve(frame.returns.size());
      valArms.reserve(frame.returns.size());
      for (const Return &r : frame.returns) {
        Term cond = t.past(r.guard, after);
        memArms.emplace_back(cond, &r.mem);
        if (r.value)
          valArms.emplace_back(cond, r.value);
      }
      if (!valArms.empty())
        result = t.choose(valArms);
      st = mem.merge(memArms);
    }
    if (context.cacheSlot)
      *context.cacheSlot = result;
    if (context.bindingsMark)
      enc.restoreBindings(*context.bindingsMark);
    for (const auto &[v, shadow] : context.shadows)
      if (shadow.empty())
        shadows.erase(v);
      else
        shadows[v] = shadow;
    if (!c.getType()->isVoidTy())
      enc.bind(&c, result ? result : enc.fresh(c.getType(), "noreturn"));
    // A byte is initialised as the return taken has it.
    if (any_of(frame.returns, [](const Return &r) { return !r.shadow.empty(); })) {
      Shadow &shadow = shadows[&c];
      shadow.assign(mem.layout().getTypeStoreSize(c.getType()), t.boolean(true));
      for (const Return &r : frame.returns)
        for (size_t i = 0; i < shadow.size() && !r.shadow.empty(); ++i)
          shadow[i] = t.ite(t.past(r.guard, after), r.shadow[i], shadow[i]);
    }
    return after;
  }

  // The v*scanf and vswprintf, under glibc's names too.
  static bool writesThroughVaList(StringRef name) {
    name.consume_front("__isoc99_") || name.consume_front("__isoc23_") ||
        (name.consume_front("__") && name.consume_back("_chk"));
    return is_contained<StringRef>(
        {"vscanf", "vfscanf", "vsscanf", "vswprintf", "vwscanf", "vfwscanf", "vswscanf"}, name);
  }

  // POSIX barrier and condition attribute operations only access their
  // arguments. Keep the ordinary havoc and alias checks for those pointers,
  // including getter outputs. Mutex attributes have their own type ledger.
  static bool attributeArgsOnly(const CallBase &c, const Function &callee) {
    StringRef op = callee.getName();
    bool cond = op.consume_front("pthread_condattr_");
    if (!cond && !op.consume_front("pthread_barrierattr_"))
      return false;
    if (!callee.isDeclaration() || callee.isVarArg() ||
        callee.getCallingConv() != CallingConv::C || c.getCallingConv() != CallingConv::C ||
        c.getFunctionType() != callee.getFunctionType() || !c.getType()->isIntegerTy(32) ||
        c.arg_empty() || !c.getArgOperand(0)->getType()->isPointerTy())
      return false;
    if (op == "init" || op == "destroy")
      return c.arg_size() == 1;
    if (c.arg_size() != 2)
      return false;
    Type *arg = c.getArgOperand(1)->getType();
    if (op == "getpshared" || (cond && op == "getclock"))
      return arg->isPointerTy();
    return (op == "setpshared" || (cond && op == "setclock")) && arg->isIntegerTy(32);
  }

  static bool writesOnlyLock(StringRef name) {
    return is_contained<StringRef>({"pthread_mutex_init", "pthread_mutex_lock",
                                    "pthread_mutex_trylock", "pthread_mutex_unlock",
                                    "pthread_mutex_destroy", "pthread_cond_init",
                                    "pthread_cond_wait", "pthread_cond_signal",
                                    "pthread_cond_broadcast", "pthread_cond_destroy"},
                                   name);
  }

  // The va_list layouts known: x86-64 SysV (true) and i386 (false).
  static bool isX86_64(const CallBase &c) {
    const Module &m = *c.getModule();
    const Triple &tt = m.getTargetTriple();
    unsigned bits = m.getDataLayout().getPointerSizeInBits();
    if (tt.isOSWindows() || !((tt.getArch() == Triple::x86_64 && bits == 64) ||
                              (tt.getArch() == Triple::x86 && bits == 32)))
      throw Unsupported("variadic arguments on " + tt.str());
    return bits == 64;
  }

  // Lays out the arguments of c, a call to the variadic callee, for clang's
  // va_arg code in the callee to read. On x86-64 the first six named
  // integers and pointers go in general registers (an i128 in two, while
  // two are free) and the first eight named floats, doubles and vectors of
  // up to 16 bytes in SSE registers; the rest, byval aggregates and long
  // doubles go on the stack in slots of 8 bytes, each aligned to its type,
  // a long double in 16. The variadic arguments all go on the stack, in the
  // order passed, also those the ABI passes in registers: the callee would
  // read those from a register save area of a fixed size, where reading an
  // argument the call did not pass is inside the area (#1395). vaStart says
  // the registers are used up, so va_arg reads each from the stack, whose
  // area ends with the last argument passed, as on i386 (C17 7.16.1.1p2).
  // Clang's code reads a struct of two registers from the stack as one
  // object, and its two halves, passed one after the other, lie there as in
  // the struct. On i386 all go on the stack in
  // slots of 4, each aligned to its type, a long double in 12. The stack area
  // is aligned to 16, or to the largest alignment of an argument in it (32 for
  // a 32-byte vector on i386), as clang's va_arg code assumes when it rounds
  // a pointer up to that alignment. Clang has already split a small struct
  // into such pieces, or made it byval when the registers it needs are
  // taken, so the IR arguments can be placed one by one. Only the variadic
  // ones are written: va_arg never reads a named one.
  VarArgs passVarArgs(CallBase &c, Function &callee, Term guard, memory::State &st) {
    bool x64 = isX86_64(c);
    if (c.getCallingConv() != CallingConv::C)
      throw Unsupported("variadic call with another calling convention at " +
                        ir::location(c).display());
    const DataLayout &dl = mem.layout();
    unsigned bits = mem.pointerBits(), slot = x64 ? 8 : 4, gp = 0, fp = 48;
    uint64_t onStack = 0, named = 0, areaAlign = 16;
    VarArgs va{&callee, {}};
    // Per argument: where on the stack, if there.
    SmallVector<uint64_t, 8> where;
    for (unsigned i = 0; i < c.arg_size(); ++i) {
      Type *ty = c.getArgOperand(i)->getType();
      bool byval = c.isByValArgument(i), ld = ty->isX86_FP80Ty(),
           wide = x64 && ty->isIntegerTy(128),
           vector = isa<FixedVectorType>(ty) && (ty->getScalarType()->isIntegerTy() ||
                                                 ty->getScalarType()->isIEEELikeFPTy()),
           sse = ty->isFloatTy() || ty->isDoubleTy() ||
                 (vector && dl.getTypeStoreSize(ty) <= 16);
      if (c.paramHasAttr(i, Attribute::InReg) || c.paramHasAttr(i, Attribute::InAlloca) ||
          c.paramHasAttr(i, Attribute::Preallocated) || c.paramHasAttr(i, Attribute::Nest) ||
          !(byval || sse || ld || wide || (vector && !x64) || ty->isPointerTy() ||
            (ty->isIntegerTy() && ty->getIntegerBitWidth() <= 64)))
        throw Unsupported("variadic call with argument " + encode::describe(c.getArgOperand(i)) +
                          " at " + ir::location(c).display());
      unsigned gpSize = wide ? 16 : 8;
      bool inRegs = x64 && !byval && i < callee.arg_size();
      if (inRegs && sse && fp < 176) {
        where.push_back(0);
        fp += 16;
      } else if (inRegs && !sse && !ld && gp + gpSize <= 48) {
        where.push_back(0);
        gp += gpSize;
      } else {
        uint64_t size =
            byval ? dl.getTypeAllocSize(c.getParamByValType(i)) : dl.getTypeStoreSize(ty);
        uint64_t align = std::max<uint64_t>(slot, byval ? c.getParamAlign(i).valueOrOne().value()
                                                       : dl.getABITypeAlign(ty).value());
        where.push_back(alignTo(onStack, align));
        onStack = alignTo(where.back() + size, slot);
        areaAlign = std::max(areaAlign, align);
      }
      if (i < callee.arg_size())
        named = onStack;
    }
    mem.observing = observedUnattributed();
    Term stackArea = mem.allocate(t.bv(onStack, bits), areaAlign, guard, true,
                                  memory::Memory::Kind::Stack, &st, {}, true);
    va.stack = mem.advance(stackArea, t.bv(named, bits));
    for (unsigned i = callee.arg_size(); i < c.arg_size(); ++i) {
      Value *arg = c.getArgOperand(i);
      Term at = mem.advance(stackArea, t.bv(where[i], bits));
      if (c.isByValArgument(i))
        mem.copy(st, at, enc.value(arg), dl.getTypeAllocSize(c.getParamByValType(i)));
      else if (arg->getType()->isVectorTy()) // its elements' bits, the first lowest
        mem.store(st, at, enc.value(arg),
                  IntegerType::get(c.getContext(), dl.getTypeStoreSizeInBits(arg->getType())));
      else
        mem.store(st, at, enc.toBits(enc.value(arg), arg->getType()), arg->getType(), 0,
                  mayBeAddress(arg));
    }
    return va;
  }

  // va_start(ap) in the innermost variadic frame: on x86-64 ap is
  // {gp_offset, fp_offset, overflow_arg_area, reg_save_area}, with the
  // offsets of a save area used up and no such area, as passVarArgs left
  // every variadic argument on the stack; on i386 it points to the first
  // variadic argument on the stack.
  void vaStart(CallBase &c, memory::State &st) {
    if (varArgs.empty() || varArgs.back().callee != stack.back())
      throw Unsupported("va_start outside a variadic call at " + ir::location(c).display());
    const VarArgs &va = varArgs.back();
    Term ap = enc.value(c.getArgOperand(0));
    Type *ptr = c.getArgOperand(0)->getType(), *i32 = Type::getInt32Ty(c.getContext());
    if (!isX86_64(c)) {
      mem.store(st, ap, va.stack, ptr);
      return;
    }
    unsigned bits = mem.pointerBits();
    mem.store(st, ap, t.bv(48, 32), i32);
    mem.store(st, mem.advance(ap, t.bv(4, bits)), t.bv(176, 32), i32);
    mem.store(st, mem.advance(ap, t.bv(8, bits)), va.stack, ptr);
    mem.store(st, mem.advance(ap, t.bv(16, bits)), mem.null(), ptr);
  }

  // Whether every path from bb fails a sanitizer check that counts and ends
  // there: clang's trap or handler block, or the branch nameSanitizerChecks
  // puts before the two halves of a shl's check. __builtin_assume(false)
  // shares the builtin handler, so that one is left out.
  bool failsCheck(const BasicBlock &bb) const {
    auto trap = [&](const BasicBlock &b) {
      const Instruction *end = b.getTerminator();
      auto *c = isa<UnreachableInst>(end) ? dyn_cast_or_null<CallBase>(end->getPrevNode())
                                          : nullptr;
      Function *f = c ? ir::calledFunction(*c) : nullptr;
      if (!f)
        return false;
      if (f->getName() == "llvm.ubsantrap")
        return counts(true);
      return ir::isSanitizerTrap(f->getName()) && counts(false);
    };
    auto *br = dyn_cast<CondBrInst>(bb.getTerminator());
    return br ? trap(*br->getSuccessor(0)) && trap(*br->getSuccessor(1)) : trap(bb);
  }

  // Whether a failed assertion, or sanitizer check, violates the property
  // asked for. Under unreach-call only reach_error does, handled at the call.
  bool counts(bool sanitizer) const {
    return opts.property == Property::All || (opts.property == Property::NoOverflow && sanitizer);
  }

  // A check at inst, violated when violated holds; comment names it. An
  // instruction with several checks tells them apart by what. The driver
  // numbers the checks (checks::number).
  static std::pair<const void *, const void *> assertionKey(const Instruction &inst,
                                                            const void *what) {
    const void *origin = inst.getMetadata("vereda.check.origin");
    return {origin ? origin : &inst, what};
  }

  void assertion(const Instruction &inst, Term violated, std::string comment,
                 std::string expr, const void *what = nullptr,
                 checks::Property kind = checks::Property::Assertion) {
    auto key = assertionKey(inst, what);
    if (opts.candidates && opts.candidates->properties) {
      auto &properties = *opts.candidates->properties;
      if (properties.seen.insert(key).second)
        properties.list.push_back({kind, ir::location(inst), comment, expr, 0, {}});
    }
    claim(kind, ir::location(inst), std::move(comment), std::move(expr), 0, violated, key);
  }

  // Whether the expired-local and bounds checks are made: gated as the
  // other pointer checks.
  bool accessChecked() {
    return opts.pointerCheck && (counts(false) || opts.property == Property::ValidMemSafety);
  }

  // The check of an access at p where guard holds that p does not point into
  // a local whose life ended (Memory::expired), named when it can be only
  // one. An instruction with two such pointers tells them apart by which.
  void lifeCheck(const Instruction &at, Term guard, Term p, const memory::State &st,
                 unsigned which = 0) {
    std::vector<uint64_t> locals;
    Term expired = t.land(guard, enc.assuming(mem.expired(st, p, locals)));
    if (t.isFalse(expired))
      return;
    std::string comment = "dereference failure: accessed expired variable pointer";
    if (const walker::ObjectName *name = locals.size() == 1 ? trace.objectName(locals[0]) : nullptr)
      comment += " `" + name->name + "'";
    assertion(at, expired, std::move(comment), "", &expiredCheck[which],
              checks::Property::ExpiredPointer);
  }

  // ESBMC's checks of an access of a ty at p where guard holds, which prune
  // nothing: p must not point into a local whose life ended
  // (lifeCheck), and the bytes must fit in p's object (Memory::outOfBounds),
  // named by the object's kind.
  // Return the guarded bounds violation for callers that must stop there.
  Term accessChecks(const Instruction &inst, Term guard, Term p, Type *ty,
                    const memory::State &st) {
    if (!accessChecked() ||
        (threads && opts.property == Property::ValidMemSafety && !privateAddress(p)))
      return t.boolean(false);
    const Instruction &at = inst.getDebugLoc() || !site ? inst : *site;
    lifeCheck(at, guard, p, st);
    bool heap, scalar;
    uint64_t n = mem.layout().getTypeStoreSize(ty).getFixedValue();
    // What the path's facts settle, as for a branch: an index the path
    // bounds leaves no check.
    Term bounds = mem.outOfBounds(p, n, heap, scalar);
    if (opts.induction && mem.hasHistory() && opts.property == Property::ValidMemSafety) {
      const Value *address = getLoadStorePointerOperand(&inst);
      if (auto *c = dyn_cast<CallBase>(&inst); c && c->getCalledFunction() &&
          c->getCalledFunction()->getName() == "__vereda_check_access")
        address = c->getArgOperand(0);
      if (address)
        if (auto extent = historicalExtent(address)) {
          auto [size, offset] = *extent;
          if (offset <= size && n <= size - offset && liveHistory(inst) &&
              historicalExtent(address, inductionLoop))
            bounds = t.land(bounds, t.eq(mem.object(p), mem.object(mem.null())));
          else
            bounds = t.ite(mem.historical(p), t.boolean(offset > size || n > size - offset), bounds);
        }
    }
    Term violated = t.land(guard, enc.assuming(bounds));
    if (t.isFalse(violated))
      return violated;
    assertion(at, violated,
              scalar ? (heap ? "dereference failure: Access to object out of bounds: heap object"
                             : "dereference failure: Access to object out of bounds")
                     : (heap ? "dereference failure: array bounds violated: heap object"
                             : "dereference failure: array bounds violated"),
              "", &boundsCheck,
              scalar ? (heap ? checks::Property::HeapObjectBounds : checks::Property::ObjectBounds)
                     : (heap ? checks::Property::HeapArrayBounds : checks::Property::ArrayBounds));
    return violated;
  }

  // A write at inst through p where guard holds, which fails where p points
  // into a string literal or an object defined const: one assertion for
  // the literals and one per such object, worded as ESBMC's pointer check.
  void writes(const Instruction &inst, Term guard, Term p) {
    if (!opts.pointerCheck)
      return;
    for (auto &[g, into] : mem.readOnly(p)) {
      Term violated = t.land(guard, into);
      if (t.isFalse(violated))
        continue;
      if (!counts(false)) {
        t.addConstraint(t.lnot(violated));
        continue;
      }
      // Clang makes a string literal, and __func__, an unnamed_addr global.
      if (g->hasGlobalUnnamedAddr()) {
        assertion(inst, violated, "dereference failure: write access to string constant", "",
                  &literals);
        continue;
      }
      SmallVector<DIGlobalVariableExpression *, 1> vars;
      g->getDebugInfo(vars);
      StringRef name = vars.empty() ? g->getName() : vars[0]->getVariable()->getName();
      assertion(inst, violated,
                "dereference failure: write access to const object `" + name.str() + "'", "", g);
    }
  }

  // The checks of a store of n bytes through p where guard holds, for one
  // a bodyless call makes (printf's %n, scanf's conversions): those ir's
  // checkDereferences puts before a store, that p is not null, garbage
  // (Memory::garbage) nor into a freed object, as __vereda_check_deref
  // makes them, then accessChecks' and writes'. Like accessChecks, it prunes
  // nothing. The input helper skips uncounted readonly checks, whose
  // precondition would prune paths.
  void storeChecks(const Instruction &inst, Term guard, Term p, uint64_t n,
                   const memory::State &st, bool checkWrites = true) {
    if (t.isFalse(guard))
      return;
    if (checkWrites)
      writes(inst, guard, p);
    if (!accessChecked())
      return;
    // Keep the check slot even when path facts prove it safe. Folding before
    // the emission test would renumber subsequent properties.
    Term null = mem.equal(p, mem.null());
    if (!t.isFalse(t.land(guard, null)))
      assertion(inst, t.land(guard, enc.assuming(t.given(null, guard, true))), "dereference failure: NULL pointer", "", &nullCheck[0],
                checks::Property::NullDereference);
    readChecks(inst, guard, p, n, st);
  }

  // storeChecks' checks of a read of n bytes at p, but for null and writes.
  void readChecks(const Instruction &inst, Term guard, Term p, uint64_t n,
                  const memory::State &st) {
    if (t.isFalse(guard) || !accessChecked())
      return;
    Term freed = mem.freed(st, p);
    if (!t.isFalse(t.land(guard, freed)))
      assertion(inst, t.land(guard, enc.assuming(t.given(freed, guard, true))), "dereference failure: invalidated dynamic object", "",
                &freedCheck[0], checks::Property::UseAfterFree);
    Term invalid = mem.garbage(p);
    if (!t.isFalse(t.land(guard, invalid)))
      assertion(inst, t.land(guard, enc.assuming(t.given(invalid, guard, true))), "dereference failure: invalid pointer", "", &invalidCheck[0],
                checks::Property::InvalidPointer);
    accessChecks(inst, guard, p, Type::getIntNTy(inst.getContext(), 8 * n), st);
  }

  bool cleansLeaks() const {
    return opts.property == Property::ValidMemCleanup ||
           (opts.property == Property::All && opts.memoryLeakCheck &&
            !opts.noReachableMemoryLeak);
  }

  bool tracksLeaks() const {
    return opts.property == Property::ValidMemSafety ||
           (opts.property == Property::All && opts.memoryLeakCheck &&
            opts.noReachableMemoryLeak);
  }

  // As ESBMC's forgotten-memory check, where the program ends at inst:
  // under valid-memcleanup, every heap object the path allocated is freed,
  // reachable or not; under valid-memsafety (valid-memtrack), every live one
  // is still pointed to (Memory::untracked). At the entry function's return
  // every frame is gone, so only globals and the heap hold pointers; at exit
  // or abort the active frames' locals and registers do too. Abnormal ends
  // count for the flags and valid-memcleanup, but not valid-memsafety, whose
  // ESBMC SV-COMP wrapper passes --no-abnormal-memory-leak. Until the walk
  // allocates its first heap object no path can lose one, so valid-memsafety
  // makes no claim and collects no roots.
  void leaks(Frame &frame, const Instruction &inst, Term guard, const memory::State &st,
             bool abnormal = false) {
    if (threads && tracksLeaks())
      return; // Only the completed event ledger knows which allocations survive.
    bool returning = isa<ReturnInst>(inst) && stack.size() > 1;
    // An assumed iteration needs no leak hypothesis. In particular the
    // stronger check below must never constrain a back edge. A shared exit
    // graph also requires disjoint guards, unlike separate induction goals.
    if (opts.induction && assumingIteration)
      return;
    bool defer = !opts.induction && !returning && !iterating && !summary;
    Term lost;
    if (cleansLeaks())
      lost = mem.leaked(st);
    else if (tracksLeaks() && (!abnormal || opts.memoryLeakCheck) && mem.anyHeap()) {
      lost = captureLeakRoots(frame, inst, st, guard, defer ? &exitGraph : nullptr);
    } else
      return;
    if (opts.induction)
      lost = t.lor(lost, mem.historicalLeak());
    Term violated = t.land(guard, lost);
    if (t.isFalse(violated))
      return;
    const Instruction &at = inst.getDebugLoc() || !site ? inst : *site;
    bool deferred = tracksLeaks() && defer;
    auto previous = claims.find(assertionKey(at, &leakCheck));
    unsigned index = previous == claims.end() ? checks.size() : previous->second;
    Term was = index < checks.size() ? checks[index].violated : t.boolean(false);
    assertion(at, violated, "dereference failure: forgotten memory", "", &leakCheck,
              checks::Property::MemoryLeak);
    if (deferred) {
      // The trace keeps this arrival's guard. The claim gets the shared
      // graph only after the walk, without changing any immediate checks.
      checks[index].violated = was;
      Term &where = leakGuards[index];
      where = where ? t.lor(where, guard) : guard;
    }
  }

  // The values each active invocation of a recursive function has bound. The
  // encoder holds one binding per value, the latest invocation's; its undo
  // journal holds what each recursive call replaced.
  struct ActivationBindings {
    // Of a recursive call's invocation, by its place on the stack, only what
    // it bound itself: the encoder still shows its callers' other values.
    DenseMap<size_t, DenseMap<const Value *, Term>> own;
    // The values of a function's first invocation that later ones replaced.
    DenseMap<const Value *, Term> first;

    Term lookup(size_t k, const Value *v, encode::Encoder &enc) const {
      if (auto it = own.find(k); it != own.end())
        return it->second.lookup(v);
      if (auto it = first.find(v); it != first.end())
        return it->second;
      return enc.bound(v);
    }
  };

  ActivationBindings activationBindings() {
    ActivationBindings result;
    // Each function's recursive invocations, and the marks set before each.
    DenseMap<const Function *, SmallVector<std::pair<size_t, size_t>, 4>> active;
    for (size_t k = 1; k < stack.size(); ++k)
      if (const auto &mark = callStack[k - 1].state.bindingsMark) {
        active[stack[k]].push_back({k, mark->depth + 1});
        result.own.try_emplace(k);
      }
    if (active.empty())
      return result;
    enc.visitBindings([&](const Value *v, const Term &old, size_t marks) {
      auto *arg = dyn_cast<Argument>(v);
      auto it = active.find(arg ? arg->getParent() : cast<Instruction>(v)->getFunction());
      if (it == active.end())
        return;
      while (!it->second.empty() && it->second.back().second > marks)
        it->second.pop_back();
      if (it->second.empty())
        return; // the first invocation's own
      auto [now, inserted] = result.first.try_emplace(v);
      if (inserted)
        now->second = enc.bound(v);
      result.own[it->second.back().first].try_emplace(v, now->second);
      now->second = old;
    });
    return result;
  }

  // At exit, only active frames contribute stack contents and register roots.
  // Whole-pointer debug updates retain each source variable's current value;
  // unsupported debug records use the conservative function-wide fallback.
  // SSA values used after the suspended instruction remain roots independently.
  // Main's return has no active-frame roots. Pointer-valued aggregates that
  // cannot be recovered conservatively suppress the check.
  Term captureLeakRoots(const Frame &frame, const Instruction &inst, const memory::State &st,
                        Term guard, memory::Memory::LeakGraph *graph, bool suspended = false) {
    bool returning = !suspended && isa<ReturnInst>(inst);
    bool ends = !returning || stack.size() == 1;
    auto capture = [&](ArrayRef<Term> roots, ArrayRef<Term> stackRoots) {
      if (threads) {
        if (!stackRoots.empty()) return t.boolean(false);
        for (Term p : roots)
          threadExitRoots.emplace_back(guard, p);
        return t.boolean(true);
      }
      if (opts.induction) {
        memory::Memory::LeakGraph goal;
        if (!mem.trackLeaks(goal, guard, st, roots, stackRoots, ends))
          throw Unsupported("unavailable induction leak graph");
        return mem.untracked(goal);
      }
      if (!graph)
        return mem.untracked(st, roots, stackRoots, guard, ends);
      return mem.trackLeaks(*graph, guard, st, roots, stackRoots, ends) ? guard : t.boolean(false);
    };
    if (returning && ends)
      return capture({}, {});
    std::vector<Term> roots;
    // Only a normal call return leaves a caller that can convert the
    // address back. Test the live tag here, since loads may add addresses
    // after the function's root candidates have been cached.
    auto addressWords = [&](const Value *v) {
      return !ends && !threads && !v->getType()->isPointerTy() && addresses().contains(v);
    };
    if (auto *ret = dyn_cast<ReturnInst>(&inst))
      if (const Value *v = ret->getReturnValue()) {
        const DIType *type = nullptr;
        if (const DISubprogram *sp = ret->getFunction()->getSubprogram()) {
          auto types = sp->getType()->getTypeArray();
          if (!types.empty())
            type = types[0];
        }
        append_range(roots, mem.valueRoots(enc.value(v), v->getType(), type, addressWords(v)));
      }
    SmallVector<Term, 8> stackRoots;
    auto addLocals = [&](const Frame &f) {
      for (auto [p, live] : f.leakLocals) {
        if (threads) {
          // Shared storage has an SC history, not a private snapshot.
          if (!privateAddress(p)) {
            for (auto &local : sharedStack)
              if (local.pointer == p) {
                Term held = t.land(guard, t.land(live, local.guard));
                local.rooted = local.rooted ? t.lor(local.rooted, held) : held;
              }
            continue;
          }
          memory::State snapshot = st;
          for (Term slot : mem.rootSlots(p)) {
            Term held = t.land(guard, live);
            if (suspended)
              held = t.land(held, mem.isInitialised(snapshot, slot, mem.pointerBits() / 8));
            if (!t.isFalse(held))
              threadExitRoots.emplace_back(held,
                  mem.load(snapshot, slot, PointerType::get(inst.getContext(), 0)));
          }
        } else
          stackRoots.push_back(t.ite(live, p, mem.null()));
      }
    };
    if (!returning)
      addLocals(frame);
    for (const Caller &caller : callStack)
      addLocals(caller.frame);
    for (const VarArgs &va : varArgs)
      stackRoots.push_back(va.stack);
    const ActivationBindings bindings = activationBindings();
    size_t frames = stack.size() - (returning ? 1 : 0);
    bool recursive = any_of(bindings.own, [&](const auto &e) { return e.first < frames; });
    for (size_t k = 0; k < frames; ++k) {
      const Function *f = stack[k];
      const Frame &active = k + 1 == stack.size() ? frame : callStack[k].frame;
      // The lifetime audit preserves stack scope across arbitrary headers.
      // Debug updates have no such guarantee. A skipped iteration could
      // have overwritten a variable even when its SSA binding survives.
      const RootValues &values = rootValues(*f);
      // A variable whose value a pass dropped may hold any block. Only a
      // stack without recursion is checked in spite of that.
      if (recursive && values.dropped) {
        if (opts.induction)
          throw Unsupported("recursive induction leak roots");
        return t.boolean(false);
      }
      for (const auto &[variable, p] : active.namedRoots)
        if (!values.loopAssigned.contains(variable))
          roots.push_back(p);
      // Where f stopped, and the blocks reachable from there.
      SmallVector<const Instruction *, 2> at;
      if (k + 1 == stack.size())
        at.push_back(&inst);
      else
        at.push_back(callStack[k].state.call);
      // Reachability is searched only once a bound, unnamed value asks.
      SmallPtrSet<const BasicBlock *, 16> reach;
      bool searched = false;
      auto usedAfter = [&](const Value &v) {
        if (at.empty())
          return true;
        if (!searched) {
          searched = true;
          SmallVector<const BasicBlock *, 16> work;
          for (const Instruction *i : at)
            append_range(work, successors(i->getParent()));
          while (!work.empty())
            if (const BasicBlock *b = work.pop_back_val(); reach.insert(b).second)
              append_range(work, successors(b));
        }
        return any_of(v.uses(), [&](const Use &u) {
          auto *user = cast<Instruction>(u.getUser());
          const BasicBlock *b = user->getParent();
          if (auto *phi = dyn_cast<PHINode>(user))
            b = phi->getIncomingBlock(u);
          return reach.count(b) || any_of(at, [&](const Instruction *i) {
                   return i->getParent() == b && (isa<PHINode>(user) || i->comesBefore(user) ||
                       (suspended && i == &inst && user == i));
                 });
        });
      };
      SmallPtrSet<const Value *, 16> named;
      const auto &precise = preciseRootVariables(*f);
      for (const auto &[variable, v] : values.named)
        if (!precise.lookup(variable) || active.coarseRoots.contains(variable))
          named.insert(v);
      // A value not bound yet (such as the result of a call still running)
      // holds nothing. Address-derived integers must be live across the call.
      for (auto [v, pointer] : values.registers) {
        Type *ty = v->getType();
        bool integer = addressWords(v);
        if (!integer && !pointer)
          continue;
        Term p = bindings.lookup(k, v, enc);
        if (!p || ((suspended || !named.count(v)) && !usedAfter(*v)))
          continue;
        // A binding from another path or an earlier iteration need not
        // describe the value at this suspension point.
        if (opts.induction || suspended) {
          if (auto *def = dyn_cast<Instruction>(v)) {
            auto &fi = info(*const_cast<Function *>(f));
            const Loop *loop = fi.li.getLoopFor(def->getParent());
            if (def == at.front() || !fi.dt.dominates(def, at.front()) ||
                (loop && !loop->contains(at.front())))
              continue;
          }
        }
        if (ty->isPointerTy())
          roots.push_back(p);
        else if (ty->isStructTy() || integer)
          append_range(roots, mem.valueRoots(p, ty, nullptr, integer));
        else if (!opts.induction)
          return t.boolean(false);
      }
    }
    return capture(roots, stackRoots);
  }

  // A function's values that can hold a pointer, in order, and the ones its
  // debug root records name, each with its variable.
  struct RootValues {
    std::vector<std::pair<const Value *, bool>> registers; // value, contains pointers
    DenseSet<ir::DebugRootVariable> loopAssigned;
    std::vector<std::pair<ir::DebugRootVariable, const Value *>> named;
    bool dropped = false; // a record without the variable's value
  };

  // What untracked reads from f's IR at every return and exit, read once.
  const RootValues &rootValues(const Function &f) {
    auto [it, inserted] = rootValueCache.try_emplace(&f);
    if (inserted) {
      RootValues &values = it->second;
      auto candidate = [&](const Value &v) {
        Type *ty = v.getType();
        bool pointer = hasPointer(ty);
        if (pointer || ty->isStructTy() ||
            (ty->isIntegerTy() && ty->getIntegerBitWidth() >= mem.pointerBits() &&
             couldBeAddress(&v)))
          values.registers.emplace_back(&v, pointer);
      };
      for (const Argument &a : f.args())
        candidate(a);
      for (const Instruction &i : instructions(f)) {
        for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange()))
          if (auto r = ir::debugRootRecord(d)) {
            // A dropped integer narrower than an address held no block.
            values.dropped |= d.isKillLocation() &&
                (d.getNumVariableLocationOps() == 0 || any_of(d.location_ops(), [&](Value *v) {
                  return !v->getType()->isIntegerTy() ||
                         v->getType()->getIntegerBitWidth() >= mem.pointerBits();
                }));
            if (opts.induction && info(*const_cast<Function *>(&f)).li.getLoopFor(i.getParent()))
              values.loopAssigned.insert(r->variable);
            for (Value *v : d.location_ops())
              if (hasPointer(v->getType()))
                values.named.push_back({r->variable, v});
          }
        candidate(i);
      }
    }
    return it->second;
  }

  const DenseMap<ir::DebugRootVariable, bool> &preciseRootVariables(const Function &f) {
    auto [it, inserted] = rootVariables.try_emplace(&f);
    if (inserted) {
      const DominatorTree &dt = info(*const_cast<Function *>(&f)).dt;
      for (const Instruction &i : instructions(f))
        for (const DbgRecord &d : i.getDbgRecordRange())
          if (auto r = ir::debugRootRecord(d)) {
            bool &precise = it->second.try_emplace(r->variable, true).first->second;
            precise &= r->value != nullptr;
            // A non-dominating debug value may still have a binding from an
            // earlier loop iteration. It cannot retire a current root.
            if (auto *def = dyn_cast_or_null<Instruction>(r->value))
              precise &= def != &i && dt.dominates(def, &i);
          }
      // A record of one part says nothing exact about another it overlaps.
      DenseMap<ir::DebugRootVariable, SmallVector<ir::DebugRootVariable, 2>> parts;
      for (const auto &[part, precise] : it->second)
        parts[{part.getVariable(), std::nullopt, part.getInlinedAt()}].push_back(part);
      for (const auto &[whole, split] : parts)
        for (const auto &a : split)
          for (const auto &b : split)
            if (!(a == b) && DIExpression::fragmentsOverlap(a.getFragmentOrDefault(),
                                                            b.getFragmentOrDefault()))
              it->second[a] = false;
    }
    return it->second;
  }

  void updateNamedRoot(Frame &frame, const DbgRecord &d, Term guard) {
    auto r = ir::debugRootRecord(d);
    if (!r || !r->value || !preciseRootVariables(*d.getFunction()).lookup(r->variable))
      return;
    Term p = traceValue(r->value);
    if (!p) {
      frame.coarseRoots.insert(r->variable);
      return;
    }
    Term &held = frame.namedRoots[r->variable];
    held = t.ite(guard, p, held ? held : mem.null());
  }

  static bool hasPointer(Type *ty) {
    SmallVector<Type *, 4> work{ty};
    while (!work.empty()) {
      Type *e = work.pop_back_val();
      if (e->isPointerTy())
        return true;
      work.append(e->subtype_begin(), e->subtype_end());
    }
    return false;
  }

  using CandidateClaimKey = std::pair<uint64_t, const Loop *>;

  unsigned recordClaim(checks::Property property, const ir::SourceLoc &loc, std::string comment,
                       std::string expr, unsigned index, Term violated, unsigned slot,
                       bool inserted) {
    bool viaReachError = reachError || comment == "reach_error";
    // A false occurrence cannot be selected for replay. Still record the
    // claim below, since another visit can violate the same numbered slot.
    if (!opts.induction && !t.isFalse(violated))
      trace.add(Step::Check, violated, reachError ? ir::location(*reachError) : loc,
                viaReachError ? "reach_error" : "", {}, false, slot);
    if (iterating)
      iterating->checks.push_back({slot, violated});
    if (assumingIteration && property != checks::Property::Unwinding &&
        property != checks::Property::Recursion) {
      assumedViolations = t.lor(assumedViolations, violated);
      violated = t.boolean(false);
    }
    if (!inserted) {
      checks[slot].violated = t.lor(checks[slot].violated, violated);
      return slot;
    }
    checks.push_back({property, loc, std::move(comment), std::move(expr), index, violated});
    return slot;
  }

  // One claim per source construct, keyed by its instruction or loop and
  // what it checks there: reaching it again, in another iteration or
  // context, ORs into the check.
  unsigned claim(checks::Property property, const ir::SourceLoc &loc, std::string comment,
                 std::string expr, unsigned index, Term violated, ClaimKey key) {
    // Only program checks and cuts stop folded base unrolling. A failed
    // candidate (e.g. i < n on the exit visit at i == n) only refutes
    // that hypothesis. Keep recording it in claimCandidate.
    if (!t.isFalse(violated))
      ++openClaims;
    auto [it, inserted] = claims.try_emplace(key, checks.size());
    return recordClaim(property, loc, std::move(comment), std::move(expr), index, violated,
                       it->second, inserted);
  }

  // Keyed by the candidate's stable id rather than its address in the list,
  // so an unaffected retained step can resume after another step edits the list.
  unsigned claimCandidate(const ir::SourceLoc &loc, std::string comment, Term violated,
                          const analysis::Candidate &c, const Loop *l) {
    auto [it, inserted] = candidateClaims.try_emplace({c.id, l}, checks.size());
    return recordClaim(checks::Property::Assertion, loc, std::move(comment), "", 0, violated,
                       it->second, inserted);
  }

  // The one value v takes where guard holds (0 if it holds nowhere), when
  // folding, the path's bounds or a guard already found infeasible settle
  // it. With ask, the solver checks it otherwise; callers ask only where a
  // symbolic v has no encoding, since on large paths the query can cost
  // more than the whole solve (#949). None when v may take several. A
  // uniqueness proof also holds on an infeasible path, so that case checks
  // feasibility before returning the candidate.
  std::optional<uint64_t> single(Term v, Term &guard, bool ask = false) {
    if (const APInt *c = t.constant(v))
      return c->getLimitedValue();
    if (unsatGuards.contains(guard.id())) {
      guard = t.boolean(false);
      return 0; // the path is infeasible
    }
    auto known = [&](const Term &x) { return enc.known(enc.facts, x); };
    if (std::optional<encode::Terms::Range> r = t.range(v, known); r && r->lo == r->hi)
      return r->lo;
    if (!ask)
      return std::nullopt;
    // Symbolic memory-size queries can train the final solve (#452).
    t.preserveQueryState();
    constexpr uint64_t candidate = 0;
    Term different = t.lnot(t.eq(v, t.bv(candidate, v.width())));
    // An UNSAT result proves the candidate on every feasible execution.
    // A SAT result supplies the witness for the ordinary uniqueness check.
    t.observeLayout(v);
    auto feasible = encode::checked(s, s.checkSatAssuming(
        {t.queryTerm(guard), t.queryTerm(different)}));
    if (feasible == camada::CheckResult::UNSAT) {
      if (unreachable(guard)) {
        guard = t.boolean(false);
        return 0;
      }
      return candidate;
    }
    if (feasible != camada::CheckResult::SAT)
      return std::nullopt;
    uint64_t epoch = t.constraintsEpoch();
    if (satEpoch != epoch) {
      satGuards.clear();
      satEpoch = epoch;
    }
    satGuards.insert(guard.id());
    auto model = s.getBVUnsigned(t.queryTerm(v));
    if (!model)
      return std::nullopt;
    Term other = t.lnot(t.eq(v, t.bv(model.value(), v.width())));
    if (encode::checked(s, s.checkSatAssuming({t.queryTerm(guard), t.queryTerm(other)})) !=
        camada::CheckResult::UNSAT)
      return std::nullopt;
    return model.value();
  }

  // alloca, load and store, and the atomics. Returns false for any other
  // instruction.
  // A new object of size bytes for local a, which exists where guard holds,
  // bound to a.
  void newLocal(Frame &frame, AllocaInst &a, Term size, Term guard, memory::State &st) {
    bool captured = !threads && !mutexOnly && capturedStackLocal(a);
    // Exact prefixes need reuse too: otherwise a finite native counterexample
    // comparing two calls' saved addresses can become a complete-unwinding TRUE.
    // Before any tracked stack lifetime ends, ordinary placement suffices.
    bool dynamicCallLocal = !a.isStaticAlloca() && stack.size() > 1;
    mem.reuseStack |= !threads && !mutexOnly &&
                      (dynamicCallLocal || mem.stackMayHaveExpired());
    mem.observing = observed(&a);
    Term p = mem.allocate(size, a.getAlign().value(), guard, exposed(&a),
                          memory::Memory::Kind::Stack, &st);
    if (threads || mutexOnly) collectSyncFields(a.getAllocatedType(), p);
    if (threads && sharedSites.contains(&a)) {
      if (workers.empty() && publishedConstant(a))
        publishedObjects.insert(mem.object(p).id());
      stackIndex.add(mem.object(p), t.constant(mem.object(p)) != nullptr);
      sharedStack.push_back({p, guard, trace.clock, trace.thread, {}});
      mem.markGarbage(threadInitial, p);
    } else if (threads || mutexOnly)
      threadLocals.emplace_back(trace.thread, mem.object(p));
    mem.setRootType(p, a.getAllocatedType(),
                    ir::declaredVariable(a) ? ir::declaredVariable(a)->getType() : nullptr);
    if (!a.getAllocatedType()->isArrayTy() && !a.isArrayAllocation())
      mem.setScalar(p);
    if (const DILocalVariable *var = ir::declaredVariable(a)) {
      // An inlined callee's variable is named in that callee, as its steps are.
      const DISubprogram *sp = var->getScope()->getSubprogram();
      StringRef fn = sp == a.getFunction()->getSubprogram() ? a.getFunction()->getName()
                                                            : ir::subprogramName(sp);
      nameObject(p, {var->getName().str(), var->getType(), fn.str(), false});
    }
    ownObject(st, &a, p, a.getDataLayout());
    if (opts.uninitCheck || threads)
      mem.markUninitialised(st, p);
    enc.bind(&a, p);
    if (trackExitRoots)
      frame.leakLocals.push_back({p, t.boolean(true)});
    // Address-only escapes need no provenance lifetime checks in the base,
    // but their extents must become reusable when a step call returns too.
    if ((threads && (stack.size() > 1 || sharedSites.contains(&a))) ||
        mem.reuseStack || captured || endsLife(a))
      frame.locals.push_back(p);
    if (!a.isStaticAlloca())
      frame.dynamicLocals.push_back(p);
  }

  // Whether the end of local a's life can matter: to the check of an access
  // or to the answer of a pointer query.
  bool endsLife(const AllocaInst &a) {
    return (accessChecked() || queriesPointers) && mortal(a);
  }

  // Whether lifetime.start s of a mortal local a starts a's next life as a
  // new object (newLocal): s dominates every use of a outside the entry
  // block (whose stores are its nondet initialiser) other than lifetime
  // markers, so that every later use sees the new object.
  bool renews(const IntrinsicInst &s, AllocaInst &a) {
    auto [it, inserted] = renewing.try_emplace(&s, false);
    if (!inserted)
      return it->second;
    const DominatorTree &dt = info(*a.getFunction()).dt;
    const BasicBlock *entry = &a.getFunction()->getEntryBlock();
    for (const Use &u : a.uses()) {
      auto *user = cast<Instruction>(u.getUser());
      auto *ii = dyn_cast<IntrinsicInst>(user);
      if ((!ii || !ii->isLifetimeStartOrEnd()) && user->getParent() != entry &&
          !dt.dominates(&s, u))
        return false;
    }
    return it->second = true;
  }

  bool memoryAccess(Frame &frame, Instruction &inst, Term &guard, memory::State &st) {
    if (auto *a = dyn_cast<AllocaInst>(&inst)) {
      const DataLayout &dl = a->getDataLayout();
      unsigned bits = mem.pointerBits();
      uint64_t elemSize = dl.getTypeAllocSize(a->getAllocatedType());
      Term count = enc.value(a->getArraySize());
      Term ok = t.boolean(true);
      bool zeroSize = elemSize == 0;
      if (elemSize) {
        // Compare before truncating or multiplying, so allocation-size
        // arithmetic cannot wrap an oversized request into a small one.
        unsigned width = std::max(64u, std::max(bits, count.width()));
        APInt limit = APInt::getSignedMaxValue(bits).zextOrTrunc(width);
        limit = limit.udiv(APInt(width, elemSize));
        zeroSize = limit.isZero();
        ok = t.ule(enc.resize(count, width, false), t.bv(limit));
      }
      Term violated = t.land(guard, t.lnot(ok));
      bool sizeChecked = opts.vlaSizeCheck && counts(false);
      if (sizeChecked && !t.isFalse(violated))
        assertion(inst, violated, "alloca: size exceeds PTRDIFF_MAX", "");
      // Do not assume ok globally: that would erase this violation and
      // checks reached earlier on the same path. Without the size check the
      // path goes on with an empty object: native code moves the stack
      // pointer by the wrapped byte count and keeps running, so later
      // accesses land outside any object.
      if (sizeChecked)
        guard = t.land(guard, ok);
      mem.setContext(guard);
      if (t.isFalse(guard)) {
        enc.bind(a, mem.null());
        return true;
      }
      Term size = zeroSize ? t.bv(0, bits)
                           : t.mul(enc.resize(count, bits, false), t.bv(elemSize, bits));
      if (!sizeChecked)
        size = t.ite(ok, size, t.bv(0, bits));
      newLocal(frame, *a, size, guard, st);
      return true;
    }
    auto checkInitRead = [&](Term p, Value *ptr, Type *ty) {
      if (!opts.uninitCheck || !counts(false))
        return;
      uint64_t bytes = mem.layout().getTypeStoreSize(ty).getFixedValue();
      Term ok = mem.isInitialised(st, p, bytes);
      if (!t.isTrue(ok)) {
        // ESBMC's wording for a named variable, whose declare InstCombine
        // may have lowered to a dbg_value of its address; ESBMC checks no
        // other memory.
        std::string name;
        if (const NamedObject *var = namedObject(ptr))
          name = var->name;
        else if (auto *a = dyn_cast<AllocaInst>(getUnderlyingObject(ptr)))
          for (DbgVariableRecord *d : findDVRValues(a))
            if (d->getExpression()->isDeref()) {
              name = d->getVariable()->getName().str();
              break;
            }
        assertion(inst, t.land(guard, t.lnot(ok)),
                  name.empty() ? "read of uninitialised memory"
                               : "use of uninitialized variable: " + name,
                  "", nullptr, checks::Property::UninitialisedRead);
        guard = t.land(guard, ok);
        mem.setContext(guard);
      }
    };
    Value *atomicPointer = nullptr;
    if (auto *rmw = dyn_cast<AtomicRMWInst>(&inst))
      atomicPointer = rmw->getPointerOperand();
    if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&inst))
      atomicPointer = cx->getPointerOperand();
    if (atomicPointer)
      sequentialMutexAccess(enc.value(atomicPointer),
          mem.layout().getTypeStoreSize(inst.getOperand(1)->getType()).getFixedValue(), guard);
    if (atomicPointer && prefixOpaque(enc.value(atomicPointer),
        mem.layout().getTypeStoreSize(inst.getOperand(1)->getType()).getFixedValue())) {
      guard = t.boolean(false);
      return true;
    }
    // Shared atomics use SC events; private atomics use ordinary memory.
    if (auto *l = dyn_cast<LoadInst>(&inst)) {
      Term p = enc.value(l->getPointerOperand());
      if (summary)
        if (Term linear = summary->linearReads.lookup(l))
          p = linear;
      sequentialMutexAccess(p, mem.layout().getTypeStoreSize(l->getType()).getFixedValue(), guard);
      if ((threads || mutexOnly) && mutexStorage(l->getPointerOperand(), p))
        throw Unsupported("raw mutex storage access");
      if (prefixOpaque(p, mem.layout().getTypeStoreSize(l->getType()).getFixedValue())) {
        guard = t.boolean(false);
        return true;
      }
      // The transfer models feed each volatile byte load straight into
      // its store. Carry the pointer tag alongside the observed data.
      bool copy = threads && l->getType()->isIntegerTy(8) &&
                  l->getFunction()->getMetadata("vereda.linked.model") &&
                  is_contained<StringRef>({"memcpy", "memmove", "__vereda_thread_memcpy",
                                           "__vereda_thread_memmove"}, l->getFunction()->getName());
      if (threads) threadLoads.emplace_back(l, p);
      if (threads && !privateAddress(p)) {
        Type *ty = l->getType();
        Term bits = threadAccess(inst, p, ty, {}, false, guard, st);
        if (copy) {
          Term byte = events.events[threadMemoryEvents.front()].value;
          copiedProvenance[l] = t.extract(byte, byte.width() - 1, 8);
        }
        enc.bind(l, enc.fromBits(bits, ty));
        return true;
      }
      if (copy) copiedProvenance[l] = mem.eventBytes(st, p, 1).front().prov;
      if (threads) {
        // A private load can block admission if it turns out to read a
        // pthread handle. A known initialized load never needs this cut.
        auto bytes = mem.layout().getTypeStoreSize(l->getType()).getFixedValue();
        Term initialized = mem.isInitialised(st, p, bytes);
        if (!t.isTrue(initialized)) {
          Term before = guard;
          guard = t.land(guard, enc.fresh(Type::getInt1Ty(inst.getContext()), "sc_continue"));
          if (!workers.empty() && tracksLeaks())
            captureLeakRoots(frame, inst, st, t.land(before, t.lnot(guard)), nullptr, true);
          mem.setContext(guard);
        }
        if (!t.isTrue(initialized)) readIndices[l].push_back(threadReadAdmission.size());
        threadReadAdmission.push_back({l, guard, threadAttempt, initialized});
      }
      if (accesses)
        accesses->push_back({guard, p, mem.layout().getTypeStoreSize(l->getType()), false, l});
      accessChecks(inst, guard, p, l->getType(), st);
      if (opts.uninitCheck && copyOnly(l)) {
        uint64_t bytes = mem.layout().getTypeStoreSize(l->getType()).getFixedValue();
        shadows[l] = mem.initBytes(st, p, bytes);
      } else if (!l->use_empty()) {
        // A read whose value nothing uses, volatile or atomic included, is
        // no use of it: MemorySanitizer reports none (#375).
        checkInitRead(p, l->getPointerOperand(), l->getType());
      }
      // What the path's facts settle in the value read, as an icmp's.
      auto bits = mem.load(st, p, l->getType());
      readsAddress(inst, st, p, l->getType());
      // A forwarded header phi already supplies this observation. Adding
      // its spill would introduce an arbitrary, dead copy at entry.
      if (rankingLoop && iterating && !is_contained(iterating->pre, bits) &&
          t.constant(mem.object(p)) && t.constant(mem.offset(p)) &&
          !is_contained(rankReads, std::make_pair(p, l->getType())))
        rankReads.emplace_back(p, l->getType());
      Term value = enc.fromBits(enc.assuming(bits), l->getType());
      value = historicalRead(inst, l->getPointerOperand(), p, l->getType(), value);
      if (opts.induction && mem.hasHistory()) {
        if (l->getType()->isPointerTy())
          value = observedLink(*l, p, value);
        else if (Term allowed = generationFieldConstraint(*l, value)) {
          guard = t.land(guard, allowed);
          mem.setContext(guard);
        }
      }
      enc.bind(l, value);
      return true;
    }
    if (auto *w = dyn_cast<StoreInst>(&inst)) {
      Value *v = w->getValueOperand();
      if (meteringGrowth) {
        if (v->getType()->isPointerTy()) {
          observeGrowth(mem.object(enc.value(v)));
          observeGrowth(mem.offset(enc.value(v)));
        } else {
          observeGrowth(enc.value(v));
        }
        observeGrowth(guard, false, false);
      }
      if (mutexOnly)
        if (auto *g = dyn_cast<GlobalVariable>(getUnderlyingObject(w->getPointerOperand()));
            g && is_contained<StringRef>({"stdout", "stderr"}, g->getName()))
          standardStreamsIntact = false;
      Term p = enc.value(w->getPointerOperand());
      if (meteringGrowth) {
        observeGrowth(mem.object(p));
        observeGrowth(mem.offset(p));
      }
      sequentialMutexAccess(p, mem.layout().getTypeStoreSize(v->getType()).getFixedValue(), guard);
      // The synthetic nondeterministic leaf stores are already represented
      // by the allocation's initial bytes, including opaque record fields.
      if (threads && threadUninitialized(v) && isa<Instruction>(v) &&
          stackIndex.byId.contains(mem.object(p).id()))
        return true;
      if (threads) threadStores.emplace_back(w, p);
      if ((threads || mutexOnly) && mutexStorage(w->getPointerOperand(), p)) {
        // Local storage initialization, including the IR preparer's nondet
        // leaf stores, precedes dynamic init and supplies no mutex state.
        bool initialized = any_of(mutexObjects, [&](auto pair) { return mem.object(pair.first) == mem.object(p); }) ||
            any_of(syncObjects, [&](const auto &o) { return o.object == mem.object(p); });
        uint64_t bytes = mem.layout().getTypeStoreSize(v->getType()).getFixedValue();
        if (initialized || !privateAddress(p) ||
            !threadProves(guard, mem.readable(st, p, bytes)))
          throw Unsupported("raw mutex storage access");
        return true; // Opaque bytes are overwritten by pthread_mutex_init.
      }
      bool shared = threads && !privateAddress(p);
      if (shared)
        threadAccess(inst, p, v->getType(), enc.toBits(enc.value(v), v->getType()), true, guard, st);
      if (accesses)
        accesses->push_back({guard, p, mem.layout().getTypeStoreSize(v->getType()), true, w,
                             enc.toBits(enc.value(v), v->getType())});
      else
        writes(*w, guard, p);
      accessChecks(inst, guard, p, v->getType(), st);
      Term bits = enc.toBits(enc.value(v), v->getType());
      // Keep access checks and events, but leave the byte and its pointer
      // provenance intact, including when summarising the loop.
      bool unchanged = !threads && analysis::selfByteCopy(*w);
      if (unchanged) st.predicateCounts.clear();
      if (!shared && !unchanged)
        mem.store(st, p, bits, v->getType(), reinterpret_cast<uintptr_t>(w),
                  mayBeAddress(v));
      if (threads && !shared)
        if (Term tag = copiedProvenance.lookup(v))
          mem.eventBytes(st, p, std::vector<memory::State::Cell>{{bits, tag}});
      if (threads && !shared && threadUninitialized(v))
        mem.markUninitialised(st, p);
      if (auto it = shadows.find(v); it != shadows.end())
        mem.setInitBytes(st, p, it->second);
      // A strong update to a site row would also update every other
      // generation at that site. Preserve the concrete arm and forget
      // historical bytes and provenance, including overlapping aliases.
      if (opts.induction && liveHistory(inst) && !t.isFalse(mem.historical(p)))
        mem.havocHistory(st, historyPartitions(w->getPointerOperand()));
      if (summary)
        summary->address |= mayBeAddress(v);
      if (summary && !accesses && summary->target) {
        // Select the last matching store in execution order. The memory
        // lambda binds target on each read.
        Term match = t.land(guard, t.eq(mem.offset(p), summary->target));
        if (summary->touched)
          summary->touched = t.lor(summary->touched, match);
        if (!summary->copies.contains(&inst)) {
          auto &value = summary->value;
          if (summary->written)
            summary->written = t.lor(summary->written, match);
          value = value ? t.ite(match, bits, value) : bits;
        }
      } else if (summary && !accesses && !unchanged) {
        // Within each object the last store on this path wins.
        for (Output &out : summary->outputs) {
          Term match = summary->outputs.size() == 1
                           ? guard
                           : t.land(guard, t.eq(mem.object(p), mem.object(out.start)));
          if (t.isFalse(match))
            continue;
          out.value = out.written ? t.ite(match, bits, out.value) : bits;
          out.written = out.written ? t.lor(out.written, match) : match;
        }
      }
      // A source store into a named variable kept in memory (a global, an
      // array, a local whose address is taken) is an assignment to show.
      Type *ty = v->getType();
      bool isFloat = printedFloat(ty), isPointer = tracedPointer(ty);
      if (!opts.induction && w->getDebugLoc() &&
          ((ty->isIntegerTy() && !ty->isIntegerTy(1)) || isFloat || isPointer))
        if (const NamedObject *var = namedObject(w->getPointerOperand())) {
          uint64_t size = 0;
          if (auto *a = dyn_cast<AllocaInst>(getUnderlyingObject(w->getPointerOperand(), 0)))
            if (std::optional<TypeSize> s = a->getAllocationSize(a->getDataLayout()))
              size = s->getFixedValue();
          trace.add(Step::Assignment, guard, internLoc(*w), var->textId,
                    isPointer ? enc.value(v) : bits, false, 0, var->type, mem.offset(p),
                    isFloat, isPointer, false, nullptr, size);
        }
      return true;
    }
    if (auto *rmw = dyn_cast<AtomicRMWInst>(&inst)) {
      Term p = enc.value(rmw->getPointerOperand());
      if ((threads || mutexOnly) && mutexStorage(rmw->getPointerOperand(), p))
        throw Unsupported("raw mutex atomic access");
      accessChecks(inst, guard, p, rmw->getType(), st);
      checkInitRead(p, rmw->getPointerOperand(), rmw->getType());
      writes(inst, guard, p);
      atomicRMW(*rmw, st, guard);
      return true;
    }
    if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&inst)) {
      Type *ty = cx->getNewValOperand()->getType();
      if (!ty->isIntegerTy() && !ty->isPointerTy())
        throw Unsupported("instruction " + encode::describe(&inst));
      Term p = enc.value(cx->getPointerOperand());
      if (meteringGrowth) {
        observeGrowth(guard, false, false);
        observeGrowth(mem.object(p));
        observeGrowth(mem.offset(p));
      }
      if ((threads || mutexOnly) && mutexStorage(cx->getPointerOperand(), p))
        throw Unsupported("raw mutex atomic access");
      accessChecks(inst, guard, p, ty, st);
      checkInitRead(p, cx->getPointerOperand(), ty);
      bool shared = threads && !privateAddress(p);
      Term old = shared ? threadAtomicRead(*cx, p, ty, guard, st) : enc.fromBits(mem.load(st, p, ty), ty);
      old = historicalRead(inst, cx->getPointerOperand(), p, ty, old);
      Term expected = enc.value(cx->getCompareOperand());
      // Pointers compare as icmp eq compares them; i1 compares as BV1.
      bool isBool = ty->isIntegerTy(1);
      Term oldBV = isBool ? t.ite(old, t.bv(1, 1), t.bv(0, 1)) : old;
      Term expBV = isBool ? t.ite(expected, t.bv(1, 1), t.bv(0, 1)) : expected;
      Term ok = ty->isPointerTy() ? mem.equal(old, expected) : t.eq(oldBV, expBV);
      if (cx->isWeak()) // may fail even when equal
        ok = t.land(ok, enc.fresh(Type::getInt1Ty(inst.getContext()), "cmpxchg_weak"));
      writes(inst, t.land(guard, ok), p);
      Term updated = t.ite(ok, enc.value(cx->getNewValOperand()), old);
      observeGrowth(updated);
      if (shared) threadAtomicWrite(ty, old, updated, ok);
      else {
        readsAddress(inst, st, p, ty);
        mem.store(st, p, enc.toBits(updated, ty), ty, 0,
                  mayBeAddress(cx->getNewValOperand()) || holdsAddress(st, p, ty));
      }
      // {old, success}: a packed struct holds field 0 in the low bits.
      enc.bind(cx, t.concat(t.ite(ok, t.bv(1, 1), t.bv(0, 1)), isBool ? oldBV : old));
      return true;
    }
    return isa<FenceInst>(inst);
  }

  // Records, for the counterexample, the source name of the object p starts.
  void nameObject(Term p, walker::ObjectName name) {
    if (const APInt *id = t.constant(mem.object(p)))
      if (!opts.induction)
        trace.nameObject(id->getZExtValue(), std::move(name));
  }

  struct NamedObject {
    std::string name;
    const DIType *type;
    uint32_t textId;
  };

  struct CachedDbgAssign {
    uint32_t locId;
    uint32_t textId;
    const Value *value;
    bool isUnsigned;
    bool isFloat;
    bool isPointer;
    bool artificial;
    const DIType *type;
    bool pointerLocal;
  };

  struct CachedBranchSite {
    uint32_t locId;
    std::optional<uint32_t> takenTextId[2];
  };

  struct CachedNondetSite {
    std::string tag;
    uint32_t locId = 0;
    uint32_t textId = 0;
  };

  uint32_t internLoc(const DebugLoc &loc, const Function *fn) {
    auto [it, inserted] = locIds.try_emplace({loc.get(), fn});
    if (inserted)
      it->second = trace.internLoc(ir::location(loc, fn->getName()));
    return it->second;
  }

  uint32_t internLoc(const Instruction &inst) {
    return internLoc(inst.getDebugLoc(), inst.getFunction());
  }

  // If any update cannot be followed, never register that variable as a holder.
  // Dominance excludes the out-of-region debug uses left behind by LCSSA.
  bool pointerHolder(const DbgVariableRecord &rec) {
    Function &f = *const_cast<Function *>(rec.getFunction());
    FunctionInfo &fi = info(f);
    if (!fi.pointerHolders) {
      fi.pointerHolders.emplace();
      DenseMap<const DILocalVariable *, bool> reliable;
      StringMap<const DILocalVariable *> names;
      StringMap<bool> ambiguous;
      // Global-to-SSA promotion gives a global a synthetic DILocalVariable.
      // Its spelling is still global; this slice follows actual locals only.
      for (const DICompileUnit *cu : f.getParent()->debug_compile_units())
        for (const DIGlobalVariableExpression *g : cu->getGlobalVariables())
          ambiguous[g->getVariable()->getName()] = true;
      for (Instruction &i : instructions(f)) {
        if (auto *a = dyn_cast<AllocaInst>(&i))
          if (const DILocalVariable *var = ir::declaredVariable(*a)) {
            reliable[var] = false;
            ambiguous[var->getName()] = true;
          }
        for (DbgVariableRecord &d : filterDbgVars(i.getDbgRecordRange())) {
          const DILocalVariable *var = d.getVariable();
          auto [name, fresh] = names.try_emplace(var->getName(), var);
          if (!fresh && name->second != var)
            ambiguous[var->getName()] = true;
          bool good = false;
          if (std::optional<ir::DbgAssign> a = ir::dbgAssign(d);
              a && ir::debugPointerLocal(d, *a, mem.pointerBits())) {
            if (auto *v = dyn_cast<Instruction>(a->value))
              good = v != &i && v->getFunction() == &f && fi.dt.dominates(v, &i);
            else if (auto *v = dyn_cast<Argument>(a->value))
              good = v->getParent() == &f;
            else
              good = isa<ConstantPointerNull>(a->value);
          }
          auto [it, inserted] = reliable.try_emplace(var, true);
          it->second &= good;
        }
      }
      for (auto [var, good] : reliable)
        if (good && !ambiguous.lookup(var->getName()))
          fi.pointerHolders->insert(var);
    }
    return fi.pointerHolders->contains(rec.getVariable());
  }

  const CachedDbgAssign *cachedDbgAssign(const DbgRecord &rec) {
    auto [it, inserted] = dbgAssigns.try_emplace(&rec);
    if (inserted) {
      if (std::optional<ir::DbgAssign> a = ir::dbgAssign(rec)) {
        Type *ty = a->value->getType();
        bool local = ir::debugPointerLocal(rec, *a, mem.pointerBits()) &&
                     pointerHolder(cast<DbgVariableRecord>(rec));
        it->second = CachedDbgAssign{trace.internLoc(a->loc), trace.internText(a->name),
                                     a->value, a->isUnsigned, ty->isFloatingPointTy(),
                                     ty->isPointerTy(), a->artificial, a->type, local};
      }
    }
    return it->second ? &*it->second : nullptr;
  }

  const CachedBranchSite *cachedBranchSite(const CondBrInst &br) {
    auto [it, inserted] = branchSites.try_emplace(&br);
    if (inserted) {
      if (std::optional<ir::BranchSite> site = ir::branchSite(br)) {
        CachedBranchSite cached{trace.internLoc(site->loc), {}};
        for (unsigned i = 0; i < 2; ++i)
          if (site->taken[i])
            cached.takenTextId[i] = trace.internText(*site->taken[i] ? "true" : "false");
        it->second = cached;
      }
    }
    return it->second ? &*it->second : nullptr;
  }

  const CachedNondetSite &cachedNondetSite(const CallBase &c, StringRef name) {
    auto [it, inserted] = nondetSites.try_emplace(&c);
    if (inserted) {
      it->second.tag = name.str() + "@" + ir::location(c).str();
      if (opts.witness) {
        it->second.locId = internLoc(c);
        it->second.textId = trace.internText(name);
      }
    }
    return it->second;
  }

  // The source variable whose memory p points into, when it is a global or
  // a local kept in memory with a name in the debug info: name, type and
  // interned trace text id.
  const NamedObject *namedObject(Value *p) {
    while (auto *g = dyn_cast<GEPOperator>(p))
      p = g->getPointerOperand();
    p = p->stripPointerCasts();
    auto [it, inserted] = namedObjects.try_emplace(p);
    if (inserted) {
      if (auto *gv = dyn_cast<GlobalVariable>(p)) {
        SmallVector<DIGlobalVariableExpression *, 1> vars;
        gv->getDebugInfo(vars);
        if (!vars.empty()) {
          StringRef name = vars[0]->getVariable()->getName();
          it->second = NamedObject{name.str(), vars[0]->getVariable()->getType(),
                                   trace.internText(name)};
        }
      } else if (auto *a = dyn_cast<AllocaInst>(p)) {
        for (DbgVariableRecord *d : findDVRDeclares(a))
          if (!d->getExpression()->getNumElements()) {
            StringRef name = d->getVariable()->getName();
            it->second = NamedObject{name.str(), d->getVariable()->getType(),
                                     trace.internText(name)};
            break;
          }
      }
    }
    return it->second ? &*it->second : nullptr;
  }

  // Loads the old value, stores the operation's result and binds the old
  // value, as one thread sees an atomic read-modify-write. Supports floats
  // (xchg, fadd, fsub, fmax, fmin, fmaximum, fminimum, fmaximumnum,
  // fminimumnum) and i1 (every integer operation, converted to BV1).
  void atomicRMW(AtomicRMWInst &rmw, memory::State &st, Term guard) {
    Type *ty = rmw.getType();
    AtomicRMWInst::BinOp op = rmw.getOperation();
    bool isFloat = ty->isFloatingPointTy(), isBool = ty->isIntegerTy(1);
    if (isFloat ? op != AtomicRMWInst::Xchg && op != AtomicRMWInst::FAdd &&
                      op != AtomicRMWInst::FSub && op != AtomicRMWInst::FMax &&
                      op != AtomicRMWInst::FMin && op != AtomicRMWInst::FMaximum &&
                      op != AtomicRMWInst::FMinimum && op != AtomicRMWInst::FMaximumNum &&
                      op != AtomicRMWInst::FMinimumNum
                : !ty->isIntegerTy() && !(ty->isPointerTy() && op == AtomicRMWInst::Xchg))
      throw Unsupported("instruction " + encode::describe(&rmw));
    Term p = enc.value(rmw.getPointerOperand());
    if (meteringGrowth) {
      observeGrowth(guard, false, false);
      observeGrowth(mem.object(p));
      observeGrowth(mem.offset(p));
    }
    bool shared = threads && !privateAddress(p);
    Term old = shared ? threadAtomicRead(rmw, p, ty, guard, st)
                      : enc.fromBits(mem.load(st, p, ty), ty);
    old = historicalRead(rmw, rmw.getPointerOperand(), p, ty, old);
    Term v = enc.value(rmw.getValOperand());
    if (isBool) {
      old = t.ite(old, t.bv(1, 1), t.bv(0, 1));
      v = t.ite(v, t.bv(1, 1), t.bv(0, 1));
    }
    unsigned w = ty->isIntegerTy() ? ty->getIntegerBitWidth() : 0;
    auto one = [&] { return t.bv(1, w); };
    Term r;
    switch (op) {
    case AtomicRMWInst::Xchg: r = v; break;
    case AtomicRMWInst::Add: r = t.add(old, v); break;
    case AtomicRMWInst::Sub: r = t.sub(old, v); break;
    case AtomicRMWInst::And: r = t.bvand(old, v); break;
    case AtomicRMWInst::Nand: r = t.bvnot(t.bvand(old, v)); break;
    case AtomicRMWInst::Or: r = t.bvor(old, v); break;
    case AtomicRMWInst::Xor: r = t.bvxor(old, v); break;
    case AtomicRMWInst::Max: r = t.ite(t.sgt(old, v), old, v); break;
    case AtomicRMWInst::Min: r = t.ite(t.slt(old, v), old, v); break;
    case AtomicRMWInst::UMax: r = t.ite(t.ugt(old, v), old, v); break;
    case AtomicRMWInst::UMin: r = t.ite(t.ult(old, v), old, v); break;
    case AtomicRMWInst::UIncWrap: r = t.ite(t.uge(old, v), t.bv(0, w), t.add(old, one())); break;
    case AtomicRMWInst::UDecWrap:
      r = t.ite(t.lor(t.eq(old, t.bv(0, w)), t.ugt(old, v)), v, t.sub(old, one()));
      break;
    case AtomicRMWInst::USubCond: r = t.ite(t.uge(old, v), t.sub(old, v), old); break;
    case AtomicRMWInst::USubSat: r = t.ite(t.uge(old, v), t.sub(old, v), t.bv(0, w)); break;
    case AtomicRMWInst::FAdd: r = enc.fpBinary(Instruction::FAdd, old, v, ty); break;
    case AtomicRMWInst::FSub: r = enc.fpBinary(Instruction::FSub, old, v, ty); break;
    case AtomicRMWInst::FMax: r = enc.fpMinMax(Intrinsic::maxnum, old, v, ty); break;
    case AtomicRMWInst::FMin: r = enc.fpMinMax(Intrinsic::minnum, old, v, ty); break;
    case AtomicRMWInst::FMaximum: r = enc.fpMinMax(Intrinsic::maximum, old, v, ty); break;
    case AtomicRMWInst::FMinimum: r = enc.fpMinMax(Intrinsic::minimum, old, v, ty); break;
    case AtomicRMWInst::FMaximumNum: r = enc.fpMinMax(Intrinsic::maximumnum, old, v, ty); break;
    case AtomicRMWInst::FMinimumNum: r = enc.fpMinMax(Intrinsic::minimumnum, old, v, ty); break;
    default: throw Unsupported("instruction " + encode::describe(&rmw));
    }
    if (isBool) {
      r = t.eq(r, t.bv(1, 1));
      old = t.eq(old, t.bv(1, 1));
    }
    observeGrowth(r);
    if (shared) threadAtomicWrite(ty, old, r);
    else {
      readsAddress(rmw, st, p, ty);
      mem.store(st, p, enc.toBits(r, ty), ty, 0,
                mayBeAddress(rmw.getValOperand()) || holdsAddress(st, p, ty));
    }
    enc.bind(&rmw, old);
  }

  // The lifeCheck of each of ptrs, through which a memory function accesses
  // len bytes.
  void lifeChecks(const CallBase &c, Term guard, Term len, ArrayRef<Term> ptrs,
                  const memory::State &st) {
    if (!accessChecked())
      return;
    Term touched = t.land(guard, t.lnot(t.eq(len, t.bv(0, len.width()))));
    for (auto [i, p] : enumerate(ptrs))
      if (!threads || opts.property != Property::ValidMemSafety || privateAddress(p))
        lifeCheck(c.getDebugLoc() || !site ? c : *site, touched, p, st, i);
  }

  // ESBMC's length checks of memory functions: the n bytes from each of
  // ptrs stay within its object. Object 0, null or memory outside the
  // program, has checks of its own.
  bool lengthCheck(const CallBase &c, Term guard, Term len, ArrayRef<Term> ptrs,
                  const char *comment, checks::Property property) {
    if (!opts.pointerCheck || (!counts(false) && opts.property != Property::ValidMemSafety))
      return false;
    Term n = enc.resize(len, mem.pointerBits(), false);
    Term touched = t.lnot(t.eq(n, t.bv(0, n.width())));
    if (t.isFalse(touched) || t.isFalse(guard))
      return false;
    Term fitsAll = t.boolean(true);
    for (const Term &p : ptrs) {
      Term obj = mem.object(p), off = mem.offset(p), size = mem.size(obj);
      fitsAll = t.land(fitsAll,
                       t.lor(t.eq(obj, t.bv(0, obj.width())),
                             t.land(t.ule(off, size), t.ule(n, t.sub(size, off)))));
    }
    Term violated = t.land(t.land(guard, touched), t.lnot(fitsAll));
    if (t.isFalse(violated))
      return false;
    assertion(c.getDebugLoc() || !site ? c : *site,
              t.land(guard, enc.assuming(t.given(violated, guard, true))), comment, "", nullptr, property);
    return true;
  }

  // memcpy, memmove and memset, as intrinsics or library calls.
  // Returns false for any other function.
  bool memoryFunction(CallBase &c, StringRef name, Term &guard, memory::State &st) {
    bool copy = name.starts_with("llvm.memcpy") || name.starts_with("llvm.memmove") ||
                name == "memcpy" || name == "memmove";
    if (copy || name.starts_with("llvm.memset") || name == "memset") {
      Term dst = enc.value(c.getArgOperand(0)), v = enc.value(c.getArgOperand(1));
      Term len = enc.value(c.getArgOperand(2));
      if (copy && opts.induction && mem.hasHistory() && coversHistory(c) &&
          !t.isFalse(mem.historical(v)))
        mem.havocHistory(st, historyPartitions(c.getArgOperand(1)));
      if (meteringGrowth) {
        observeGrowth(guard, false, false);
        observeGrowth(mem.object(dst));
        observeGrowth(mem.offset(dst));
        if (copy) {
          observeGrowth(mem.object(v));
          observeGrowth(mem.offset(v));
        } else {
          observeGrowth(v);
        }
        observeGrowth(len);
      }
      lifeChecks(c, guard, len, copy ? ArrayRef<Term>{dst, v} : ArrayRef<Term>{dst}, st);
      bool checkLength = false;
      if (copy)
        checkLength = lengthCheck(c, guard, len, {dst, v},
                                  "dereference failure: memcpy length exceeds object bounds",
                                  checks::Property::MemcpyBounds);
      else
        lengthCheck(c, guard, len, {dst},
                    "dereference failure: memset length exceeds object bounds",
                    checks::Property::MemsetBounds);
      std::optional<uint64_t> n = single(len, guard);
      std::optional<uint64_t> bound;
      if (!n) {
        Term extent = enc.resize(len, mem.pointerBits(), false);
        bound = rangeBound(extent, guard, {dst});
        // A pending copy bounds check already needs the guard and length.
        // Try to settle them before building partial element updates.
        if (!mem.canSkipLengthQuery(dst, bound, copy ? v : Term(), checkLength))
          n = single(len, guard, true);
      }
      if (t.isFalse(guard))
        return true;
      if (meteringGrowth && copy && pendingGrowth < foldBudget) {
        const APInt *object = t.constant(mem.object(v));
        const APInt *offset = t.constant(mem.offset(v));
        if (n && object && offset && object->getActiveBits() <= 64 &&
            offset->getActiveBits() <= 64) {
          uint64_t id = object->getZExtValue(), start = offset->getZExtValue();
          if (*n) {
            uint64_t last = start + std::min(*n - 1, UINT64_MAX - start);
            st.known.forRange(id, start, last, [&](auto, const memory::State::Cell &cell) {
              observeGrowth(cell.data);
              observeGrowth(cell.prov);
            });
          }
          if (const auto *cell = st.separate.find({id, 0})) {
            observeGrowth(cell->data);
            observeGrowth(cell->prov);
          }
        } else {
          observeGrowth(st.data);
          observeGrowth(st.prov);
        }
      }
      if (n) {
        if (*n)
          writes(c, guard, dst);
        if (copy)
          mem.copy(st, dst, v, *n);
        else
          mem.set(st, dst, enc.resize(v, 8, false), *n);
      } else {
        // Several sizes: the bytes below len change, at most as many as
        // dst's object has left where the solver shows len stays within it.
        len = enc.resize(len, mem.pointerBits(), false);
        writes(c, t.land(guard, t.lnot(t.eq(len, t.bv(0, len.width())))), dst);
        if (copy)
          mem.copy(st, dst, v, len, bound);
        else
          mem.set(st, dst, enc.resize(v, 8, false), len, bound);
      }
    } else if (name.starts_with("llvm.stackrestore")) {
      // Without the access checks nothing reads a stack object's life.
    } else {
      return false;
    }
    // memcpy, memmove and memset return their destination.
    if (!c.getType()->isVoidTy())
      enc.bind(&c, enc.value(c.getArgOperand(0)));
    return true;
  }

  // Gives argv[1..argc-1] an arbitrary order, as glibc's getopt may, by a
  // Benes network of free swaps: at stride one, each adjacent pair sends one
  // member to the odd positions and one to the even ones; the strides in
  // between permute each half on its own, and a second set of swaps at
  // stride one merges them. An odd element out stays with the even ones. An
  // argc of n takes about n log2 n swaps, and every slot's address is known.
  // False, with nothing done, where argc is not a positive constant or the
  // elements do not fit in argv's object: glibc may stop before the end.
  bool permuteArguments(CallBase &c, Term guard, memory::State &st) {
    Term argv = enc.value(c.getArgOperand(0));
    const APInt *argc = t.constant(enc.value(c.getArgOperand(1)));
    const APInt *room = t.constant(t.sub(mem.size(mem.object(argv)), mem.offset(argv)));
    Type *ty = PointerType::get(c.getContext(), 0);
    uint64_t bytes = mem.layout().getTypeStoreSize(ty).getFixedValue();
    if (!argc || !argc->isStrictlyPositive() || !room || room->udiv(bytes).ult(argc->getZExtValue()))
      return false;
    uint64_t n = argc->getZExtValue() - 1;
    auto slot = [&](uint64_t i) { return mem.advance(argv, t.bv((i + 1) * bytes, mem.pointerBits())); };
    SmallVector<Term> order;
    for (uint64_t i = 0; i < n; ++i) {
      storeChecks(c, guard, slot(i), bytes, st);
      order.push_back(mem.load(st, slot(i), ty));
    }
    auto swaps = [&](uint64_t stride) {
      for (uint64_t i = 0; i + stride < n; ++i) {
        if (i & stride)
          continue;
        Term swap = enc.fresh(Type::getInt1Ty(c.getContext()), "getopt_swap"), first = order[i];
        order[i] = t.ite(swap, order[i + stride], first);
        order[i + stride] = t.ite(swap, first, order[i + stride]);
      }
    };
    uint64_t stride = 1;
    for (; stride * 2 < n; stride *= 2)
      swaps(stride);
    for (; stride; stride /= 2)
      swaps(stride);
    for (uint64_t i = 0; i < n; ++i)
      mem.store(st, slot(i), order[i], ty);
    return true;
  }

  // The bytes of the string at p as terms, through the first known to be
  // zero (terminated), else the first limit ones, else all that are left of
  // its object (room). None unless p points into a known finite object with
  // at most `most` bytes left. Whether the object is valid and live is the
  // caller's to settle or check.
  struct StringBytes {
    SmallVector<Term, 32> bytes;
    uint64_t room;
    bool terminated = false;
  };
  std::optional<StringBytes> stringBytes(LLVMContext &ctx, Term p, memory::State &st,
                                         uint64_t limit = UINT64_MAX,
                                         uint64_t most = memory::Memory::MaxBytes) {
    const APInt *obj = t.constant(mem.object(p));
    const APInt *size = t.constant(mem.size(mem.object(p)));
    const APInt *off = t.constant(mem.offset(p));
    if (!obj || obj->isZero() || !size || !off || off->uge(*size) || (*size - *off).ugt(most))
      return std::nullopt;
    StringBytes s{{}, (*size - *off).getZExtValue()};
    Type *i8 = Type::getInt8Ty(ctx);
    for (uint64_t i = 0; i < std::min(s.room, limit) && !s.terminated; ++i) {
      s.bytes.push_back(enc.assuming(mem.load(st, mem.advance(p, t.bv(i, mem.pointerBits())), i8)));
      s.terminated = t.isTrue(t.eq(s.bytes.back(), t.bv(0, 8)));
    }
    return s;
  }

  // Where p's object is not valid and live: freed, read from bytes nothing
  // wrote, or a local whose life ended. A string read there fails at its
  // first byte.
  Term dead(Term p, const memory::State &st) {
    std::vector<uint64_t> locals;
    return enc.assuming(t.lor(t.lor(mem.freed(st, p), mem.garbage(p)),
                              mem.expired(st, p, locals)));
  }

  // How a library call reads a string.
  struct StringUse {
    Term precision;      // reads at most as many characters, when not negative
    bool first = false;  // check the first character's read too
    unsigned unit = 1;   // bytes of a character: 4 for wchar_t
    // The call converts the characters to the other width: one that is not
    // ASCII may fail, ending the call. Several bytes may make one wide
    // character, so the bytes read may exceed the precision; a wide
    // character makes at least one byte.
    bool converts = false;
    // Where the call is certain to reach the string. A bad read elsewhere
    // is not reported but leaves the run incomplete. Afterwards, where it is
    // certain to get past the string as well.
    Term *sure = nullptr;
  };

  // The string a library call reads at p: puts, fputs, perror, a %s of a
  // bodyless printf, which reads at most its precision in characters (C17
  // 7.21.6.1p8), and the strings of the other calls ir::stringOperands
  // names, which read through a zero. The first byte's read is checked here
  // when first, for the calls whose models do not read it; a dead object
  // fails there. A choice of pointers is read on each side under its
  // condition, and null, which glibc prints as (null), not at all.
  //
  // When no byte left of a live object can be the end, the read of the byte
  // after the object is what fails, as in strlenFunction: at room bytes past
  // p, room being the object's size less p's offset, a term when either is.
  // Each byte is a read term, so only the first MaxStringRead bytes are
  // searched where the object, its size and the offset are constants, and
  // MaxSymbolicStringRead otherwise: the solver takes time quadratic in the
  // bytes to refute the end check at a term offset (9 s for 1024), and a
  // program printing in a loop makes one per step (memsafety-cve's json-c
  // and stb took two and four times as long with 32 bytes, over the
  // timeout with 64). Where
  // the string may go on past the bytes searched, the walk is incomplete
  // (Options::incomplete): the run ends UNKNOWN unless a check fails.
  static constexpr uint64_t MaxStringRead = 4096, MaxSymbolicStringRead = 32;
  static constexpr unsigned MaxStringChoices = 64;
  // Under --ub-uninit-check, the bytes a library call reads at p where
  // guard holds must be initialised, as a load's are (checkInitRead).
  // Returns when they are, so that the read stops on a path where not.
  Term initialisedRead(const Instruction &c, Term guard, Term p, uint64_t bytes,
                       memory::State &st) {
    if (!opts.uninitCheck || !counts(false))
      return t.boolean(true);
    Term ok = mem.isInitialised(st, p, bytes);
    if (!t.isTrue(ok))
      assertion(c, t.land(guard, t.lnot(ok)), "read of uninitialised memory", "", nullptr,
                checks::Property::UninitialisedRead);
    return ok;
  }
  void stringRead(const Instruction &c, Term guard, Term p, memory::State &st, StringUse use) {
    unsigned leaves = MaxStringChoices;
    Term sure = t.boolean(true);
    if (!use.sure)
      use.sure = &sure;
    // This traversal only emits access, initialisation and incompleteness
    // checks; none affects a property that does not count memory accesses.
    if (accessChecked())
      stringRead(c, guard, p, st, use, leaves);
  }
  void stringRead(const Instruction &c, Term guard, Term p, memory::State &st,
                  const StringUse &use, unsigned &leaves) {
    Term ok, x, y, &sure = *use.sure;
    uint64_t limit = UINT64_MAX;
    if (const APInt *v = use.precision ? t.constant(use.precision) : nullptr)
      limit = v->isNegative() ? UINT64_MAX : v->getZExtValue();
    // Whether the precision lets the call read n characters and one more.
    auto within = [&](Term n) {
      if (!use.precision || (limit == UINT64_MAX && t.constant(use.precision)))
        return t.boolean(true);
      unsigned bits = std::max(n.width(), 32u);
      return t.lor(t.slt(use.precision, t.bv(0, 32)),
                   t.ult(enc.resize(n, bits, false), enc.resize(use.precision, bits, false)));
    };
    const bool exceeds = use.converts && use.unit == 1;
    guard = t.land(guard, within(t.bv(0, 32)));
    if (t.isFalse(guard) || t.isTrue(mem.equal(p, mem.null())))
      return;
    // A choice of offsets in one object is read as one symbolic offset:
    // json-c's print of a pointer some loop moved made a leaf per step.
    if (leaves > 1 && !t.constant(mem.object(p)) && pointerChoice(p, ok, x, y)) {
      --leaves;
      stringRead(c, t.land(guard, ok), x, st, use, leaves);
      stringRead(c, t.land(guard, t.lnot(ok)), y, st, use, leaves);
      return;
    }
    Term obj = mem.object(p), off = mem.offset(p), size = mem.size(obj);
    const APInt *o = t.constant(off), *n = t.constant(size);
    bool exact = t.constant(obj) && o && n;
    // An object not known, as of a pointer into one of more objects than
    // MaxStringChoices, would cost a search through all of them. Whether
    // the path reaches it only matters while the run is still complete:
    // json-c's prints, each of a choice of more pointers, made a query each.
    if (!t.constant(obj) && !incomplete() && unreachable(guard))
      return;
    if (use.first)
      readChecks(c, t.land(guard, sure), p, use.unit, st);
    // A zero in the last byte of p's object ends every string that starts
    // inside it, whichever object that is and however far the first zero
    // is: path, less the states where that byte is zero. The byte is read
    // from the memory of this point of the walk, so a write on only some
    // paths counts on those paths only, and bytes nothing wrote are not
    // known to be zero. The load is for the query alone: it is no read of
    // the program's, and makes no check. Under --ub-uninit-check the bytes
    // before the zero need their own checks, and in a program with threads
    // this memory lacks the other threads' writes, so nothing is taken away.
    // Nor is it for a wide string, which one zero byte does not end, or one
    // the call converts, whose characters settle what is sure afterwards.
    // Only the base case asks: a step still refuses the read, as going on
    // from an arbitrary state can cost far more than the bounds it delays.
    const bool byteEnds = !opts.induction && !opts.uninitCheck && !threads &&
                          use.unit == 1 && !use.converts;
    auto mayOverrun = [&](Term path) {
      if (!byteEnds || t.isFalse(path))
        return path;
      Term last = mem.advance(p, t.sub(t.sub(size, off), t.bv(1, mem.pointerBits())));
      Term byte = mem.load(st, last, Type::getInt8Ty(c.getContext()));
      return t.land(path, t.lnot(t.eq(byte, t.bv(0, 8))));
    };
    // Ask that before the search, whose loads and end check at a term offset
    // stay in the formula, where they can cost the solver more than all the
    // rest. A dead object or an offset past the end fails at the first byte,
    // which readChecks above or the call's model reads; where the call may
    // not get here, the search below leaves that case in doubt. Through a
    // pointer into one of many objects, this is all that can be shown.
    if (!exact && byteEnds && t.isTrue(sure) && (t.constant(obj) || !incomplete()) &&
        unreachable(mayOverrun(t.land(guard, t.ult(off, size)))))
      return;
    if (!t.constant(obj))
      return unchecked("a string read through a pointer into one of many objects at " +
                       ir::location(c).display());
    // all: p is in a live object and no byte searched before its end is
    // zero. bounded: the search reached the end, or a byte known zero.
    unsigned w = mem.pointerBits();
    Term all = t.land(t.land(guard, t.lnot(dead(p, st))),
                      enc.assuming(t.land(t.lnot(t.eq(obj, t.bv(0, obj.width()))),
                                          t.ult(off, size))));
    // doubt: a bad read the call may not get to.
    Term doubt = t.land(t.land(guard, t.lnot(sure)), t.lnot(all));
    Term room = enc.assuming(t.sub(size, off)), rest = t.boolean(false);
    Type *i8 = Type::getInt8Ty(c.getContext());
    Type *character = Type::getIntNTy(c.getContext(), 8 * use.unit);
    uint64_t i = 0, most = exact ? MaxStringRead : MaxSymbolicStringRead;
    if (!exceeds)
      most = std::min(limit, most);
    // A string literal or an object defined const keeps its initialiser's
    // bytes: a write into it fails a check of its own (writes), or is
    // assumed away where that check does not count. Its bytes in memory
    // may be choices of every write through an unknown pointer, which
    // made 27_exStbFb's prints of literals too hard to solve, and a load at
    // a term offset costs far more than comparing it with where the zero
    // bytes are (26_exStbKey's key names).
    std::optional<SmallVector<uint64_t, 1>> zeros;
    if (opts.pointerCheck) {
      auto ro = mem.readOnly(p);
      auto *data = ro.size() == 1 && t.isTrue(ro[0].second) &&
                           ro[0].first->hasDefinitiveInitializer()
                       ? dyn_cast<ConstantDataSequential>(ro[0].first->getInitializer())
                       : nullptr;
      if (data && data->getElementType() == character &&
          (use.unit == 1 || (o && o->urem(use.unit) == 0))) {
        zeros.emplace();
        for (uint64_t k = 0; k < data->getNumElements(); ++k)
          if (!data->getElementAsInteger(k))
            zeros->push_back(k * use.unit);
      }
    }
    // An object of known size has no byte past it, wherever p is in it.
    bool bounded = false;
    auto lastByte = [&] { return i * use.unit + use.unit - 1; };
    for (; i < most && !t.isFalse(all) && !bounded; ++i) {
      Term inside = enc.assuming(t.ult(t.bv(lastByte(), w), room));
      if ((bounded = t.isFalse(inside) || (n && n->ule(lastByte()))))
        break;
      Term at = mem.advance(p, t.bv(i * use.unit, w)), zero = t.boolean(false), ch;
      Term reads = t.land(t.land(all, inside), within(t.bv(i, 32)));
      Term initialised = initialisedRead(c, t.land(reads, sure), at, use.unit, st);
      doubt = t.lor(doubt, t.land(t.land(reads, t.lnot(sure)), t.lnot(initialised)));
      all = t.land(all, t.lor(t.lnot(inside), initialised));
      if (!zeros || use.converts)
        ch = enc.assuming(mem.load(st, at, character));
      if (!zeros)
        zero = t.eq(ch, t.bv(0, 8 * use.unit));
      for (uint64_t k : zeros ? *zeros : SmallVector<uint64_t, 1>())
        zero = t.lor(zero, t.eq(mem.offset(at), t.bv(k, w)));
      if (use.converts)
        sure = t.land(sure, t.lor(t.lnot(reads), t.ule(ch, t.bv(127, 8 * use.unit))));
      if (exceeds) // past the precision only a string of other characters is read
        all = t.land(all, t.lor(t.lnot(inside), t.lor(within(t.bv(i, 32)), t.lnot(sure))));
      all = t.land(all, t.lor(t.lnot(inside), t.lnot(zero)));
      bounded = t.isTrue(zero);
    }
    Term end = all;
    if (!bounded) {
      end = t.land(end, t.ule(room, t.bv(lastByte(), w)));
      rest = t.land(all, t.ugt(room, t.bv(lastByte(), w)));
      if (!exceeds)
        rest = t.land(rest, within(t.bv(i, 32)));
    }
    Term reached = within(use.unit == 1 ? room : t.lshr(room, t.bv(2, w)));
    Term bad = t.land(t.land(end, reached), sure);
    doubt = t.lor(doubt, t.land(t.land(end, t.lnot(sure)),
                                t.lor(t.boolean(exceeds), reached)));
    if (!t.isFalse(bad))
      accessChecks(c, bad, mem.advance(p, room), i8, st);
    if (!incomplete() && !unreachable(mayOverrun(rest)))
      unchecked("a string read with no end in the first " + std::to_string(i) +
                (use.unit == 1 ? " bytes" : " characters") + " searched at " +
                ir::location(c).display());
    if (!incomplete() && !unreachable(doubt))
      unchecked("a bad string read that a conversion before it may prevent at " +
                ir::location(c).display());
  }

  bool incomplete() const { return opts.incomplete && !opts.incomplete->empty(); }
  // A check the walk cannot make exactly, where it would count: the run
  // ends UNKNOWN unless a check fails (Options::incomplete).
  void unchecked(const std::string &why) {
    if (accessChecked())
      missed(why);
  }
  void missed(const std::string &why) {
    if (!opts.incomplete)
      throw Unsupported(why);
    if (opts.incomplete->empty())
      *opts.incomplete = why;
  }

  // p as ite(ok, x, y): a choice of pointers, or one of objects, with p's
  // offset taken from the same choice where it is one.
  bool pointerChoice(Term p, Term &ok, Term &x, Term &y) {
    if (t.choice(p, ok, x, y))
      return true;
    Term off = mem.offset(p), c, a, b;
    if (!t.projectedChoice(mem.object(p), ok, x, y))
      return false;
    if (!(t.projectedChoice(off, c, a, b) || t.sumChoice(off, c, a, b)) || c.id() != ok.id())
      a = t.given(off, ok, true), b = t.given(off, ok, false);
    x = mem.ptr(x, a);
    y = mem.ptr(y, b);
    return true;
  }

  // The array of strings an exec or posix_spawn call reads at a, its argv
  // or envp: POSIX makes each an array of pointers to strings ending with
  // a null pointer. Each pointer is read, through the null one, with the
  // checks storeChecks makes but the write's, so it must lie within the
  // array's object, and initialised. Linux takes a null array as empty.
  // Bound the walk by the largest possible suffix. The individual loads
  // still stop at the actual end on each path, even before this bound.
  void stringArrayRead(const Instruction &c, Term guard, Value *a, memory::State &st) {
    if (!accessChecked())
      return;
    Type *ptrTy = a->getType();
    uint64_t w = mem.layout().getTypeStoreSize(ptrTy).getFixedValue();
    // Of a pointer into the null object on one side, as an allocation that
    // may fail gives (with an offset, as argv + 1 of it), the other side;
    // that side is a null dereference unless it is null itself.
    Term p = enc.value(a), ok, x, y;
    const APInt *nullSide;
    if (t.choice(p, ok, x, y) && (nullSide = t.constant(mem.object(y))) && nullSide->isZero()) {
      if (!t.isTrue(mem.equal(y, mem.null())))
        assertion(c, t.land(guard, t.lnot(ok)), "dereference failure: NULL pointer", "",
                  &nullCheck[0], checks::Property::NullDereference);
      p = x, guard = t.land(guard, ok);
    }
    if (t.isFalse(guard) || t.isTrue(mem.equal(p, mem.null())))
      return;
    const APInt *obj = t.constant(mem.object(p));
    if (!obj || obj->isZero())
      throw Unsupported("an exec array of strings whose extent is not known");
    unsigned bits = mem.pointerBits();
    Term size = mem.size(mem.object(p)), off = mem.offset(p);
    Term room = enc.assuming(t.ite(t.ult(off, size), t.sub(size, off), t.bv(0, bits)));
    // The runtime imposes a lower bound on argc before any branch.
    // Combine it with signed path limits on argc for the size query.
    auto facts = enc.facts;
    if (positiveArgc && !t.constant(room))
      enc.learn(positiveArgc, facts);
    auto known = [&](const Term &v) { return enc.known(facts, v); };
    auto range = t.range(room, known);
    uint64_t bound = range ? range->hi : UINT64_MAX;
    if (!t.constant(room) && bound > MaxStringRead) {
      auto sizes = t.range(size, known);
      auto offsets = t.range(off, known);
      if (sizes)
        bound = sizes->hi - (offsets ? std::min(offsets->lo, sizes->hi) : 0);
      if (bound > MaxStringRead)
        throw Unsupported("an exec array of strings whose extent is not known");
    }
    for (uint64_t i = 0; !t.isFalse(guard); i += w) {
      Term at = mem.advance(p, t.bv(i, bits));
      // Check the first missing slot too, before restricting the load to
      // paths on which a complete pointer fits. This also prevents wrap.
      storeChecks(c, guard, at, w, st, false);
      if (bound < i + w)
        return;
      guard = t.land(guard, enc.assuming(t.uge(room, t.bv(i + w, bits))));
      if (t.isFalse(guard))
        return;
      if (i >= MaxStringRead)
        throw Unsupported("an exec array of strings too long to read");
      guard = t.land(guard, initialisedRead(c, guard, at, w, st));
      Term e = enc.assuming(mem.load(st, at, ptrTy));
      guard = t.land(guard, enc.assuming(t.lnot(mem.equal(e, mem.null()))));
      stringRead(c, guard, e, st, {.first = true});
    }
  }

  // A first-zero reduction over the remaining bytes of a finite object.
  // Reading terms is not executing reads. Interior reads are proved valid
  // by the constant object extent and lifetime; the remaining read check
  // is guarded by exactly the prefix for which the C loop reaches it.
  // A missing terminator reaches the same one-past-object read check.
  bool isHistoricalStringSummaryCall(const CallBase &c, const Function &callee) {
    if (accessChecked() || !ir::hasLibrarySemantics(callee) || c.hasOperandBundles())
      return false;
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.isByValArgument(i))
        return false;
    StringRef lib = ir::libraryName(callee);
    unsigned ptrBits = mem.pointerBits();
    if ((lib == "strchr" || lib == "strrchr") && c.arg_size() == 2 &&
        c.getType()->isPointerTy() && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isIntegerTy())
      return true;
    if (lib == "strstr" && c.arg_size() == 2 &&
        c.getType()->isPointerTy() && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isPointerTy())
      return true;
    if (lib == "memchr" && c.arg_size() == 3 &&
        c.getType()->isPointerTy() && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isIntegerTy() &&
        c.getArgOperand(2)->getType()->isIntegerTy())
      return true;
    if (lib == "strlen" && c.arg_size() == 1 &&
        c.getType()->isIntegerTy(ptrBits) && c.getArgOperand(0)->getType()->isPointerTy())
      return true;
    if (lib == "strnlen" && c.arg_size() == 2 &&
        c.getType()->isIntegerTy(ptrBits) && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isIntegerTy())
      return true;
    if (lib == "strcmp" && c.arg_size() == 2 &&
        c.getType()->isIntegerTy(32) && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isPointerTy())
      return true;
    if ((lib == "strncmp" || lib == "memcmp" || lib == "bcmp") && c.arg_size() == 3 &&
        c.getType()->isIntegerTy(32) && c.getArgOperand(0)->getType()->isPointerTy() &&
        c.getArgOperand(1)->getType()->isPointerTy() &&
        c.getArgOperand(2)->getType()->isIntegerTy())
      return true;
    return false;
  }

  // One-step sound summary for read-only library string search/length/compare
  // calls when a pointer operand may be historical. Returns nullopt when no
  // pointer operand can be historical.
  std::optional<Term> historicalStringCall(CallBase &c, Function &callee,
                                           Term guard, memory::State &st) {
    Term old = t.boolean(false);
    for (const Value *arg : c.args())
      if (arg->getType()->isPointerTy() && mayBeHistorical(arg))
        old = t.lor(old, mem.historical(enc.value(arg)));
    old = enc.assuming(old);
    if (t.isFalse(old))
      return std::nullopt;
    if (onHistory) onHistory(&c);
    LLVMContext &ctx = c.getContext();
    unsigned ptrBits = mem.pointerBits();
    Type *ptrIntTy = IntegerType::get(ctx, ptrBits);
    Type *i8 = Type::getInt8Ty(ctx);
    StringRef lib = ir::libraryName(callee);
    Term p0 = enc.value(c.getArgOperand(0));

    Term histResult;
    if (lib == "strchr" || lib == "strrchr" || lib == "strstr" || lib == "memchr") {
      Term found = t.eq(enc.fresh(Type::getInt1Ty(ctx), "history.search.found"), t.bv(1, 1));
      Term delta = enc.fresh(ptrIntTy, "history.search.off");
      Term off = mem.offset(p0);
      Term end = t.add(off, delta);
      Term inRange = t.land(t.uge(end, off), t.ult(end, mem.size(mem.object(p0))));
      // A summary tag does not give the extent of this generation.
      // An overflow check can depend on the offset of a returned match.
      if (opts.property == Property::NoOverflow)
        inRange = t.lor(mem.historical(p0), inRange);
      if (lib == "memchr") {
        Term n = enc.resize(enc.value(c.getArgOperand(2)), ptrBits, false);
        inRange = t.land(inRange, t.ult(delta, n));
      }
      histResult = t.ite(t.land(found, inRange), mem.advance(p0, delta), mem.null());
    } else if (lib == "strlen") {
      histResult = enc.fresh(c.getType(), "history.strlen");
    } else if (lib == "strnlen") {
      Term max = enc.resize(enc.value(c.getArgOperand(1)), ptrBits, false);
      Term len = enc.fresh(c.getType(), "history.strnlen");
      histResult = t.ite(t.ule(len, max), len, max);
    } else {
      Term cmp = enc.fresh(c.getType(), "history.strcmp");
      if (lib == "strncmp" || lib == "memcmp" || lib == "bcmp") {
        Term n = enc.value(c.getArgOperand(2));
        cmp = t.ite(t.eq(n, t.bv(0, n.width())), t.bv(0, c.getType()->getIntegerBitWidth()), cmp);
      }
      histResult = cmp;
    }

    enc.bind(&c, histResult);
    return guard;
  }

  // Under properties that do not count that check, require a terminator
  // proof instead: an uncounted invalid read must not restrict later paths.
  bool strlenFunction(CallBase &c, Term guard, memory::State &st) {
    if (opts.uninitCheck || c.arg_size() != 1 || !c.getType()->isIntegerTy(mem.pointerBits()) ||
        !c.getArgOperand(0)->getType()->isPointerTy())
      return false;
    Term p = enc.value(c.getArgOperand(0));
    // Let the model perform its dereference instrumentation for pointers
    // whose validity or lifetime is not already settled.
    auto string = stringBytes(c.getContext(), p, st);
    if (!string || !t.isFalse(dead(p, st)))
      return false;
    Type *i8 = Type::getInt8Ty(c.getContext());
    auto &[bytes, bound, terminated] = *string;
    // Concrete strings keep their cheap, folding C model.
    if (all_of(bytes, [&](Term x) { return t.constant(x); }))
      return false;
    unsigned bits = c.getType()->getIntegerBitWidth();
    // Keep the first-zero mux just wide enough for its sentinel. Test
    // termination directly instead of comparing the full mux result.
    unsigned width = std::bit_width(bytes.size());
    Term result = t.bv(bytes.size(), width);
    Term anyZero = t.boolean(terminated);
    for (uint64_t i = bytes.size(); i-- > 0;) {
      Term zero = t.eq(bytes[i], t.bv(0, 8));
      result = t.ite(zero, t.bv(i, width), result);
      if (!terminated) anyZero = t.lor(anyZero, zero);
    }
    result = enc.resize(result, bits, false);
    Term missing = t.lnot(anyZero);
    bool heap, scalar;
    bool checksEnd = accessChecked() &&
        t.isTrue(enc.assuming(mem.outOfBounds(
            mem.advance(p, t.bv(bound, mem.pointerBits())), 1, heap, scalar)));
    if (!checksEnd && !t.isFalse(missing)) {
      t.preserveQueryState();
      if (encode::checked(s, s.checkSatAssuming({t.queryTerm(guard), t.queryTerm(missing)})) !=
          camada::CheckResult::UNSAT)
        return false;
    }
    // This read is reached iff there is no terminator in the object. Its
    // failure already settles the requested property; no defined execution
    // returns from this arm. Do not invent a zero just beyond the object.
    if (!t.isFalse(missing))
      accessChecks(c, t.land(guard, missing),
                   mem.advance(p, t.bv(bytes.size(), mem.pointerBits())), i8, st);
    if (!t.isFalse(missing))
      result = t.ite(missing, enc.fresh(c.getType(), "strlen_invalid"), result);
    enc.bind(&c, result);
    return true;
  }

  // memcmp and bcmp (find false) or memchr (find true) over their n bytes as
  // one term: the difference of the first differing bytes as unsigned
  // chars, or a pointer to the first byte equal to (unsigned char)c, else
  // null. False when the call has another shape or n has no usable bound.
  bool stringFunction(CallBase &c, bool find, Term guard, memory::State &st) {
    if (c.arg_size() != 3 || !c.getArgOperand(0)->getType()->isPointerTy() ||
        !c.getArgOperand(2)->getType()->isIntegerTy() ||
        !(find ? c.getArgOperand(1)->getType()->isIntegerTy() && c.getType()->isPointerTy()
               : c.getArgOperand(1)->getType()->isPointerTy() && c.getType()->isIntegerTy(32)))
      return false;
    Term a = enc.value(c.getArgOperand(0)), other = enc.value(c.getArgOperand(1));
    Term n = enc.value(c.getArgOperand(2));
    std::optional<uint64_t> bytes =
        find ? rangeBound(n, guard, {a}) : rangeBound(n, guard, {a, other});
    if (!bytes)
      return false;
    // rangeBound takes a constant n as it is, and only memcmp has a check of
    // its length. The model's loop checks a memchr that may leave the object.
    if (find && accessChecked() && t.constant(n)) {
      const APInt *size = t.constant(mem.size(mem.object(a))), *off = t.constant(mem.offset(a));
      if (!size || !off || off->ugt(*size) || (*size - *off).ult(*bytes))
        return false;
    }
    Type *i8 = Type::getInt8Ty(c.getContext());
    Term ch;
    if (find)
      ch = enc.resize(other, 8, false);
    // Scan until the first definite match or difference. Rebuild symbolic
    // choices backwards so the earliest deciding byte remains outermost.
    SmallVector<std::pair<Term, Term>, 8> choices;
    for (uint64_t i = 0; i < *bytes; ++i) {
      Term in = t.ult(t.bv(i, n.width()), n);
      if (t.isFalse(in))
        break;
      Term at = mem.advance(a, t.bv(i, mem.pointerBits()));
      Term x = mem.load(st, at, i8);
      Term y = find ? ch : mem.load(st, mem.advance(other, t.bv(i, mem.pointerBits())), i8);
      Term equal = t.eq(x, y);
      Term decides = find ? equal : t.lnot(equal);
      Term take = t.land(in, decides);
      // Unsigned byte differences range from -255 to 255.
      if (!t.isFalse(take))
        choices.emplace_back(take, find ? at : t.sub(t.zext(x, 1), t.zext(y, 1)));
      if (t.isTrue(decides))
        break;
    }
    Term r = find ? mem.null() : t.bv(0, 9);
    for (auto &[take, value] : reverse(choices))
      r = t.ite(take, value, r);
    enc.bind(&c, find ? r : t.sext(r, 23));
    return true;
  }

  // How many bytes a range of n bytes at the pointers ptrs can cover: n when
  // it is a constant, else the fewest bytes left in their objects, when
  // these are constants and the path's bounds or the solver show n stays
  // within them on this path (a larger n reads past an object, which the
  // model's loop does byte by byte). None past Memory::MaxBytes.
  std::optional<uint64_t> rangeBound(Term n, Term guard,
                                     std::initializer_list<Term> ptrs) {
    if (const APInt *k = t.constant(n))
      return k->ule(memory::Memory::MaxBytes) ? std::optional(k->getZExtValue()) : std::nullopt;
    uint64_t bound = memory::Memory::MaxBytes;
    for (const Term &p : ptrs) {
      const APInt *size = t.constant(mem.size(mem.object(p))), *off = t.constant(mem.offset(p));
      if (!size || !off || off->ugt(*size))
        return std::nullopt;
      bound = std::min(bound, (*size - *off).getZExtValue());
    }
    Term over = enc.assuming(t.ugt(n, t.bv(bound, n.width())));
    if (t.isFalse(over))
      return bound;
    t.preserveQueryState();
    if (encode::checked(s, s.checkSatAssuming({t.queryTerm(guard), t.queryTerm(over)})) !=
        camada::CheckResult::UNSAT)
      return std::nullopt;
    return bound;
  }

  // free(p), or with release false only its checks: realloc's model checks
  // p first, as an invalid p is undefined even where the new allocation
  // fails (C17 7.22.3.5p3). The checks are ESBMC's pointer checks on free,
  // off with --ub-pointer-check=false. The path goes on only where the free is
  // valid, so a later free does not report the same object again; a free
  // whose checks do not count still releases, but prunes nothing.
  Term free(CallBase &c, Term guard, memory::State &st, bool release) {
    // No allocation-lifetime events are needed by the text trace: conservatively
    // omit all holder names if any visited path releases an object.
    if (release)
      trace.heapAliases = false;
    Term p = enc.value(c.getArgOperand(0));
    if (opts.pointerCheck && (opts.property == Property::All || opts.property == Property::ValidFree ||
                              opts.property == Property::ValidMemSafety)) {
      const Instruction &at = c.getDebugLoc() || !site ? c : *site;
      memory::Memory::InvalidFree bad = mem.invalidFree(st, p);
      // A certified header value is either null or a live heap base.
      if (opts.induction && liveHeaderBase(c))
        bad.integer = bad.nonHeap = bad.offset = bad.dead = t.boolean(false);
      std::tuple<Term, const char *, checks::Property> reasons[] = {
          {bad.integer, "dereference failure: invalid pointer freed",
           checks::Property::InvalidFree},
          {bad.nonHeap, "dereference failure: free() of non-dynamic memory",
           checks::Property::FreeNonDynamic},
          {bad.offset, "Operand of free must have zero pointer offset",
           checks::Property::FreeOffset},
          {bad.dead, "dereference failure: invalidated dynamic object freed",
           checks::Property::DoubleFree}};
      Term valid = t.boolean(true);
      for (auto &[why, comment, kind] : reasons) {
        Term violated = t.land(guard, why);
        if (t.isFalse(violated))
          continue;
        assertion(at, violated, comment, "", comment, kind);
        valid = t.land(valid, t.lnot(why));
      }
      enc.learn(valid, enc.facts);
      guard = t.land(guard, valid);
    }
    if (release) {
      if (opts.induction && mem.hasHistory() && mayBeHistorical(c.getArgOperand(0))) {
        Term old = mem.historical(p);
        if (!t.isFalse(old)) {
          // Do not mark a summary tag dead: another generation from the same
          // site may remain live. Release only concrete objects.
          Term saved = mem.getContext();
          mem.setContext(t.land(saved, t.lnot(old)));
          mem.free(st, p);
          mem.setContext(saved);
          return guard;
        }
      }
      mem.free(st, p);
    }
    return guard;
  }

  // malloc and calloc return null when the object does not fit in the
  // address space, or calloc's size overflows (C23 7.24.3.2). Like ESBMC by
  // default, malloc may also fail anyway unless --force-malloc-success.
  void allocateHeap(CallBase &c, StringRef name, Term guard, memory::State &st) {
    unsigned bits = mem.pointerBits();
    bool isCalloc = name == "calloc";
    Term size = enc.resize(enc.value(c.getArgOperand(0)), bits, false);
    Term ok = t.boolean(true);
    if (isCalloc) {
      Term count = size;
      size = enc.resize(enc.value(c.getArgOperand(1)), bits, false);
      ok = t.lnot(t.umulo(count, size));
      size = t.mul(count, size);
    }
    ok = t.land(ok, mem.fits(size));
    if (!opts.forceMallocSuccess && !failureExits(c) && !storedFailureExits(c, st))
      ok = t.land(ok, enc.fresh(Type::getInt1Ty(c.getContext()), "malloc_succeeds"));
    size_t firstObject = mem.objectCount();
    Term reused;
    if (threads && mem.reuseFreed)
      reused = enc.fresh(Type::getInt1Ty(c.getContext()), "sc_heap_reused");
    mem.observing = observed(&c);
    Term p = mem.allocate(size, HeapAlign, t.land(guard, ok), true, memory::Memory::Kind::Heap,
                          &st, reused, /*freshStack=*/false, t.isTrue(ok));
    trace.heapObjects(firstObject, mem.objectCount());
    if (threads || mutexOnly) {
      threadHeap.push_back({p, t.land(guard, ok), trace.clock, reused});
      if (isCalloc) mem.fill(threadInitial, p, t.bv(0, 8));
      else mem.markGarbage(threadInitial, p);
    }
    if (isCalloc) {
      // A size that is not constant gets a constant array of zeros, whatever
      // it is on the path. A product beyond the largest object makes ok
      // false: nothing to zero.
      const APInt *n = t.constant(size);
      if (!n)
        mem.fill(st, p, t.bv(0, 8));
      else if (!t.isFalse(ok))
        mem.set(st, p, t.bv(0, 8), n->getZExtValue());
    } else {
      mem.markGarbage(st, p);
      if (opts.uninitCheck)
        mem.markUninitialised(st, p);
    }
    enc.bind(&c, t.ite(ok, p, mem.null()));
  }

  function_ref<void(unsigned)> onFold;
  function_ref<void(const Instruction *)> onHistory;
  Options opts;
  encode::Encoder &enc;
  memory::Memory &mem;
  encode::Terms &t;
  camada::SMTSolver &s;
  checks::Checks &checks;
  Trace &trace;
  // A summary writes the whole array at once, which another thread could
  // see half written.
  bool threads;
  // Scalar transitions and nested frame probes have no entry walk.
  ModuleCache privateCache;
  ModuleCache::Facts &statics;
  // A failed remainder probe depends on this walk. Keep the bound-specific
  // work estimates here too so the shared cache cannot grow with retries.
  DenseMap<const Loop *, bool> restIterated;
  DenseMap<std::pair<const Loop *, unsigned>, std::pair<uint64_t, uint64_t>> boundedLoop;
  bool incremental;
  const Function *entryFn = nullptr;
  SmallVector<const Value *, 4> historySites;
  DenseMap<const Value *, SmallVector<unsigned, 2>> historyRows;
  DenseMap<const Value *, bool> historical;
  size_t openClaims = 0; // claims made whose violation did not fold to false
  // Shared logical growth allowance; each loop also has a storage allowance.
  unsigned foldBudget = std::min(opts.maxBoundedUnroll, opts.foldedTermBudget);
  // Preserve main's bounded prefix before spending the general growth allowance.
  unsigned prefixBudget = std::min(opts.maxBoundedUnroll, opts.foldedTermBudget);
  bool meteringGrowth = false, opaquePublicAddress = false;
  std::optional<std::pair<size_t, Loop *>> instructionMeter;
  llvm::DenseSet<uint64_t> growthTerms;
  size_t chargedSymbols = t.symbolCount();
  size_t pendingGrowth = 0;
  DenseMap<const Loop *, bool> stateCycles;
  DenseMap<const Loop *, InductionStorage> inductionStorageEntries;
  uint64_t rangeObservations = 0;
  std::optional<uint64_t> storageWindow;
  uint64_t storageWindowInstructions = 0;
  memory::Memory::LeakGraph exitGraph;
  DenseMap<unsigned, Term> leakGuards;
  struct Stopped {
    memory::Memory::LeakGraph exitGraph;
    DenseMap<unsigned, Term> leakGuards;
    Frame frame;
    uint64_t pathCuts = 0;
    Loop *loop = nullptr;
    unsigned iteration = 0;
    bool foldedContinuation = false;
    CallBase *call = nullptr;
    Term guard;
    memory::State mem;
    encode::Encoder::Facts facts;
    SmallVector<Caller, 4> callers;
    SmallVector<Function *, 8> stack;
    SmallVector<VarArgs, 2> varArgs;
    const CallBase *reachError = nullptr;
    const CallBase *site = nullptr;
    size_t checks = 0, entryProbes = 0, trace = 0;
    SmallVector<encode::Term, 16> violated;
    DenseMap<ClaimKey, unsigned> claims;
    DenseMap<CandidateClaimKey, unsigned> candidateClaims;
    DenseMap<const CallBase *, unsigned> recursionNumber;
    DenseMap<const Function *, unsigned> recursionsIn;
    SmallPtrSet<const Loop *, 8> summarised;
    DenseSet<const Loop *> recurrentSetsTried;
    std::optional<encode::Encoder::CheckpointMark> bindingsMark;
    DenseMap<const Value *, Shadow> shadows;
    uint64_t epoch = 0;
    std::optional<encode::Terms::ConstraintMark> constraints;
    std::optional<memory::Memory::LayoutMark> layout;
    memory::Memory::ObjectMark memMark;
    bool immediate = false;
  };
  std::optional<Stopped> stopped;
  SmallVector<Caller, 4> callStack;
  std::optional<PendingCall> pendingCall;
  bool truncatedInner = false;
  bool retryFrame = false;
  // Cuts that stopped a reachable path, for the finished-loop evidence.
  uint64_t pathCuts = 0;
  // The deepest iteration printed per loop (Options::showIterations).
  DenseMap<const Loop *, unsigned> shownIterations;
  bool mutexOnly = false;
  bool abstractSynchronization = false;
  std::vector<Term> abstractSyncObjects;
  bool standardStreamsIntact = true;
  SmallVector<std::pair<Term, uint64_t>, 4> prefixOpaqueObjects;
  concurrency::Events events;
  bool pendingLocal = false;
  size_t currentEvent = 0, atomicGate = 0;
  Term atomicObject;
  bool atomicRegions = false, atomicBalanced = true;
  DenseMap<const Instruction *, unsigned> atomicDepth;
  std::vector<Term> atomicInvalid;
  std::vector<size_t> atomicStarts;
  std::vector<std::pair<Term, Term>> mutexObjects;
  struct MutexCertificate { unsigned thread; Term identity, held, initialized; };
  std::vector<MutexCertificate> mutexCertificates;
  struct RwlockCertificate { unsigned thread; Term identity, read, write; };
  std::vector<RwlockCertificate> rwlockCertificates;
  struct LockWait { unsigned thread; Term identity, guard; CallBase *call; };
  std::vector<LockWait> lockWaits;
  Term mainExited;
  std::vector<std::pair<size_t, bool>> mutexUses;
  DenseSet<size_t> acquisitions, releases;
  std::vector<size_t> mutexDestructions;
  std::vector<std::pair<size_t, Term>> condDestructions;
  struct MutexAttempt { Term identity, guard, clock; };
  std::vector<MutexAttempt> mutexAttempts;
  Term defaultThreadStackSize;
  std::vector<SyncObject> syncObjects;
  std::vector<std::pair<size_t, bool>> syncUses;
  struct CondWait { Term pointer, mutex, guard, start, end, completed; unsigned thread; };
  std::vector<CondWait> condWaits;
  DenseSet<const Loop *> conditionWaitLoops;
  std::vector<size_t> barrierArrivals;
  struct BarrierResume { Term identity, ticket, guard, clock, choice, count; };
  std::vector<BarrierResume> barrierResumes;
  std::vector<Term> synchronizationInvalid, handleInvalid;
  std::vector<std::pair<Term, Term>> threadHandleGuards;
  Function *threadMain = nullptr;
  Argument *scanArgv = nullptr;
  Term scanArgc, positiveArgc;
  DenseMap<unsigned, std::pair<Term, Term>> argumentScans;
  Term threadAttempt;
  bool forwardPrefix = false;
  bool prefixMemoryInvalid = false;
  memory::State threadInitial;
  // Declarations retain their main-thread pointer; worker bindings are temporary.
  SmallVector<std::pair<const GlobalVariable *, Term>, 4> exposedTLS;
  struct TLSCopy { unsigned owner; Term pointer; const GlobalVariable *global; };
  SmallVector<TLSCopy, 4> tlsCopies;
  SmallVector<Term, 4> threadLocalGlobals;
  std::optional<memory::State> threadExitState;
  struct TimedPointer { Term pointer, guard, clock; };
  std::vector<TimedPointer> fieldUses, handleCreates;
  struct ThreadAllocation { Term pointer, guard, clock, reused; };
  std::vector<ThreadAllocation> threadHeap;
  struct ThreadFree { Term pointer, guard, clock, invalid; };
  std::vector<ThreadFree> threadFrees;
  std::vector<std::pair<Term, Term>> threadExitRoots;
  struct ThreadAddress { Term address, pointer, clock; };
  std::vector<ThreadAddress> threadAddresses;
  struct ThreadMemoryAccess {
    Term pointer, guard, clock;
    uint64_t bytes;
    bool write;
    Term invalid;
    const Instruction *inst = nullptr;
    size_t event = 0;
    Term written, atomic;
    SmallVector<Term, 1> locks;
  };
  std::vector<ThreadMemoryAccess> threadMemoryAdmission;
  std::vector<size_t> threadMemoryEvents;
  // The storage each memory event may access, from its address's complete
  // points-to set. Sets that share a site join one region. Without a
  // complete set for every access, all of them stay in one unknown region.
  EquivalenceClasses<const Value *> eventRegions;
  std::vector<std::pair<size_t, const Value *>> eventSites;
  bool eventRegionsUnknown = false;
  struct PublishedPointer { Term guard, pointer, clock; };
  std::vector<PublishedPointer> threadPointers;
  SmallPtrSet<const Value *, 8> auditedArguments, numericArguments;
  DenseMap<const Value *, Term> copiedProvenance;

  struct ThreadReturn { Term guard, value; size_t event; };
  struct Worker {
    Function *function;
    Term argument, guard;
    size_t create;
    unsigned parent = 0;
    size_t end = 0;
    Term result, defined;
    Term address; // of the result, once a join result's address is asked for
    std::vector<ThreadReturn> returns;
    // The creator's mutex initialization certificates at the create.
    std::vector<std::pair<Term, Term>> initialized;
  };
  Term undefinedThreadResult;
  std::vector<Worker> workers;
  struct LifecycleCall {
    Term handle, result, guard, attempt;
    size_t event;
    CallBase *call;
    bool observed;
    bool detach = false;
    Term address{}; // the result's own address symbol, if anything read it
  };
  std::vector<LifecycleCall> lifecycle;
  std::vector<ThreadReturn> threadReturns;
  struct ProcessExit { size_t event; bool normal; };
  std::vector<ProcessExit> processExits;
  SmallVector<Term, 4> threadHandles;
  SmallVector<const CallBase *, 2> selfHandles;
  SmallPtrSet<const ICmpInst *, 4> handleComparisons;
  SmallVector<ThreadCopy, 4> threadCopies;
  DenseMap<const void *, Term> pointerStores;
  DenseMap<const void *, std::pair<Term, Term>> pointerLoads;
  SmallVector<std::pair<const LoadInst *, Term>, 8> threadLoads;
  SmallVector<std::pair<const StoreInst *, Term>, 8> threadStores;
  struct HandleRead {
    const LoadInst *load;
    Term completed, attempt, initialized;
  };
  std::vector<HandleRead> threadReadAdmission;
  DenseMap<const LoadInst *, SmallVector<size_t, 1>> readIndices;
  SmallVector<std::pair<unsigned, Term>, 4> threadLocals;
  bool trackExitRoots = false;
  Function *proofFunction = nullptr;
  FunctionInfo *proofInfo = nullptr;
  DenseMap<const Value *, unsigned> owns;       // ownsArrays, per alloca and global
  DenseMap<const Instruction *, bool> renewing; // renews, per lifetime.start
  DenseMap<const Value *, bool> noPointers;         // holdsNoPointers, per alloca and global
  DenseMap<const Value *, std::optional<FieldLayout>> fieldLayouts;
  DenseMap<const Function *, RustCallInfo> rustCalls;
  DenseMap<const BasicBlock *, unsigned> endRegions; // endRegion, where it does not depend on the budget
  DenseMap<const Value *, bool> copies;   // copyOnly, per load, argument and call
  DenseMap<const Value *, Shadow> shadows;
  DenseMap<const Value *, std::optional<NamedObject>> namedObjects;
  DenseMap<std::pair<const DILocation *, const Function *>, uint32_t> locIds;
  DenseMap<const DbgRecord *, std::optional<CachedDbgAssign>> dbgAssigns;
  DenseMap<const Function *, DenseMap<ir::DebugRootVariable, bool>> rootVariables;
  DenseMap<const Function *, RootValues> rootValueCache;
  DenseMap<const CondBrInst *, std::optional<CachedBranchSite>> branchSites;
  DenseMap<const CallBase *, CachedNondetSite> nondetSites;
  SmallVector<Function *, 8> stack;
  SmallVector<VarArgs, 2> varArgs; // of the variadic frames on the stack, innermost last
  // The call to the reach_error being walked, if any: the witness puts a
  // violation inside it at the call, the violation unreach-call names.
  const CallBase *reachError = nullptr;
  // The innermost call on the stack with a debug location: a check in a
  // library model, which has none, is reported there.
  const CallBase *site = nullptr;
  DenseMap<ClaimKey, unsigned> claims; // source construct -> index in checks
  DenseMap<CandidateClaimKey, unsigned> candidateClaims; // candidate id & loop -> index in checks
  const char literals = 0; // what the checks of writes into string literals check
  DenseMap<const CallBase *, unsigned> recursionNumber;
  DenseMap<const Function *, unsigned> recursionsIn;
  SmallPtrSet<const Function *, 8> warned;
  // Calls to __vereda_unknown_target warned once per instruction (not per
  // callee type), so the user sees each call site of the pointer.
  SmallPtrSet<const Instruction *, 8> warnedUnknownTarget;
  DenseSet<const void *> unsatGuards;
  DenseSet<const void *> satGuards;
  uint64_t satEpoch = 0;
  // The symbolic iteration and its guarded final value.
  struct Summarising {
    Term index;
    MutableArrayRef<Output> outputs{};
    Term target{}, value{}, written{}, touched{};
    SmallPtrSet<const Instruction *, 4> copies{};
    bool filtered = false;
    bool periodic = false;
    bool address = false; // a store may write an address (mayBeAddress)
    SmallVector<Term, 2> inputs{};
    DenseMap<const LoadInst *, Term> linearReads{};
    unsigned nondets = 0; // nondet calls walked, which names their arrays
  };
  std::optional<Summarising> summary;
  // The terms of the values the loop being summarised takes from outside
  // it, by their SCEVs.
  DenseMap<const SCEV *, Term> inputs;
  SmallPtrSet<const Instruction *, 32> prefixProducts;
  unsigned prefixCount = 0;
  struct Fold { Term element, trips, total; };
  SmallVector<Fold, 4> folds;
  DenseMap<unsigned, Term> foldIndices;
  unsigned summaryCount = 0; // names each summary's fresh symbols
  SmallPtrSet<const Loop *, 8> summarised;
  // The loop walked as transitions (iterate()), and the one being walked.
  const BasicBlock *iterated = nullptr;
  DenseMap<Function *, std::map<std::vector<const void *>, Term>> callResults;
  std::vector<Transition> *transitions = nullptr;
  Transition *iterating = nullptr;
  Loop *rankingLoop = nullptr;
  SmallVector<std::pair<Term, Type *>, 4> rankReads;
  Loop *inductionLoop = nullptr;
  DenseSet<Loop *> inductionInnerLoops;
  DenseSet<std::pair<const Function *, unsigned>> inductionContexts;
  bool checkingInduction = false;
  bool exactNest = false;
  uint64_t finishedNest = 0; // the base bound of the enclosing finished loop
  SmallVector<Arrival, 2> inductionEntry;
  bool assumingIteration = false;
  Term assumedViolations;
  // What a call without a body may write besides its arguments' objects:
  // errno, and the writable globals the program declares without defining,
  // except the models' stdin, stdout and stderr objects, whose contents no
  // program reads and which a call that gets the stream writes anyway.
  GlobalVariable *errnoObject = nullptr;
  // A byte-validated inverse of a completed buffered integer conversion.
  struct IntegerText {
    std::string format;
    Term value, guard;
    SmallVector<Term, 24> bytes;
  };
  SmallVector<IntegerText, 4> integerTexts;
  // Whether unseen code may have changed the locale on any walked path.
  bool localeUnknown = false;
  SmallVector<GlobalVariable *, 4> externs;
};

} // namespace

class TransitionAnalysis {
public:
  Function &function;
  FunctionInfo info;
  TransitionAnalysis(Function &f, DominatorTree &dt, LoopInfo &li, analysis::Loops &loops)
      : function(f), info(f, dt, li, loops) {}
};

std::shared_ptr<TransitionAnalysis> transitionAnalysis(
    Function &f, DominatorTree &dt, LoopInfo &li, analysis::Loops &loops) {
  return std::make_shared<TransitionAnalysis>(f, dt, li, loops);
}

struct Incremental::Impl {
  Function &entry;
  Walk walk;
  bool historicalRefusal = false;
  Impl(Function &entry, const Options &opts, encode::Encoder &enc, memory::Memory &mem,
       checks::Checks &checks, Trace &trace)
      : entry(entry), walk(*entry.getParent(), opts, enc, mem, checks, trace, true, &entry) {}
};

Incremental::Incremental(Function &entry, const Options &opts, encode::Encoder &enc,
                         memory::Memory &mem, checks::Checks &checks, Trace &trace)
    : impl(std::make_unique<Impl>(entry, opts, enc, mem, checks, trace)) {}

Incremental::~Incremental() = default;

void Incremental::dischargeProgramCheck(size_t index) {
  impl->walk.dischargeProgramCheck(index);
}

bool Incremental::resumable() const {
  return !impl->historicalRefusal && impl->walk.resumable();
}

bool Incremental::coversEntry(const BasicBlock *header, unsigned depth) const {
  return resumable() && impl->walk.coversEntry(header, depth);
}

bool Incremental::foldedContinuation() const {
  return resumable() && impl->walk.foldedContinuation();
}

Error Incremental::advance(unsigned bound, function_ref<void(unsigned)> onFold,
                           function_ref<void(const Instruction *)> onHistory) {
  if (impl->historicalRefusal)
    return Error::success();
  try {
    impl->walk.advance(impl->entry, bound, onFold, onHistory);
    impl->walk.finishLeaks();
    impl->walk.report();
  } catch (const HistoricalObservationRefused &) {
    impl->historicalRefusal = true;
  } catch (const Unsupported &e) {
    return createStringError(inconvertibleErrorCode(), "unsupported: %s", e.what());
  }
  return Error::success();
}

std::optional<encode::Term> candidateViolationAt(const analysis::Candidate &c,
                                               const Candidates::BaseVisit &visit,
                                               encode::Terms &t) {
  if (c.allowed.empty() || c.ifSignedLE)
    return std::nullopt;
  unsigned width = c.allowed.front().getBitWidth();
  if (c.modulus && (c.modulus->getBitWidth() != width || c.modulus->isZero()))
    return std::nullopt;
  if (any_of(c.allowed, [&](const ConstantRange &r) { return r.getBitWidth() != width; }))
    return std::nullopt;
  auto in = linearCandidateHolds(t, c, [&](const Value *v) -> encode::Term {
    if (auto *constant = dyn_cast<ConstantInt>(v))
      return t.bv(constant->getValue());
    auto it = visit.values.find(v);
    return it == visit.values.end() ? encode::Term{} : it->second;
  });
  if (!in)
    return std::nullopt;
  return t.land(visit.guard, t.lnot(in));
}

Error walk(Function &entry, const Options &opts, encode::Encoder &enc, memory::Memory &mem,
           checks::Checks &checks, Trace &trace) {
  try {
    Walk w(*entry.getParent(), opts, enc, mem, checks, trace, false, &entry);
    w.entry(entry);
    w.finishLeaks();
    w.report();
  } catch (const Unsupported &e) {
    return createStringError(inconvertibleErrorCode(), "unsupported: %s", e.what());
  }
  return Error::success();
}

// The first incoming edge discovered for each function leads back along
// the discovery tree. Even a recursive graph has a finite first path.
// The walk rejects recursion before a step can hold.
static void extendPath(const InductionCalls &calls, const Function *f,
                       InductionCalls::Path &path) {
  for (auto it = calls.incoming.find(f); it != calls.incoming.end(); it = calls.incoming.find(f)) {
    path.push_back(it->second.front());
    f = path.back()->getFunction();
  }
}

bool InductionCalls::next(Path &path) const {
  while (!path.empty()) {
    const CallBase *site = path.back();
    path.pop_back();
    const auto &sites = incoming.at(ir::calledFunction(*site));
    auto it = llvm::find(sites, site);
    if (++it != sites.end()) {
      path.push_back(*it);
      extendPath(*this, (*it)->getFunction(), path);
      return true;
    }
  }
  return false;
}

InductionCalls::Path InductionCalls::firstPath(const BasicBlock &header) const {
  Path path;
  extendPath(*this, header.getParent(), path);
  // A sole direct use at every level establishes one invocation, so keep
  // the retained single-invocation walk. Count all uses, including calls
  // from loop bodies absent from incoming: a unique outside path need not
  // be the only dynamic invocation. Non-call uses remain conservative.
  if (llvm::all_of(path, [](const CallBase *c) {
        const Function *f = ir::calledFunction(*c);
        return f->hasOneUse() && isa<CallBase>(*f->user_begin());
      }))
    path.clear();
  return path;
}

std::vector<const BasicBlock *> inductionHeaders(Function &entry, InductionCalls *calls) {
  InductionCalls local;
  if (!calls)
    calls = &local;
  calls->incoming.clear();
  std::vector<const BasicBlock *> headers;
  DenseSet<const Function *> seen;
  SmallVector<Function *, 8> pending{&entry};
  while (!pending.empty()) {
    Function &f = *pending.pop_back_val();
    if (!seen.insert(&f).second)
      continue;
    DominatorTree dt(f);
    LoopInfo li(dt);
    for (Loop *l : li)
      headers.push_back(l->getHeader());
    // A loop called from a loop body belongs to the existing nested-loop
    // audit, rather than adding a sequential step of its own.
    SmallVector<Function *, 8> callees;
    for (Instruction &i : instructions(f)) {
      if (li.getLoopFor(i.getParent()))
        continue;
      if (auto *c = dyn_cast<CallBase>(&i))
        if (Function *callee = ir::calledFunction(*c); callee && !callee->isDeclaration()) {
          if (callee != &entry)
            calls->incoming[callee].push_back(c);
          callees.push_back(callee);
        }
    }
    // The stack visits the callees in call order.
    for (Function *callee : reverse(callees))
      pending.push_back(callee);
  }
  if (headers.size() == 1 && calls->firstPath(*headers.front()).empty())
    headers.clear();
  return headers;
}

Error scalarLoopTransition(const BasicBlock &header, const Options &opts,
    encode::Encoder &enc, memory::Memory &mem, checks::Checks &checks,
    Trace &trace, std::vector<Transition> &out, bool entryGuards,
    TransitionAnalysis *analysis, const Value *byteBase) {
  try {
    Walk w(*header.getModule(), opts, enc, mem, checks, trace);
    if (analysis)
      w.useProofAnalysis(analysis->function, analysis->info);
    w.scalarIteration(header, out, entryGuards, byteBase);
  } catch (const Unsupported &e) {
    return createStringError(inconvertibleErrorCode(), "unsupported: %s", e.what());
  }
  return Error::success();
}

Error transitions(Function &entry, const BasicBlock &header, const Options &opts,
                  encode::Encoder &enc, memory::Memory &mem, checks::Checks &checks, Trace &trace,
                  std::vector<Transition> &out, TransitionAnalysis *analysis,
                  ArrayRef<Function *> pure) {
  try {
    Walk w(*entry.getParent(), opts, enc, mem, checks, trace);
    if (analysis)
      w.useProofAnalysis(analysis->function, analysis->info);
    w.iterate(header, out, pure);
    w.entry(entry);
    w.finishLeaks();
  } catch (const Unsupported &e) {
    return createStringError(inconvertibleErrorCode(), "unsupported: %s", e.what());
  }
  return Error::success();
}

} // namespace vereda::walker
