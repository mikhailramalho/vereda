// Stage encode: the term builder every stage uses in place of camada's
// constructors. It folds as terms are built (plan, section 4.2): constants,
// identities, an ite with a constant guard, extract over concat, a
// comparison against the least or greatest value or that the ranges of its
// sides settle, and a select at a constant index over stores at other
// constant indices and joins. It also
// shares terms: building the same term twice returns the same reference,
// so pointer equality is structural equality for terms built here. What
// holds only on one path (the bounds a path's conditions give its terms)
// never folds a term here: decide answers for that path alone.
//
// The terms it hands out are its own type, Term, which camada does not take:
// constants, stored native floats and Boolean joins stay local until
// solverTerm materializes them. Many fold away before the solver sees them.
#pragma once
#include "util/unsupported.h"
#include <camada/camada.h>
#include <llvm/ADT/APInt.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/Twine.h>
#include <llvm/Support/ErrorHandling.h>
#include <llvm/Support/KnownBits.h>
#include <llvm/Support/SaveAndRestore.h>
#include <bit>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace vereda::encode {

// One pointer, tagged 0 for a solver handle, 1 for a constant, 2 for a
// deferred slice of a native float and 3 for a deferred Boolean join.
// Entries stay put after materialization so equality and maps keyed by
// id() keep the same identity.
class Term {
public:
  Term() = default;
  explicit operator bool() const { return bits; }
  const void *id() const { return reinterpret_cast<const void *>(bits); }
  bool operator==(const Term &o) const { return bits == o.bits; }
  bool isBool() const { return join() || (bits && !(bits & 3) && ref()->isBoolSort()); }
  bool isBV() const { return (bits & 3) ? !join() : bits && ref()->isBVSort(); }
  unsigned width() const {
    if (join())
      return 1;
    if (auto *d = deferred())
      return d->width;
    return entry() ? entry()->value.getBitWidth() : ref()->getWidth();
  }

private:
  friend class Terms;
  static bool constantId(const void *id) {
    return (reinterpret_cast<uintptr_t>(id) & 3) == 1;
  }
  struct Join;
  explicit Term(const Join *j) : bits(reinterpret_cast<uintptr_t>(j) | 3) {}
  const Join *join() const {
    return (bits & 3) == 3 ? reinterpret_cast<const Join *>(bits - 3) : nullptr;
  }
  // All slices share the same conversion, including the choice of NaN bits.
  struct NativeBits {
    camada::SMTExprRef fp, bits;
  };
  struct Deferred {
    NativeBits *source;
    unsigned width, low;
    mutable camada::SMTExprRef term;
  };
  explicit Term(const Deferred *d) : bits(reinterpret_cast<uintptr_t>(d) | 2) {}
  const Deferred *deferred() const {
    return (bits & 3) == 2 ? reinterpret_cast<const Deferred *>(bits - 2) : nullptr;
  }
  struct Constant {
    llvm::APInt value;
    mutable camada::SMTExprRef term; // the solver's, once made
  };
  // A handle is one pointer only while camada's handles are unchecked, as in
  // its release archives; checked ones would make a Term twice the size.
  static_assert(sizeof(camada::SMTExprRef) == sizeof(uintptr_t) &&
                    std::is_trivially_copyable_v<camada::SMTExprRef>,
                "Term needs camada built with CAMADA_CHECKED_HANDLES=OFF");
  explicit Term(const Constant *c) : bits(reinterpret_cast<uintptr_t>(c) | 1) {}
  explicit Term(const camada::SMTExprRef &r) : bits(std::bit_cast<uintptr_t>(r)) {}
  // The constant's entry, or null for a solver term.
  const Constant *entry() const {
    return constantId(id()) ? reinterpret_cast<const Constant *>(bits - 1) : nullptr;
  }
  // Null for a local entry.
  camada::SMTExprRef ref() const {
    return bits & 3 ? camada::SMTExprRef() : std::bit_cast<camada::SMTExprRef>(bits);
  }

  static_assert(alignof(camada::SMTExpr) >= 4 && alignof(Deferred) >= 4 &&
                alignof(Constant) >= 4);
  uintptr_t bits = 0;
};

// A guard may reach witness replay after releaseWalkTables, so keep
// its operands independently of the folding graph.
struct Term::Join {
  Term lhs, rhs;
  bool conjunction;
  mutable camada::SMTExprRef term;
};

class Terms {
public:
  using Ref = Term;
  // A float spill can split into bytes and reassemble without any solver
  // use of the bits. Only a surviving bit operation needs a conversion.
  Ref floatingBits(Ref fp);
  // A fresh conversion could assert a tie and destroy the current model.
  // Read the existing representation and slice it outside the solver.
  Ref modelSource(Ref e, unsigned &low) const {
    if (auto *d = e.deferred(); d && !d->term) {
      low = d->low;
      return Ref(d->source->bits ? d->source->bits : d->source->fp);
    }
    return {};
  }
  explicit Terms(camada::SMTSolver &s);
  ~Terms();
  Terms(const Terms &) = delete; // its terms point into it
  camada::SMTSolver &solver() { return s; }
  // Adds a global constraint to the solver and advances constraintsEpoch()
  // so callers that cache SAT answers know to re-check them.
  void addConstraint(const Ref &c) {
    if (isTrue(c))
      return;
    observeLayout(c);
    constraints.push_back(solverTerm(c));
    s.addConstraint(constraints.back());
    ++epoch;
  }
  // Record a constant-index equality (= (select array index) value) that has
  // already been asserted to the solver so subsequent selects at index fold
  // directly to value (for example, after path facts simplify a symbolic row).
  void pinSelect(const Ref &array, const Ref &index, const Ref &value);
  // One solver scope around the replayable suffix of an induction walk.
  struct ConstraintMark {
    size_t constraints, definitions, pinnedSelects;
    uint64_t generation;
    size_t separations, asserted;
    bool eagerSeparations;
  };
  ConstraintMark markConstraints();
  void rollbackConstraints(ConstraintMark mark);
  // A bounded chain of placements has a model independent of every root
  // that does not read a base. Retain its original order for publication.
  void delayLayout() { layoutDelayed = true; }
  bool delayingLayout() const { return layoutDelayed; }
  void layoutBase(Ref base) {
    if (layoutDelayed)
      layoutBases.insert(base.id());
  }
  void addLayout(Ref constraint);
  // Keep a compact layout obligation until an address matters. Exact dumps
  // replay it without consuming it, just like pendingLayout.
  void deferLayout(std::function<void()> emit) {
    pendingEmitters.push_back(std::move(emit));
    ++epoch;
  }
  struct Separation {
    Ref guard, begin, end, otherBegin, otherEnd;
    bool asserted = false;
  };
  // Backends accepting deferred separations validate every SAT model before
  // publishing it. Other backends retain eager constraints.
  using LayoutValidator = std::function<bool(Terms &)>;
  static void setLayoutValidator(camada::SMTSolver &, LayoutValidator);
  static void poppedLayoutScope(camada::SMTSolver &);
  static bool refineSolverLayouts(camada::SMTSolver &);
  bool deferSeparation(Ref guard, Ref begin, Ref end, Ref otherBegin, Ref otherEnd);
  llvm::ArrayRef<Separation> separations() const { return pendingSeparations; }
  bool separationsEager() const { return eagerSeparations; }
  Ref separationConstraint(const Separation &);
  void assertSeparation(size_t index);
  void flushSeparations();
  // Materialize all pending layout obligations in a temporary solver scope.
  std::string dumpExact(Ref bad, bool inductionStep);
  bool dumpingLayout() const;
  // Assert fresh chain rows without consuming the base tracking needed
  // to detect later observations of a potentially reusable address.
  void flushLayoutRows();
  void publishLayout();
  void observeLayout(Ref root);
  void setChainOrder(Ref lit, std::function<void()> release,
                     std::function<bool()> shouldDefer = {}) {
    chainOrderLit = lit;
    chainOrderRelease = std::move(release);
    chainOrderNeeded = std::move(shouldDefer);
  }
  Ref chainOrder() const { return chainOrderLit; }
  bool hasDeferredFreeOrder() {
    if (layoutDelayed || !chainOrderLit || !chainOrderRelease)
      return false;
    if (chainOrderNeeded && !chainOrderNeeded()) {
      releaseChainOrder();
      return false;
    }
    return true;
  }
  void releaseChainOrder() {
    if (chainOrderRelease) {
      auto fn = std::move(chainOrderRelease);
      chainOrderRelease = nullptr;
      chainOrderNeeded = nullptr;
      fn();
    }
  }
  std::vector<camada::SMTExprRef> withChainOrder(std::initializer_list<camada::SMTExprRef> xs) {
    std::vector<camada::SMTExprRef> out(xs);
    if (hasDeferredFreeOrder())
      out.push_back(solverTerm(chainOrderLit));
    return out;
  }
  camada::SMTExprRef queryTerm(Ref root) {
    observeLayout(root);
    return solverTerm(root);
  }
  // Enable only on the inductive step, before building any terms.
  void abstractDivisions() { divisionAbstraction = true; }
  bool hasAbstractDivisions() const { return !divisions.empty(); }
  // Assert exact equations in the caller's temporary solver scope.
  void constrainDivisions();
  // Enable only on the inductive step, before building any terms. A product
  // of two non-constant terms, and its overflow test, become unknown functions
  // of the operands. Nothing asserts their exact equations afterwards (#1363).
  void abstractProducts(bool preserveWidth = false, bool expand = false) {
    expandProducts = expand;
    productAbstraction = true;
    preserveProductWidth = preserveWidth;
  }
  // Keep the claim and its reader's products at the same original width.
  // This does not enable expansion in the ordinary arithmetic builders.
  void preserveProductWidths() { preserveProductWidth = true; }
  auto keepSummaryWidths(bool enable) {
    return llvm::SaveAndRestore<bool>(preserveProductWidth, preserveProductWidth || enable);
  }
  void polynomialVariable(Ref value) {
    if (preserveProductWidth && value.isBV())
      polynomialVariables.insert(value.id());
  }
  // Explicitly collect a pointwise value under its frame choices, modulo
  // 2^w, with at most 64 coefficients and degree 64. Unsupported or larger
  // expressions retain their exact unexpanded operations. Current counters
  // stay atomic even when their values name the preceding iteration plus one.
  Ref pointwisePolynomial(Ref value);
  // Sufficient condition for a modular polynomial identity after selecting
  // the written arm of array loads and lifting narrower index arithmetic.
  Ref polynomialCondition(Ref left, Ref right);
  // True only when a modular identity or a known factor proves left == right.
  bool polynomialEquality(Ref guard, Ref left, Ref right);
  // Prove a transition identity modulo the result width, looking through
  // arithmetic definitions of PHIs marked opaque for array reconstruction.
  // On failure optionally return an equivalent condition under guard when
  // all products of symbolic factors have cancelled.
  bool transitionEquality(Ref guard, Ref left, Ref right, Ref *residual = nullptr);
  // Each abstract function has its own operation,
  // argument sorts and result sort; rounding modes are arguments too.
  void abstractFloatingPoint() { fpAbstraction = true; }
  enum class FPOp { Div, Mul, ToSigned, ToUnsigned, FromSigned, FromUnsigned, Convert };
  camada::SMTExprRef floatingPoint(FPOp op, const std::vector<camada::SMTExprRef> &args,
                                  const camada::SMTExprRef &exact);
  // Whether any operation went through floatingPoint, abstract or not.
  bool hasFloatOperations() const { return floatOperations; }
  bool hasAbstractFloatingPoint() const { return !fpDefinitions.empty(); }
  void constrainFloatingPoint();
  // Strengthen the abstract query only after a possible violation.
  bool refineFloatingPointNaNs();
  // Some walk queries leave search state the final solve benefits from (#452).
  void preserveQueryState() { keepQueries = true; }
  bool hasPreservedQueryState() const { return keepQueries; }
  // Swaps the solver's instance for a fresh one over the same terms and
  // reasserts global constraints. Without force, honors preserveQueryState().
  void renew(bool force = true) {
    if (!force && keepQueries)
      return;
    s.renew();
    ++generation;
    for (const auto &d : definitions)
      s.addConstraint(d);
    for (const camada::SMTExprRef &c : constraints)
      s.addConstraint(c);
    keepQueries = false;
  }
  // Releases the hash-consing, folding and range caches once the walk is
  // done. Local entries and solverTerm() remain valid afterwards.
  void releaseWalkTables();
  uint64_t constraintsEpoch() const { return epoch; }

  // The value of a constant term (width 1 for Bool), or null.
  const llvm::APInt *constant(const Ref &e) const;
  bool isTrue(const Ref &e) const { return e == bools[1]; }
  bool isFalse(const Ref &e) const { return e == bools[0]; }
  // e as camada takes it: for a bit-vector constant the solver's term, made
  // here the first time one is needed. The only way from a Term to camada.
  camada::SMTExprRef solverTerm(const Ref &e);
  // A term camada gave back: the solver's term for a constant becomes the
  // constant again (mkIEEEFPToBV gives back the bits a float was made
  // from), so folding still sees it.
  Ref fromSolver(const camada::SMTExprRef &e) const;

  Ref bv(const llvm::APInt &v);
  // v must fit in width bits, signed or unsigned: with assertions off APInt
  // keeps the bits that do not, and every later fold goes wrong (#59).
  Ref bv(int64_t v, unsigned width) {
    if (!llvm::isIntN(width, v) && !llvm::isUIntN(width, static_cast<uint64_t>(v)))
      llvm::report_fatal_error(llvm::Twine("constant ") + llvm::Twine(v) + " does not fit in " +
                               llvm::Twine(width) + " bits");
    return bv(llvm::APInt(width, v, /*isSigned=*/v < 0));
  }
  Ref boolean(bool b);
  // Includes native solver literals not interned as APInts.
  bool isLiteral(const Ref &value) const;
  // Charge new nonconstant dependencies, up to limit. With countUse, a
  // repeated scalar observation also pays for one retained reference. Symbols
  // can be charged separately by the caller, once per creation.
  size_t chargeGrowth(const Ref &value, llvm::DenseSet<uint64_t> &seen, size_t limit,
                      bool countUse = false, bool symbolsCharged = false) const;
  size_t symbolCount() const { return symbols.size(); }
  // Unique arena entries and retained cache records. Canonical indices into
  // entries/constants do not count the same term a second time.
  size_t retainedCount() const {
    return entries.size() + constants.size() + nativeBits.size() + deferred.size() +
           symbols.size() + floating.size() + made.size() + growthOrdinals.size() +
           arith.size() +
           strides.size() + filled.size() + constArrays.size() + lambdas.size() +
           preservedArrays.size() + writtenArrays.size() + sharedWrite.size() +
           inWrite.size() + under.size() + constrained.size() + reduced.size() +
           selects.size() + pinnedSelects.size() + pinnedSelectOrder.size() +
           givenCache.size() + scratch.size() + sscratch.size() + bitFacts.size() + bounds.size() +
           ranges.size() + sranges.size() + freeOf.size() + freeOfEntries +
           constraints.size() + definitions.size() + layoutBases.size() + baseFree.size() +
           pendingLayout.size() + pendingEmitters.size() + pendingNaNs.size() + fpDefinitions.size() + divisions.size();
  }
  Ref symbol(const std::string &name, const camada::SMTSortRef &sort) {
    Ref r(s.mkSymbol(name, sort));
    if (!walkDone)
      symbols.try_emplace(r.id(), Symbol{static_cast<uint32_t>(symbols.size()),
                                         static_cast<uint32_t>(entries.size())});
    return r;
  }

  Ref add(const Ref &a, const Ref &b);
  Ref sub(const Ref &a, const Ref &b);
  // Strip shared additions, including matching conditional updates, while
  // preserving lhs - rhs modulo their common bit width.
  bool cancelConditional(Ref &lhs, Ref &rhs) const;
  Ref mul(const Ref &a, const Ref &b);
  Ref udiv(const Ref &a, const Ref &b);
  Ref sdiv(const Ref &a, const Ref &b);
  Ref urem(const Ref &a, const Ref &b);
  Ref srem(const Ref &a, const Ref &b);
  Ref shl(const Ref &a, const Ref &b);
  Ref lshr(const Ref &a, const Ref &b);
  Ref ashr(const Ref &a, const Ref &b);
  Ref bvand(const Ref &a, const Ref &b);
  Ref bvor(const Ref &a, const Ref &b);
  Ref bvxor(const Ref &a, const Ref &b);
  Ref bvnot(const Ref &a);
  // The bits of e proved zero or one on every path.
  llvm::KnownBits knownBits(const Ref &e);
  // Count leading or trailing zero bits, returning the width for zero.
  Ref countZeros(const Ref &a, bool leading);
  Ref concat(const Ref &hi, const Ref &lo);
  // Advance an object/offset pair, preserving a small two-arm pair choice.
  // The low part has delta.width() bits; the high part is unchanged.
  Ref advancePointer(const Ref &p, const Ref &delta);
  Ref extract(const Ref &a, unsigned hi, unsigned lo);
  Ref zext(const Ref &a, unsigned n);
  Ref sext(const Ref &a, unsigned n);

  Ref eq(const Ref &a, const Ref &b);
  Ref ult(const Ref &a, const Ref &b);
  Ref ule(const Ref &a, const Ref &b);
  Ref ugt(const Ref &a, const Ref &b) { return ult(b, a); }
  Ref uge(const Ref &a, const Ref &b) { return ule(b, a); }
  Ref slt(const Ref &a, const Ref &b);
  Ref sle(const Ref &a, const Ref &b);
  Ref sgt(const Ref &a, const Ref &b) { return slt(b, a); }
  Ref sge(const Ref &a, const Ref &b) { return sle(b, a); }

  // Defer joins while building speculative reachability guards. Outside
  // that scope keep the solver's ordinary node creation order.
  [[nodiscard]] llvm::SaveAndRestore<bool> deferJoins() {
    return llvm::SaveAndRestore<bool>(deferBooleanJoins, true);
  }
  Ref land(const Ref &a, const Ref &b);
  Ref lor(const Ref &a, const Ref &b);
  // Merge graph reachability guards with symmetric Or-chain reduction.
  // Keep ordinary lor's formula shape for downstream solver preprocessing.
  Ref joinGuards(const Ref &a, const Ref &b);
  Ref lxor(const Ref &a, const Ref &b);
  Ref lnot(const Ref &a);
  Ref implies(const Ref &a, const Ref &b) { return lor(lnot(a), b); }
  Ref ite(const Ref &c, const Ref &a, const Ref &b);
  // Multi-way choice over pairwise mutually exclusive (guard, value) arms
  // whose disjunction holds: groups arms with the same value and uses the
  // first arm's value as the default else arm.
  Ref choose(llvm::ArrayRef<std::pair<Ref, Ref>> arms);

  // Unsigned carry when the sum itself is also constrained. Keep the
  // adder shared with that sum even if one operand is a constant.
  Ref addCarry(const Ref &a, const Ref &b);

  // Whether the operation overflows.
  Ref uaddo(const Ref &a, const Ref &b);
  Ref saddo(const Ref &a, const Ref &b);
  Ref usubo(const Ref &a, const Ref &b);
  Ref ssubo(const Ref &a, const Ref &b);
  Ref umulo(const Ref &a, const Ref &b);
  Ref smulo(const Ref &a, const Ref &b);

  Ref select(const Ref &array, const Ref &index);
  Ref store(const Ref &array, const Ref &index, const Ref &value);
  // An array holding value at every index of the sort; a read of it folds.
  Ref constArray(const camada::SMTSortRef &index, const Ref &value);
  // A fresh array named name whose element at i is def(i), which camada has
  // no term for. A read of it reduces to def(i) as it is built, as ESBMC's
  // simplifier reduces its lambda. A read through stores or choices above it
  // stays a select, and the definition at that index becomes a constraint:
  // the solver sees the array only at the indices it is read at. A read at
  // an index i where misses(i) holds, at which def(i) is below's element,
  // goes to below without a term: of a chain of lambdas, one per row of a
  // 2-D array, a read reaches only those of the rows it may be in.
  using Def = std::function<Ref(const Ref &)>;
  Ref lambda(const camada::SMTSortRef &sort, const std::string &name, Def def,
             const Ref &below = {}, std::function<bool(const Ref &)> misses = {});
  // Group the whole-pointer arrays of one range write. Every member must
  // read the same value inside the range and its own below array outside.
  // Pass the same initially empty representative for this write alone.
  void shareWrite(const Ref &array, Ref &representative, Def inside);
  // A fresh array, arbitrary where inside(index) holds and equal to below
  // elsewhere.
  Ref havoc(const camada::SMTSortRef &sort, const std::string &name,
            const Ref &below, Def inside, std::function<bool(const Ref &)> misses = {});
  // e with the symbol from replaced by to, folded again.
  Ref substitute(const Ref &e, const Ref &from, const Ref &to);
  // Copy a scalar DAG using only the supplied leaf map (also within this solver).
  // Constants and recorded scalar operations are rebuilt exactly; an unknown
  // leaf, array, or deferred expression refuses the copy. Memo entries belong
  // to destination and can be reused across related formulas.
  Ref copyScalar(Ref e, Terms &destination,
                 llvm::DenseMap<const void *, Ref> &copies) const;

  // Whether guard entails lit by its and/or structure alone: lit is a
  // conjunct of guard, or implied by both sides of a disjunction.
  bool entails(const Ref &guard, const Ref &lit);
  bool entailsNot(const Ref &guard, const Ref &lit);
  // Bounded And-only entailment check for cheap subsumption before joinGuards.
  bool entailsFast(const Ref &guard, const Ref &lit) const;
  // Calls f(x, y) for each term x that cond being true, or false when
  // !holds, makes equal to a bitvector y: an x = y found through the
  // conjuncts of cond, the disjuncts of its negation, and negations. y is
  // the constant when one side is; x is not a constant. An extension equal
  // to a constant it can take also gives its operand that constant's low
  // bits: zext(x) = 5 is x = 5. Only Terms' own = counts, which is equality
  // of the terms: never a float's fp.eq (+0 equals -0) nor anything opaque.
  void equalities(const Ref &cond, bool holds,
                  llvm::function_ref<void(const Ref &, const Ref &)> f);
  // The condition and its implied Boolean literals, over a bounded walk.
  void truths(const Ref &cond, bool holds,
              llvm::function_ref<void(const Ref &, bool)> f) const;
  // Whether e is the solver's own term, which Terms built no node for: a
  // symbol, or an operation Terms does not model.
  bool leaf(const Ref &e) const { return e && !e.entry() && !node(e); }
  // e as ite(c, x, y) with constant x and y.
  bool split(const Ref &e, Ref &c, Ref &x, Ref &y) const;
  // e as ite(c, x, y), whatever x and y are.
  bool choice(const Ref &e, Ref &c, Ref &x, Ref &y) const;
  // A choice also hidden under an extract, projecting its arms lazily.
  bool projectedChoice(const Ref &e, Ref &c, Ref &x, Ref &y);
  // One choice in an address sum, distributed over its additions.
  bool sumChoice(const Ref &e, Ref &c, Ref &x, Ref &y, unsigned depth = 0);
  // g past p: c when g is land(p, c), as guards grow; else g.
  Ref past(const Ref &g, const Ref &p) const;
  // e as add(a, b) or sub(a, b).
  bool isAdd(const Ref &e, Ref &a, Ref &b) const;
  bool isSub(const Ref &e, Ref &a, Ref &b) const;
  // e as select(a, i).
  bool selected(const Ref &e, Ref &a, Ref &i) const;
  // Indices already read from an array, before witness replay creates reads.
  std::vector<Ref> readIndices(const Ref &array) const;
  // e as store(a, i, v).
  bool stored(const Ref &e, Ref &a, Ref &i, Ref &v) const;
  // The value every index of e holds, if e is a constant array; else null.
  Ref filledWith(const Ref &e) const;
  // Whether e multiplies, divides or takes a remainder, outside of arrays.
  bool arithmetic(const Ref &e);
  // A byte with arithmetic only in shared choice guards, all power-of-two
  // products, and each value choice between constants. For a guard itself,
  // only the restriction on arithmetic applies. Array reads stay opaque.
  // If hasArithmetic is non-null, writes whether any multiplication,
  // division or remainder occurs outside array reads, including in guards.
  // The same summary is cached for later arithmetic() queries.
  bool guardStrides(const Ref &e, bool guard = false, bool *hasArithmetic = nullptr);
  // Early step queries admit constant shifts, multiplication by signed
  // powers of two and division or remainder by single-bit constants.
  // Reads are opaque, as in guardStrides.
  // This selects work order, never proves a term or changes its encoding.
  bool linearStep(llvm::ArrayRef<Ref> roots) const;
  // Visit ordered scalar comparisons in a DAG, with their signedness.
  // Reads are opaque, so this does not descend into array histories.
  void comparisons(llvm::ArrayRef<Ref> roots,
                   llvm::function_ref<void(Ref, Ref, bool)> visit) const;

  // What a path's conditions bound a term of at most 64 bits to: its least
  // and greatest value as an unsigned and as a signed number, and up to
  // MaxExcluded values inside them that it is not (as unsigned numbers).
  struct Bounds {
    uint64_t ulo, uhi;
    int64_t slo, shi;
    llvm::SmallVector<uint64_t, 2> excluded = {};
    bool operator==(const Bounds &) const = default;
  };
  static constexpr unsigned MaxExcluded = 8;
  // What two simultaneous bounds require, including their excluded values.
  static Bounds intersect(const Bounds &a, const Bounds &b);
  // The bounds a path knows a term by, if any (encoder.h keeps them).
  using Known = llvm::function_ref<std::optional<Bounds>(const Ref &)>;
  // A path's Boolean value: 0 or 1 when known, -1 otherwise.
  using KnownBool = llvm::function_ref<int(const Ref &)>;
  // Orders known on one path. Edges mean <=, with a strict bit for <.
  // Signed and unsigned orders stay separate; equality contributes to both.
  struct OrderRelations {
    struct Edges {
      void add(Ref a, Ref b, bool strict);
      bool reaches(Ref a, Ref b, bool strict) const;

    private:
      llvm::DenseMap<const void *, llvm::SmallVector<std::pair<const void *, bool>, 2>> next;
      // A comparison may ask both directions. Keep the last two sources
      // so the reverse question does not displace the forward search.
      enum Path : uint8_t { None, Inclusive, Strict };
      struct Search {
        const void *source = nullptr;
        llvm::SmallDenseMap<const void *, Path, 4> reached;
        llvm::SmallVector<const void *, 4> pending;
      };
      mutable Search searches[2];
      mutable unsigned recent = 0;
    };
    Edges unsignedEdges, signedEdges;
    // Boolean facts that actually contributed an edge or an offset limit.
    llvm::DenseSet<const void *> premises;
    // x + offset < y - distance, indexed by x and y. Check wrap at use.
    struct Limit {
      uint64_t offset, distance;
    };
    llvm::DenseMap<std::pair<const void *, const void *>, llvm::SmallVector<Limit, 2>> limits;
  };
  // Read a Boolean fact by its term id, as persistent fact maps key it.
  void addOrderFact(OrderRelations &relations, const void *id, bool holds) const;
  bool orderQuery(const Ref &condition) const;
  // A candidate last index at a comparison boundary. For an excluded
  // point, try the preceding index. The caller must verify the candidate.
  Ref comparisonEndpoint(Ref condition, bool holds, Ref index);
  int orderTruth(const OrderRelations &relations, const Ref &condition, Known known = {}) const;
  // The values a term of at most 64 bits may take: lo + stride * i for
  // i = 0, 1, ... up to hi, with no wrap past its width (a strided
  // interval, as in value-set analysis). Known for constants, symbols given
  // a bound, and add, sub, mul, logical shifts, extension, extract, concat
  // and ite of those, as offsets are built; null for anything else.
  // Comparisons fold by them.
  struct Range {
    uint64_t lo, hi, stride;
    bool operator==(const Range &) const = default;
  };
  // Enable read abstraction while proving an array summary. Changing
  // modes invalidates range caches, whose answers depend on this choice.
  bool readRanges() const { return arrayReadRanges; }
  void setReadRanges(bool enabled);
  std::optional<Range> range(const Ref &e, Known known = {}) {
    if (known)
      clearScratch();
    return rangeOf(e, known);
  }
  // Whether a comparison or overflow test holds on the path (1), fails
  // throughout (0), or remains undecided (-1). Combine ranges from known
  // with Boolean facts from truth, including orders of the same two
  // bitvector leaves. Unsigned borrow is a strict order test. Other
  // overflow checks can be ruled out by ranges or relative signs.
  // Decide not, and, or and Boolean ites through their operands.
  int decide(const Ref &cmp, Known known, KnownBool truth = {});
  // Reuse scratch ranges across multiple decide queries under the same known
  // callback: call beginDecideBatch() once before the batch, then decideReuse().
  void beginDecideBatch() { clearScratch(); }
  // As with decideReuse, every query in the batch uses the same facts.
  std::optional<Range> rangeReuse(const Ref &e, Known known) {
    resetKnownBudgets();
    auto r = rangeOf(e, known);
    // Budget exhaustion may have cached path-independent fallbacks.
    if (!knownBudget.nodes || !knownBudget.ites)
      clearScratch();
    return r;
  }
  int decideReuse(const Ref &cmp, Known known, KnownBool truth = {});
  // Calls set(x, b) for each term x that cond being true, or false when
  // !holds, bounds tighter than its range under known: x on one side of a
  // <, <= (unsigned or signed) or its negation, found as equalities finds
  // an =, bounded by the range of the other side; x on one side of an =,
  // bounded as the other side is; x on one side of a negated = with a
  // constant c on the other, which moves off c when c is an end of its
  // range and is excluded otherwise. A bound on an extension also bounds
  // its operand.
  // Completed root answers, not operand scratch: reusing operand scratch
  // across roots would change which operands fit the existing query budgets.
  // version must change whenever known changes, including inside set. Without
  // a version callback the memo is local and every set invalidates it.
  struct NarrowMemo {
    uint64_t version = 0, boundsVersion = 0;
    uint64_t scratchClears = ~uint64_t(0);
    llvm::DenseMap<const void *, Bounds> results;
    llvm::DenseMap<const void *, std::optional<Bounds>> facts;
  };
  void narrow(const Ref &cond, bool holds, Known known,
              llvm::function_ref<void(const Ref &, const Bounds &)> set,
              NarrowMemo *memo = nullptr,
              llvm::function_ref<uint64_t()> version = {});
  // Supply orders only when truth uses existing term identities plus
  // this graph. Other truth callbacks can recognize newly built terms.
  using KnownOrders = llvm::function_ref<const OrderRelations &()>;
  // e as known's path sees it: every comparison and overflow test decide
  // settles there is its constant, an ite whose condition it settles is
  // that side, and a read past a store whose index the read's is never
  // equal to (or always is) reads below it (or the value stored), through
  // not, and, or, ite, concat, extract, extensions and a select's index,
  // over at most a budget of nodes. Equal to e only where known's bounds
  // hold, so it is never cached here; e itself when nothing folds. A caller
  // that asks under one known and truth again and again passes a memo to
  // keep between its calls: it holds the nodes the budget did not cut, which
  // a later walk takes from it at no cost to its budget. keep, which a caller
  // passes when its known is that of the last walk and scratchClears has not
  // changed since, keeps the ranges that walk found.
  using Assumed = llvm::DenseMap<const void *, Ref>;
  Ref assuming(const Ref &e, Known known, unsigned budget = 256, KnownBool truth = {},
               Assumed *memo = nullptr, bool keep = false, KnownOrders orders = {});
  // How many times the ranges found under a known have been dropped.
  uint64_t scratchClears = 0;
  // e where cond holds (or fails, when !holds), as assuming rebuilds it
  // under the bounds narrow finds in cond; e itself inside an assuming walk,
  // whose range queries share one cache.
  Ref given(const Ref &e, const Ref &cond, bool holds);
  // Symbol x is below limit, at least 1, wherever a term holding it is
  // read: the index of a summarised loop's iteration, whose terms count only
  // under its guard. A new bound may give bounds where narrow found none.
  void bound(const Ref &x, uint64_t limit) {
    if (bounds.try_emplace(x.id(), x, limit).second) {
      ++boundsVersion;
      givenEpoch += 2;
      noBounds.clear();
      givenBounds.clear();
      boundValues.clear();
    }
  }
  // Two sufficient clauses whose disjunction is cond == holds. Only small
  // Boolean connectives are split; forced single-arm choices stay opaque.
  bool alternatives(const Ref &cond, bool holds, Ref &a, Ref &b);
  // A disjunctive claim alongside two others that share a conjunct.
  bool siblingsWithAlternatives(llvm::ArrayRef<Ref> claims) const;
  // Whether every guard starts with the same literal or its negation,
  // with both polarities present, including through path joins.
  bool oppositeBranches(llvm::ArrayRef<Ref> guards) const;
  // For a failed test after a multi-way join, return its common condition
  // and the incoming paths. An empty result keeps the original query.
  Ref joinedFailure(const Ref &e, llvm::SmallVectorImpl<Ref> &paths) const;
  // A failed postcondition on a join that merges symbolic data values.
  bool symbolicJoin(const Ref &claim) const;
  enum class Budget { Nodes, ComparisonLeaves, NoReads, NoDataReads };
  // Whether e has at most cap distinct nodes, leaves included. ComparisonLeaves
  // counts a bit-vector symbol's equality with a constant as one Boolean literal.
  // NoReads also rejects an expression containing an array read.
  // NoDataReads permits constant-indexed reads of Boolean flags.
  bool within(const Ref &e, unsigned cap, Budget budget = Budget::Nodes) const;

private:
  Ref disjoin(const Ref &a, const Ref &b, bool symmetricChains);
  friend class Backward;
  struct Node;
  template <class F> bool allScalarNodes(llvm::ArrayRef<Ref> roots, F accept) const;
  // f(lit, holds) for each implied literal, expanding not, true and, false
  // or and Bool ites whose constant arm forces a side. Other connectives
  // stay opaque literals. At most 128 terms, each sign walked once, nearer
  // the top first.
  void literals(const Ref &cond, bool holds,
                llvm::function_ref<void(const Ref &, bool)> f) const;
  void collectLiterals(const Ref &cond, bool holds,
                       llvm::SmallVectorImpl<std::pair<Ref, bool>> &out) const;
  // literals' lists by condition and polarity. They depend on the terms
  // alone, not on path facts: Encoder::learn asks for one condition's three
  // times in a row (equalities, narrow, truths), and a walk asks for the same
  // allocation guards again and again (uthash at bound 200: 1,420 distinct
  // lists, 2.77 million requests). Past MaxLiteralLists the cache starts
  // over, which bounds its memory at a few thousand short lists.
  static constexpr unsigned MaxLiteralLists = 4096;
  mutable llvm::DenseMap<std::pair<const void *, unsigned>,
                         llvm::SmallVector<std::pair<Ref, bool>, 4>> literalCache;
  // The conditions, by polarity, narrow finds no bounds in, which given then
  // need not ask again: ite asks for the same allocation guards again and
  // again (uthash at bound 200: 3.76 million requests, 1,206 conditions, none
  // with bounds).
  llvm::DenseSet<std::pair<const void *, unsigned>> noBounds;
  // Nonempty bounds narrow derives from a condition and polarity. Like
  // noBounds, these depend on global bounds, but not on the value given.
  // Many different guards impose the same intervals. Intern their values
  // separately so each fact and each empty map slot costs just two pointers.
  struct BoundsHash {
    size_t operator()(const Bounds &b) const {
      return llvm::hash_combine(b.ulo, b.uhi, b.slo, b.shi,
                                llvm::hash_combine_range(b.excluded.begin(), b.excluded.end()));
    }
  };
  std::unordered_set<Bounds, BoundsHash> boundValues;
  using GuardBounds = llvm::SmallDenseMap<const void *, const Bounds *, 4>;
  struct GuardSummary {
    GuardBounds bounds;
    uint32_t oldest = 0;
  };
  llvm::DenseMap<std::pair<const void *, unsigned>, GuardSummary> givenBounds;
  // Cache the result of a fresh given walk only at its root. Reusing it
  // inside another walk would change which operands fit the node budget.
  // Collisions evict entries. The low bit of the stamp is the polarity.
  struct GivenResult {
    Ref input, guard, result;
    uint64_t stamp = 0;
  };
  uint64_t givenEpoch = 0;
  std::vector<GivenResult> givenCache;
  // The value at constant index i of arr, past stores at other constant
  // indices, which arr moves over, and through joins whose two sides hold
  // the same value there (as a stream pointer does after a branch that
  // stored elsewhere). Under the first join, sides that reach one array past
  // their stores at other indices give that array's value, the joins inside
  // it rebuilt as ites of their sides' values (Rebuild), once a dry run
  // (Check) finds every one of them; Same is a join below the first, whose
  // sides must hold one value. Null when it is not found within steps
  // nodes, a cap so that a read past many stores stays a select.
  enum class Join { Top, Same, Check, Rebuild };
  Ref read(Ref &arr, const llvm::APInt &i, unsigned &steps, Join join = Join::Top);
  // select without the cache below.
  Ref uncached(const Ref &array, const Ref &index);
  // Rebuild stores and choices using the supplied replacements for
  // reachable lambdas. Cache rebuilt arrays in the same map.
  Ref rewriteArray(const Ref &array, llvm::DenseMap<const void *, Ref> &replacements);
  struct PathTruth {
    KnownBool lookup;
    KnownOrders orders;
    bool peeling = false;
    explicit operator bool() const { return bool(lookup); }
    int operator()(const Ref &x) const { return lookup(x); }
  };
  int orderTruth(const OrderRelations &relations, const Node *n, Known known) const;
  // decide without clearing scratch, for queries under one known.
  int decided(const Ref &cmp, Known known, const PathTruth &truth, unsigned depth = 0);
  unsigned decisionBudget = 64;
  // The youngest operation that consults bounds at or below e plus one,
  // or 0 for none. A select counts as younger than every
  // term, as the walk compares its index with a new equality.
  uint32_t youngestDecision(const Ref &e);
  // One node of assuming's walk, memoised in memo, over budget nodes.
  Ref assumed(const Ref &x, Known known, Assumed &memo, unsigned &budget, const PathTruth &truth);
  enum class Op : uint8_t {
    Add, Sub, Mul, UDiv, SDiv, URem, SRem, Shl, LShr, AShr, BVAnd, BVOr, BVXor,
    BVNot, Concat, Extract, ZExt, SExt, Eq, Ult, Ule, Slt, Sle, And, Or, Xor,
    Not, Ite, UAddO, SAddO, SSubO, UMulO, SMulO, Select, Store,
  };
  enum class BoundsUse { None, Predicate, Arithmetic, Select };
  static BoundsUse boundsUse(Op op);
  struct Node {
    Node(Op op, Ref a = {}, Ref b = {}, Ref c = {}, unsigned x = 0, unsigned y = 0)
        : op(op), a(a), b(b), c(c), x(x), y(y) {}
    Op op;
    // Lazy structural property of this immutable DAG, in the padding before a.
    mutable int8_t products = -1;
    Ref a, b, c;
    // Extract bounds or extension width; Store x is its parent entry plus one.
    unsigned x = 0, y = 0;
  };
  struct Entry {
    Node n;
    Ref self;
  };
  struct Key {
    Op op;
    const void *a, *b, *c; // ids
    unsigned x, y;
  };
  struct MemoBucket {
    static constexpr uint32_t Empty = ~uint32_t(0);
    uint32_t idx = Empty;
    uint32_t hash = 0;
  };
  static uint32_t hashKey(const Key &k);
  static bool matches(const Node &n, const Key &k) {
    return n.op == k.op && n.a.id() == k.a && n.b.id() == k.b && n.c.id() == k.c &&
           (n.op == Op::Store || n.x == k.x) && n.y == k.y;
  }
  Ref memoFind(const Key &k) const { return memoFind(k, hashKey(k)); }
  Ref memoFind(const Key &k, uint32_t hash) const;
  void memoGrow();
  void memoInsert(uint32_t idx, uint32_t h);

  const Node *nodeSlow(const void *id) const;
  const Node *nodeById(const void *id) const {
    if (!id || Term::constantId(id))
      return nullptr;
    if (!nodeCache.empty()) {
      uintptr_t h = reinterpret_cast<uintptr_t>(id);
      const NodeCacheEntry &ce = nodeCache[((h >> 4) ^ (h >> 16)) & (NodeCacheSize - 1)];
      if (ce.id == id)
        return ce.node;
    }
    return nodeSlow(id);
  }
  const Node *node(const Ref &e) const {
    if (!e || e.entry())
      return nullptr;
    return nodeById(e.id());
  }
  // A one-input operation invertible at its original bit width.
  struct Bijection {
    Ref input;
    Op op;
    const llvm::APInt *k;
    bool constantLeft;
    llvm::APInt map(const llvm::APInt &v, bool inverse) const;
  };
  std::optional<Bijection> bijection(const Ref &x) const;
  std::pair<Ref, llvm::APInt> splitOffset(const Ref &e) const;
  Ref leftScale(const Node &n, unsigned &shift);
  bool differentPrefix(const Ref &index, const llvm::APInt &value);
  bool sliceStep(const Node &n, Ref &e, unsigned &hi, unsigned &lo, Ref &result);
  // The constant that bits hi to lo of e are known to be, or null.
  Ref knownSlice(const Ref &e, unsigned hi, unsigned lo);
  static bool cancelAddend(const Node &x, const Node &y, Ref &lhs, Ref &rhs);
  Ref cancel(const Ref &sum, const Ref &part, unsigned &budget);
  Ref make(Node n);
  // The bits every value of a term needs, from its shape and its ranges on
  // every path. The count includes a sign bit for a value that can be
  // negative. A term nothing is known of needs its whole width.
  struct Width {
    unsigned bits;
    bool hasSign;
  };
  Width effectiveWidth(Ref x);
  Ref narrowSignedDivision(Ref a, Ref b, bool remainder);
  // Only after a miss for this exact key with no intervening insertion.
  Ref makeNew(Node n, uint32_t hash);
  // Commutative make: reuses an already-interned (op, b, a) node before
  // building (op, a, b), preserving the first-built operand order (#535).
  Ref makeComm(Op op, const Ref &a, const Ref &b);
  // Whether c (1) or its negation (-1) is a conjunct of g, found going up
  // g's left spine of ands for a bounded number of steps; 0 when neither is.
  int conjunct(const Ref &g, const Ref &c) const;
  // conjunct, also settling a c of a and b, or its negation, by its two
  // operands: a folded branch condition need not be a single literal.
  int settles(const Ref &g, const Ref &c) const;
  // Whether c is not x or x is not c (nx is x's node).
bool negates(const Ref &c, const Ref &x, const Node *nx) const;
  // f pushed through an ite with constant branches, so that it folds on
  // each; null when no operand is one, or two have different conditions.
  // Pointers from an allocation that may fail, ite(ok, p, null), stay
  // constant on each side through offsets, comparisons and memory.
  // Separate depth caps for recursive simplifications that can chain with
  // input depth, so pathological inputs fall through to make()
  // without order-dependent interaction between unrelated folds.
  static constexpr unsigned MaxFoldDepth = 64;
  unsigned eqConcatDepth = 0;
  unsigned lorDepth = 0;
  unsigned selectDepth = 0;
  unsigned maskDepth = 0;
  unsigned sliceDepth = 0, sliceBudget = 0;
  struct FoldGuard {
    unsigned &depth;
    explicit FoldGuard(unsigned &d) : depth(d) { ++depth; }
    ~FoldGuard() { --depth; }
  };
  template <typename F>
  Ref lift(const Ref &a, F &&f) {
    Ref c, x, y;
    if (!split(a, c, x, y))
      return {};
    return ite(c, f(x), f(y));
  }
  template <typename F>
  Ref lift(const Ref &a, const Ref &b, F &&f) {
    Ref ca, cb, ax = a, ay = a, bx = b, by = b;
    bool sa = split(a, ca, ax, ay), sb = split(b, cb, bx, by);
    // Equivalent choices can be interned on opposite guard orientations.
    // Both still have constant arms, so aligning them adds no expansion.
    if (sa && sb && ca != cb && negates(ca, cb, node(cb))) {
      cb = ca;
      std::swap(bx, by);
    }
    if ((!sa && !sb) || (sa && sb && ca != cb) || (!sa && !constant(a)) ||
        (!sb && !constant(b)))
      return {};
    return ite(sa ? ca : cb, f(ax, bx), f(ay, by));
  }
  camada::SMTExprRef build(const Node &n);
  Ref compareLeaves(const Ref &x, llvm::function_ref<bool(const llvm::APInt &)> predicate);
  Ref compareChoices(Op op, const Node &a, const Node &b);
  template <Op op> Ref compare(const Ref &a, const Ref &b);
  template <bool scalarOnly, typename Resolve, typename Finish>
  Ref rebuildDag(Ref e, Resolve known, Finish finish) const;
  // n's operation applied to other operands.
  Ref rebuild(const Node &n, const Ref &a, const Ref &b, const Ref &c);
  // Combine disjoint bit fields or split a mask at a zero extension.
  Ref joinBits(Op op, const Ref &a, const Ref &b);
  // For a op c2 (or c2 op a) with a = x op c1 (or c1 op x), for an
  // associative and commutative op: a becomes x and b becomes c1 op c2, by
  // combine; false, changing nothing, for any other shape (#708).
  bool regroup(Op op, Ref &a, Ref &b,
               llvm::function_ref<llvm::APInt(const llvm::APInt &, const llvm::APInt &)> combine);
  size_t reductionVisits = 0;
  bool sameReduction(Ref a, Ref b);
  // Merge equal or opposite symbolic summands in linear sums (#696).
  static constexpr unsigned MaxLinearOperands = 16;
  Ref linear(llvm::SmallVector<std::pair<Ref, llvm::APInt>, 2> work,
             llvm::function_ref<Ref()> original);
  std::pair<unsigned, uint32_t> rank(const Ref &e) const;
  void factors(const Ref &e, llvm::APInt &k, llvm::SmallVectorImpl<Ref> &out);
  // Whether an assuming walk is running (given).
  bool inAssuming = false;
  // Updated only in assertion builds. Keep the layout independent of NDEBUG:
  // unit tests enable their own assertions even with a release library.
  unsigned rangeQueryDepth = 0;
  // cmp(a, b) for a comparison op, pushed into an ite on either side whose
  // condition says something about the other side: cmp(s, ite(c, x, y)) is
  // ite(c, cmp(s given c, x), cmp(s given !c, y)). Null when it does not.
  Ref pushed(Op op, const Ref &a, const Ref &b);
  // Whether conjuncts of guard exclude every leaf of an ite value compared
  // by the new inequality. This is a finite-domain contradiction, independent
  // of the choice guards and of whether different leaves can be equal.
  bool excludesChoice(const Ref &guard, const Ref &inequality) const;
  // Read a lambda or a join of several lambdas, once per index.
  Ref reduce(const Ref &l, const Ref &index);

  camada::SMTSolver &s;
  // Pointer-stable storage for built nodes, indexed by memoBuckets (open-
  // addressed hash-consing table) and nodes (id -> entry index, and
  // youngestDecision's answer plus one once asked, in the bucket's padding).
  std::deque<Entry> entries;
  // Witness replay interleaves lookups with new reads. Index just the
  // append-only prefix scanned so far, in the original observation order.
  mutable size_t indexedEntries = 0;
  mutable llvm::DenseMap<const void *, llvm::SmallVector<uint32_t, 1>> readEntries;
  std::vector<MemoBucket> memoBuckets;
  uint32_t memoCount = 0;
  struct Slot {
    uint32_t idx, decision = 0;
  };
  struct NodeCacheEntry {
    const void *id = nullptr;
    const Node *node = nullptr;
  };
  static constexpr size_t NodeCacheSize = 8192;
  mutable std::vector<NodeCacheEntry> nodeCache;
  llvm::DenseMap<const void *, Slot> nodes;
  // The symbols made during the walk, in order: with nodes, the order linear
  // sorts rebuilt summands in, the same on every run (ids are addresses).
  // birth is the number of entries when the symbol was made.
  struct Symbol {
    uint32_t order, birth;
  };
  llvm::DenseMap<const void *, Symbol> symbols;
  // Native wrappers and deferred slices have arena-stable addresses until
  // this Terms instance dies. Give observations ordinals in that lifetime.
  mutable llvm::DenseMap<const void *, uint64_t> growthOrdinals;
  std::deque<Term::NativeBits> nativeBits;
  std::deque<Term::Deferred> deferred;
  static_assert(alignof(Term::Join) >= 4);
  bool deferBooleanJoins = false;
  std::deque<Term::Join> joins;
  camada::SMTExprRef materialize(const Term::Join *root);
  llvm::DenseMap<const void *, Ref> floating;
  // Constant entries have stable addresses. Index them by their own value so
  // the hash table needs only a pointer per bucket, even for wide literals.
  struct ConstantInfo {
    using Ptr = const Term::Constant *;
    static unsigned getHashValue(const llvm::APInt &v);
    static unsigned getHashValue(Ptr p) { return getHashValue(p->value); }
    static bool isEqual(const llvm::APInt &v, Ptr p) {
      return llvm::DenseMapInfo<llvm::APInt>::isEqual(v, p->value);
    }
    static bool isEqual(Ptr a, Ptr b) { return isEqual(a->value, b); }
  };
  std::deque<Term::Constant> constants;
  llvm::DenseSet<const Term::Constant *, ConstantInfo> bvs;
  std::unique_ptr<const Term::Constant *[]> byteValues[65];
  // Per solver term made for a constant, the constant.
  llvm::DenseMap<const camada::SMTExpr *, Ref> made;
  Ref bools[2];
  unsigned joinDepth = 0; // nesting of the concat join, bounded
  bool fpAbstraction = false, floatOperations = false;
  std::vector<camada::SMTExprRef> pendingNaNs;
  struct FPFunction {
    FPOp op;
    std::vector<camada::SMTSortRef> domain;
    camada::SMTSortRef range;
    camada::SMTExprRef function;
  };
  std::vector<FPFunction> fpFunctions;
  std::vector<std::pair<camada::SMTExprRef, camada::SMTExprRef>> fpDefinitions;
  bool divisionAbstraction = false;
  llvm::DenseMap<unsigned, camada::SMTExprRef> divisionFunctions;
  struct Division {
    Op op;
    camada::SMTExprRef a, b, result;
  };
  std::vector<Division> divisions;
  bool productAbstraction = false;
  bool expandProducts = false;
  bool preserveProductWidth = false;
  llvm::DenseSet<const void *> polynomialVariables;
  struct Polynomials;
  Ref polynomialBinary(Ref a, Ref b, Op op);
  llvm::DenseMap<unsigned, camada::SMTExprRef> productFunctions;
  camada::SMTExprRef exactDivision(Op op, camada::SMTExprRef a, camada::SMTExprRef b);
  unsigned joinBudget = 0; // remaining ite splits in the current concat
  struct EntailCache {
    const void *guard = nullptr;
    llvm::DenseSet<const void *> entailed;
    bool exact = false;
    uint64_t stamp = 0;
  };
  static constexpr int EntailCacheSlots = 8;
  EntailCache entailCache[EntailCacheSlots];
  uint64_t entailStamp = 0;
  llvm::DenseMap<const void *, EntailCache> evictedEntail;
  size_t evictedBytes = 0;
  struct RecentEntail {
    const void *guard = nullptr;
    uint8_t hits = 0;
  };
  RecentEntail recentEntail[4];
  unsigned recentEntailCursor = 0;
  struct EntailPairEntry {
    const void *guard = nullptr;
    const void *lit = nullptr;
    bool result = false;
  };
  static constexpr size_t EntailPairCacheSize = 16384;
  mutable std::vector<EntailPairEntry> entailPairCache;
  const EntailCache *promoteEntail(const Ref &guard);
  void buildEntailSet(const Ref &guard, llvm::DenseSet<const void *> &out, bool &exact) const;
  bool entailsCached(const Ref &guard, const Ref &lit, unsigned depth, unsigned &budget) const;
  llvm::DenseMap<const void *, bool> arith;
  // Nonlinear arithmetic, value arithmetic and nonconstant-arm choices.
  llvm::DenseMap<const void *, unsigned> strides;
  // Constant arrays built here (kept alive, so the key stays theirs) and
  // the value each holds, plus memoisation by (index sort, value).
  llvm::DenseMap<const void *, std::pair<Ref, Ref>> filled;
  llvm::DenseMap<std::pair<const void *, const void *>, Ref> constArrays;
  struct Lambda {
    Def def;
    Ref below;
    std::function<bool(const Ref &)> misses;
    Def inside; // Set when this array supplies its own arbitrary inside values.
  };
  std::unordered_map<const void *, Lambda> lambdas;
  // Stores and choices rebuilt once with each range lambda replaced by
  // its old array (also for havoc) or the common writer, respectively.
  llvm::DenseMap<const void *, Ref> preservedArrays, writtenArrays;
  // A common writer when all reachable lambdas come from the same write.
  llvm::DenseMap<const void *, Ref> sharedWrite;
  std::unordered_map<const void *, Def> inWrite;
  // At most two descendants covering each array's reachable lambdas. Forward
  // their children when the union fits, otherwise keep the two choice arms.
  llvm::DenseMap<const void *, llvm::SmallVector<Ref, 2>> under;
  // (array, index) pairs whose reachable lambdas have already been constrained
  // at index.
  llvm::DenseSet<std::pair<const void *, const void *>> constrained;
  // Per reduced array and index, keep the index and the value there.
  llvm::DenseMap<std::pair<const void *, const void *>, std::pair<Ref, Ref>> reduced;
  // Per array and constant index, what select gave: a read walks up to 256
  // stores, and a load of an element reads it once per byte.
  llvm::DenseMap<std::pair<const void *, const void *>, Ref> selects;
  // Constant-index rows pinned by global constraints (for example, bases).
  llvm::DenseMap<std::pair<const void *, const void *>, Ref> pinnedSelects;
  std::vector<std::pair<const void *, const void *>> pinnedSelectOrder;
  bool arrayReadRanges = false;
  // Possible values of a read through stores, array choices and a filled
  // base. An empty list means the range is unknown.
  using ReadValues = llvm::SmallVector<Ref, 8>;
  // One complete selection over constant store indices, shared across
  // repeated range queries only when the read's index ranges agree.
  struct ReadSelection {
    const Node *read;
    llvm::SmallVector<std::optional<Range>, 2> index;
    ReadValues values;
  };
  std::optional<ReadSelection> lastSelection;
  ReadValues selectValues(const Node &n, Known known);

  // rangeOf: range, with each term also narrowed to the bounds known gives it.
  // Such a range holds only on known's path, so it is not kept, and nothing
  // folds by it but decide. A supplied fact is reused, including nullopt;
  // a null pointer asks known instead. A signed read can supply the
  // values it already collected under these same facts.
  std::optional<Range> rangeOf(const Ref &e, Known known,
                               const std::optional<Bounds> *fact = nullptr,
                               const ReadValues *selected = nullptr);
  // The shape of e, a node, after those of the operands shape reads,
  // each cached in ranges, or scratch under known, as it is found.
  std::optional<Range> shapes(const Ref &e, Known known, const ReadValues *selected = nullptr);
  // Whether a < b, or a <= b, holds for every value range (or srange, if
  // sign) gives them (1), for none (0), or neither (-1).
  int order(const Ref &a, const Ref &b, bool orEqual, bool sign, Known known = {});
  // The least and greatest value of e as signed numbers: from its range
  // when that does not cross the sign bit, the bounds known gives it, the
  // operand it sign-extends, and the least and greatest of an ite's arms'.
  // A supplied fact belongs to e; descendants still ask known. The result is
  // null when there are none (a path no execution takes) or e is wider
  // than 64 bits.
  std::optional<std::pair<int64_t, int64_t>> srange(const Ref &e, Known known,
                                                    const std::optional<Bounds> *fact = nullptr);
  // The range of arm where cond holds (or fails, when !holds), for an ite's
  // shape: met with what cond, or each side of the conjunction it is, says
  // of arm. The cached range of arm is left as it was, as that holds
  // without cond.
  std::optional<Range> armRange(const Ref &arm, const Ref &cond, bool holds, Known known);
  // The unsigned interval of arm where cond holds (or fails), when cond
  // compares x with a constant and arm is x, x extended as cond reads it,
  // or 0 minus either; null when that is no one interval or never happens.
  std::optional<std::pair<uint64_t, uint64_t>>
  armInterval(const Ref &arm, const Ref &cond, bool holds, Known known);
  // The range of n, a term of width bits, from its operands' (range's work).
  std::optional<Range> shape(const Node &n, unsigned width, Known known,
                             llvm::ArrayRef<Ref> selected);
  // range's results for one query under known, cleared per query (a
  // DenseMap shrinks when it clears, so a large query leaves no cost).
  llvm::DenseMap<const void *, std::optional<Range>> scratch;
  void clearScratch() {
    ++scratchClears;
    scratch.clear();
    sscratch.clear();
    resetKnownBudgets();
  }
  // How many ites one query or comparison under known looks into, range's
  // walk and srange's each. Past them an ite has its range on every path,
  // which ranges and sranges keep, met with what known says of the ite
  // itself: a chain of ites a state variable is joined into is otherwise
  // walked again by every query under a path's facts (#594).
  static constexpr unsigned MaxKnownItes = 32;
  // The same for terms of any kind, ites among them: a sum built in N steps
  // is otherwise walked whole by every comparison on it (#1233).
  static constexpr unsigned MaxKnownNodes = 256;
  struct KnownBudget {
    unsigned ites = MaxKnownItes, nodes = MaxKnownNodes;
  } knownBudget, knownSBudget;
  void resetKnownBudgets() { knownBudget = knownSBudget = {}; }
  // Whether a walk under known goes on into the operands of a term it has
  // not seen, which this counts: not past either budget.
  static bool lookInto(KnownBudget &budget, bool ite, Known known) {
    return !known || ((!ite || (budget.ites && budget.ites--)) && budget.nodes && budget.nodes--);
  }
  // Bits needed for every unsigned value of e, by its known bits and its
  // range on every path. Zero needs no bits.
  unsigned unsignedBits(const Ref &e);
  // Whether the ranges of a and b under known rule out the overflow op tests.
  bool rangesFit(Op op, const Ref &a, const Ref &b, Known known);
  bool fitsArithmetic(Op op, Ref a, Ref b);
  // knownBits' results, kept as ranges are.
  llvm::DenseMap<const void *, llvm::KnownBits> bitFacts;
  // The operand of n that n's bits hi to lo equal, or null.
  Ref sliceOperand(const Node &n, unsigned hi, unsigned lo);
  llvm::DenseMap<const void *, std::pair<Ref, uint64_t>> bounds;
  llvm::DenseMap<const void *, std::optional<Range>> ranges;
  // srange's results, kept as range's are: on every path in sranges, under
  // one query's known in sscratch, cleared with scratch.
  llvm::DenseMap<const void *, std::optional<std::pair<int64_t, int64_t>>> sranges, sscratch;
  // Per symbol, the terms found not to contain it (unique_ptr keeps each
  // set stable across recursive substitute calls).
  llvm::DenseMap<const void *, std::unique_ptr<llvm::DenseSet<const void *>>> freeOf;
  size_t freeOfEntries = 0;
  std::vector<camada::SMTExprRef> constraints; // what addConstraint asserted
  // Definitions belong to hash-consed terms. A cache hit after rollback
  // can reuse the term without visiting its builder again.
  void addDefinition(Ref c);
  std::vector<camada::SMTExprRef> definitions;
  uint64_t generation = 0;
  uint64_t boundsVersion = 0;
  uint64_t epoch = 0;
  bool layoutDelayed = false;
  Ref chainOrderLit;
  std::function<void()> chainOrderRelease;
  std::function<bool()> chainOrderNeeded;
  // Term identities; camada keeps every term alive while layout is pending.
  llvm::DenseSet<const void *> layoutBases, baseFree;
  std::vector<Ref> pendingLayout;
  std::vector<std::function<void()>> pendingEmitters;
  std::vector<Separation> pendingSeparations;
  std::vector<size_t> assertedSeparations;
  bool hasLayoutValidator = false;
  bool eagerSeparations = false;
  bool walkDone = false;
  bool keepQueries = false;
};

// How the exception solver::create's abort callback throws begins: the
// solver aborted on an internal error, and is not to be used again (#412).
inline constexpr llvm::StringLiteral SolverAborted("solver aborted: ");

// r, a check's answer from s, except that a std::bad_alloc or a solver abort
// thrown inside the check, which camada turns into an unknown answer, is
// thrown again: the next query would run on a solver left half updated
// (#399, #412). With mimalloc, its error hook ends the run at the failing
// allocation first.
inline camada::CheckResult checked(camada::SMTSolver &s, camada::CheckResult r) {
  if (r != camada::CheckResult::UNKNOWN)
    return r;
  std::string detail = s.reasonUnknownDetail();
  if (detail == "std::bad_alloc")
    throw std::bad_alloc();
  if (llvm::StringRef(detail).starts_with(SolverAborted))
    throw Unsupported(detail);
  return r;
}

} // namespace vereda::encode
