// Stage encode: LLVM values and instructions to camada terms. i1 values are
// Bool terms; every other integer is a bitvector of its width. Pointers are
// the memory stage's (object, offset) bitvectors. A struct of integers,
// pointers, floats and vectors is one bitvector with its fields' bits packed
// from the low bits up, so a pointer in a struct clang returns by value
// ({ptr, i32} on x86-64) keeps its object. A float in an
// IEEE format is a term of the solver's floating-point theory, which becomes
// its bits only where bits are needed: memory, bitcasts, vector elements and
// sign tests; a NaN's bits there are some NaN. With fp2bv a float is the
// bitvector of its bits everywhere, and an operation views it as camada's
// bit-vector encoded float, which propagates NaN payloads as hardware does.
// Operations round to nearest, ties to even, as C does by default, or in
// the mode a constrained intrinsic names (ir makes every operation of a
// program that calls fesetround one), and on constant operands fold with
// APFloat under the same rounding when it is known, so a value computed
// from constants alone is a constant. A NaN result folds natively
// to a NaN known as one, so that comparisons and operations on it fold too,
// while its bits stay any NaN's; with fp2bv it does not fold, since its bits
// are the encoding's. An x86_fp80 operation's NaN is the one x87 gives
// (x87NaN), constant when its operands are; one whose bits are not known
// (a native NaN widened, an operation on such a NaN) is still known as a
// NaN and folds as a native one does. A vector of integers, pointers
// or floats is one bitvector with element 0 in the low bits, as memory lays
// it out (an i1 element is one bit), and a bitcast to or from one keeps the
// bits; the scalarizer leaves vectors only where they cross calls.
#pragma once
#include "encode/terms.h"
#include "memory/memory.h"
#include "util/unsupported.h"
#include <camada/camada.h>
#include <llvm/ADT/APFloat.h>
#include <llvm/ADT/APInt.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/FloatingPointMode.h>
#include <llvm/ADT/StringMap.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instruction.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Value.h>
#include <cassert>
#include <iterator>
#include <optional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace llvm { class Loop; }

namespace vereda::encode {

using vereda::Unsupported;

class Encoder {
public:
  Encoder(Terms &t, memory::Memory &mem, bool fp2bv = false)
      : t(t), s(t.solver()), mem(mem),
        fpEncoding(fp2bv ? camada::FPEncoding::BV : camada::FPEncoding::Native) {
    mem.known = [this](const Term &x) { return known(facts, x); };
    mem.decideCondition = [this](const Term &c) {
      Term v = assuming(c);
      return this->t.isTrue(v) ? 1 : this->t.isFalse(v) ? 0 : -1;
    };
  }
  ~Encoder() {
    mem.known = {};
    mem.decideCondition = {};
  }
  camada::SMTSolver &solver() { return s; }
  Terms &terms() { return t; }
  unsigned symbolCount() const { return freshCount; }

  camada::SMTSortRef sort(llvm::Type *ty);
  // What the path being walked knows of a term from its assumptions and
  // branches: a Boolean condition's truth value, a term it equals
  // (Terms::equalities), a bitvector constant or
  // a leaf such as a symbol, which value() returns in its place so that
  // what is built from it folds, and bounds (Terms::narrow), by which a
  // comparison of it folds as it is encoded. A term equal to a leaf keeps
  // no bounds of its own: the leaf's, at the end of the chain, are both
  // terms'. Float intervals keep numeric endpoints and NaN separately; their
  // keys include the format because fp2bv can interpret the same bits in
  // different formats. Terms live as long as the solver.
  struct FloatBounds {
    llvm::APFloat lo, hi;
    bool loOpen = false, hiOpen = false;
    bool numeric = true, nan = true;
    bool operator==(const FloatBounds &o) const {
      return lo.bitwiseIsEqual(o.lo) && hi.bitwiseIsEqual(o.hi) &&
             loOpen == o.loOpen && hiOpen == o.hiOpen && numeric == o.numeric && nan == o.nan;
    }
  };
  struct Fact {
    Term equal;
    std::optional<Terms::Bounds> bounds;
    // Most facts are integer or Boolean; allocate float endpoints only when used.
    std::shared_ptr<const FloatBounds> floating;
    bool operator==(const Fact &o) const {
      return equal == o.equal && bounds == o.bounds &&
             (floating == o.floating || (floating && o.floating && *floating == *o.floating));
    }
  };
  // The walker keeps them per path, in a persistent map (cellmap.h) that
  // each arrival copies as a pointer.
  using Facts = memory::Trie<Fact>;
  Facts facts;
  static Facts::Key key(const Term &x) {
    return {reinterpret_cast<uintptr_t>(x.id()), 0};
  }
  // Adds to into what cond, which holds on its path, says of its terms.
  void learn(const Term &cond, Facts &into);
  // What two paths' facts on one term both say, if anything: for a join.
  static std::optional<Fact> join(const Fact &a, const Fact &b);
  // The term facts makes x equal to at the end of its chain, else x.
  Term root(const Facts &facts, Term x);
  // The bounds facts gives x, if any.
  std::optional<Terms::Bounds> known(const Facts &facts, const Term &x);
  // e as the path being walked sees it (Terms::assuming).
  Term assuming(Term e);
  // Native floating constants can be solver conversions of literal bits.
  // Count them like the corresponding BV literals in folded loops, without
  // exempting conversions of symbolic inputs.
  size_t chargeGrowth(Term value, llvm::DenseSet<uint64_t> &seen, size_t limit,
                      bool countUse = false) const {
    if (value && !floatBits.empty() && floatBits.contains(value.id()) &&
        t.solverTerm(value)->getKind() == camada::SMTExprKind::BVToIEEEFP)
      return 0;
    return t.chargeGrowth(value, seen, limit, countUse, /*symbolsCharged=*/true);
  }
  // The term bound to v, with facts applied, or a constant. Undef and
  // poison are a fresh value per use.
  Term value(const llvm::Value *v);
  void bind(const llvm::Value *v, Term term) {
    if (outsideInputs)
      bindOutsideInput(v, term);
    if (!checkpointActive && logDepth == 0) {
      env[v] = std::move(term);
      return;
    }
    auto [it, inserted] = env.try_emplace(v, std::move(term));
    Term old;
    if (!inserted) {
      old = std::move(it->second);
      it->second = std::move(term);
    }
    if (checkpointActive) {
      checkpointSaved.try_emplace(v, old);
      if (logDepth > 0)
        suffixLog.emplace_back(v, std::move(old));
    } else {
      undoLog.emplace_back(v, std::move(old));
    }
  }
  // The term bound to v, or a null term.
  Term bound(const llvm::Value *v) const { return env.lookup(v); }
  // Scalar proof reads must bind outside integers even through a nullable
  // lookup (notably SCEV evaluation). Inside values remain nullable.
  Term bound(const llvm::Value *v) {
    if (outsideInputs && isOutsideInput(v))
      return outsideValue(v);
    return env.lookup(v);
  }
  // Undo-log marks for recursive calls and incremental BMC checkpoints,
  // avoiding full env copies and per-instruction scans.
  struct BindingPosition {
    size_t pos = 0;
    bool inSuffix = false;
  };
  // Call states keep depth handles so retirement can rebase their positions.
  struct BindingsMark {
    size_t depth = 0;
  };
  struct CheckpointMark {
    std::vector<BindingPosition> positions;
  };
  BindingsMark markBindings() {
    bindingPositions.push_back(checkpointActive
        ? BindingPosition{suffixLog.size(), true}
        : BindingPosition{undoLog.size(), false});
    return BindingsMark{logDepth++};
  }
  void restoreBindings(BindingsMark mark) {
    assert(logDepth > 0 && mark.depth == logDepth - 1);
    BindingPosition m = bindingPositions.back();
    bindingPositions.pop_back();
    auto replay = [&](std::vector<std::pair<const llvm::Value *, Term>> &log, size_t to) {
      for (size_t i = log.size(); i > to; --i) {
        auto &[v, old] = log[i - 1];
        if (old)
          env[v] = std::move(old);
        else
          env.erase(v);
      }
      log.resize(to);
    };
    if (!checkpointActive) {
      assert(!m.inSuffix);
      replay(undoLog, m.pos);
      --logDepth;
      return;
    }
    if (m.inSuffix) {
      replay(suffixLog, m.pos);
      --logDepth;
      return;
    }
    replay(suffixLog, 0);
    assert(m.pos <= prefixCursor);
    for (size_t i = prefixCursor; i > m.pos; --i) {
      const llvm::Value *v = undoLog[i - 1].first;
      const Term &old = undoLog[i - 1].second;
      auto it = env.find(v);
      if (it != env.end()) {
        checkpointSaved.try_emplace(v, it->second);
        if (old)
          it->second = old;
        else
          env.erase(it);
      } else {
        checkpointSaved.try_emplace(v, Term{});
        if (old)
          env.try_emplace(v, old);
      }
    }
    prefixCursor = m.pos;
    --logDepth;
  }
  // Visits the bindings made since the outermost mark, latest first: the
  // value bound, the term it replaced (null if none), and how many of the
  // marks were set before it.
  void visitBindings(
      llvm::function_ref<void(const llvm::Value *, const Term &, size_t)> visit) const {
    size_t prefix = checkpointActive ? prefixCursor : undoLog.size();
    size_t depth = logDepth;
    for (size_t i = prefix + suffixLog.size(); depth && i-- > 0;) {
      auto start = [&](const BindingPosition &m) { return m.inSuffix ? prefix + m.pos : m.pos; };
      while (depth && start(bindingPositions[depth - 1]) > i)
        --depth;
      if (depth) {
        const auto &[v, old] = i < prefix ? undoLog[i] : suffixLog[i - prefix];
        visit(v, old, depth);
      }
    }
  }
  CheckpointMark markCheckpoint() {
    assert(!checkpointActive);
    checkpointActive = true;
    prefixCursor = undoLog.size();
    checkpointNext = freshNext;
    return CheckpointMark{bindingPositions};
  }
  void restoreCheckpoint(CheckpointMark m) {
    assert(checkpointActive);
    for (auto &[v, saved] : checkpointSaved) {
      if (saved)
        env[v] = std::move(saved);
      else
        env.erase(v);
    }
    checkpointSaved.clear();
    suffixLog.clear();
    checkpointActive = false;
    bindingPositions = std::move(m.positions);
    logDepth = bindingPositions.size();
    freshNext = checkpointNext;
  }
  // Preserve the live undo history, rebasing recursive marks from the two
  // checkpoint journals into one. Entries beyond prefixCursor have already
  // been replayed and are needed only by checkpoint restoration.
  bool canDiscardCheckpoint() const { return checkpointActive; }
  void discardCheckpoint() {
    assert(checkpointActive);
    assert(prefixCursor <= undoLog.size());
    assert(bindingPositions.size() == logDepth);
    undoLog.resize(prefixCursor);
    for (auto &mark : bindingPositions) {
      if (mark.inSuffix) {
        mark.pos += prefixCursor;
        mark.inSuffix = false;
      } else {
        assert(mark.pos <= prefixCursor);
      }
    }
    undoLog.insert(undoLog.end(), std::make_move_iterator(suffixLog.begin()),
                   std::make_move_iterator(suffixLog.end()));
    checkpointActive = false;
    checkpointSaved.clear();
    suffixLog.clear();
    if (logDepth == 0)
      undoLog.clear();
  }
  // A value of type ty as the bits memory holds, and back: the identity
  // except for floats in the solver's theory.
  Term toBits(Term v, llvm::Type *ty);
  Term fromBits(Term bits, llvm::Type *ty);
  // a + b (opcode FAdd) or a - b (FSub) on two values of the floating-point
  // type ty, with the given rounding mode (nearest even by default).
  Term fpBinary(unsigned opcode, Term a, Term b, llvm::Type *ty,
                std::optional<llvm::RoundingMode> mode = llvm::RoundingMode::NearestTiesToEven);
  // minnum/maxnum and minimumnum/maximumnum (a NaN operand gives the other)
  // or minimum/maximum (a NaN operand gives NaN) of two values of the
  // floating-point type ty, ordering -0 below +0; id is the intrinsic's.
  // With nsz (minnum/maxnum only) two zeros give either, chosen freely.
  Term fpMinMax(unsigned id, Term a, Term b, llvm::Type *ty, bool nsz = false);
  // Scalar proof transitions may read arbitrary outside integer inputs.
  // Roots outlive path binding rollback, so all paths share each input.
  struct OutsideInputs {
    explicit OutsideInputs(const llvm::Loop &loop) : loop(loop) {}
    const llvm::Loop &loop;
    llvm::DenseMap<const llvm::Value *, Term> bindings;
  };
  OutsideInputs *outsideInputs = nullptr;
  // A fresh unconstrained term of v's type, named after its origin (nondet
  // calls, arguments); for a pointer, a fresh address converted to one,
  // which, for an outside one (from the environment rather than a pre-state
  // left arbitrary), is null or past the first page (memory.h).
  Term fresh(llvm::Type *ty, const std::string &name, bool outside = false);
  // Encodes arithmetic, comparison, cast, select, freeze, extractvalue,
  // insertvalue and getelementptr, binding the result.
  void encode(llvm::Instruction &inst);
  // Encodes the arithmetic intrinsics (llvm.*.with.overflow), binding the
  // result. Returns false for any other intrinsic.
  bool intrinsic(llvm::CallBase &c);
  // The value of __vereda_rounding (models/fenv.c), an FE_ mode, for the
  // next constrained operation with dynamic rounding; null rounds to
  // nearest. The walker reads it from memory before such an operation.
  void setRounding(Term mode) { dynamicRounding = mode; }
  // v != 0 as a Bool term, for assume and assert arguments and branch conditions.
  Term isTrue(const llvm::Value *v);
  // An integer term (Bool for i1) as a bitvector of width bits, extending by
  // sign or zero, or truncating.
  Term resize(Term v, unsigned width, bool isSigned);

private:
  bool isOutsideInput(const llvm::Value *v) const;
  Term outsideValue(const llvm::Value *v);
  void bindOutsideInput(const llvm::Value *v, const Term &term);
  Term dynamicRounding; // see setRounding
  unsigned vectorElementWidth(llvm::Type *ty);
  unsigned packedWidth(llvm::Type *ty);
  Term toField(Term v, llvm::Type *ty);
  Term fromField(Term bits, llvm::Type *ty);
  Term replaceBits(Term v, unsigned low, Term part);
  Term toBool(Term bv);
  Term fromBool(Term b, unsigned width);
  // lhs opcode rhs; a floating-point result rounds in mode.
  Term binary(unsigned opcode, const llvm::Value *lhs, const llvm::Value *rhs,
              std::optional<llvm::RoundingMode> mode = llvm::RoundingMode::NearestTiesToEven);
  // op cast to dst; a conversion that rounds rounds in mode.
  Term castTo(unsigned opcode, const llvm::Value *op, llvm::Type *dst,
              std::optional<llvm::RoundingMode> mode = llvm::RoundingMode::NearestTiesToEven);
  // g's address; from base, when given, in place of its pointer operand's value.
  Term gep(const llvm::GEPOperator &g, Term base = {});
  camada::SMTSortRef fpSort(llvm::Type *ty);
  camada::SMTSortRef fpSort(llvm::Type *ty, camada::FPEncoding encoding);
  // v as a float of the theory or encoding, for camada's operations on floats.
  camada::SMTExprRef fp(const llvm::Value *v);
  camada::SMTExprRef fp(Term x, llvm::Type *ty); // as above, for a value's term
  Term bits(const camada::SMTExprRef &fp, llvm::Type *ty); // an operation's result as a value
  // x, a value of type ty in that type's encoding, as a float in camada's
  // bit-vector encoding; and such a float back as a value of type ty.
  camada::SMTExprRef bvFloat(Term x, llvm::Type *ty);
  Term fromBVFloat(const camada::SMTExprRef &f, llvm::Type *ty);
  // x86_fp80 bits without the explicit integer bit, and back; bits of any
  // other type unchanged.
  Term toIEEELayout(Term b, llvm::Type *ty);
  Term fromIEEELayout(Term b, llvm::Type *ty);
  bool native() const { return fpEncoding == camada::FPEncoding::Native; }
  // Bitwuzla's native FP theory supports only IEEE interchange formats
  // (half, float, double, fp128); x86_fp80 and bfloat always use camada's
  // bit-vector FP encoding.
  bool useNative(llvm::Type *ty) const {
    return native() && !ty->isX86_FP80Ty() && !ty->isBFloatTy();
  }
  camada::FPEncoding fpEncodingOf(llvm::Type *ty) const {
    return useNative(ty) ? camada::FPEncoding::Native : camada::FPEncoding::BV;
  }
  Term signBit(const llvm::Value *v); // true when v's sign bit is set
  Term signBit(Term x, llvm::Type *ty); // same, for a term
  camada::SMTExprRef rm(camada::RM mode, llvm::Type *ty);
  // The rounding a constrained intrinsic's argument names, for ty.
  camada::SMTExprRef roundingFor(std::optional<llvm::RoundingMode> mode, llvm::Type *ty);
  // The same rounding when it is known: a static one, or dynamic with
  // __vereda_rounding unset or a constant.
  std::optional<llvm::RoundingMode> knownRounding(std::optional<llvm::RoundingMode> mode);
  // v rounded to an integral value in mode, folded when v and the mode are known.
  Term integral(const llvm::Value *v, std::optional<llvm::RoundingMode> mode);
  // The square root of v, and a * b + c with one rounding, rounded in mode
  // and folded when the operands and the mode are known.
  Term fpSqrt(const llvm::Value *v, std::optional<llvm::RoundingMode> mode);
  Term fpFMA(const llvm::Value *a, const llvm::Value *b, const llvm::Value *c,
             std::optional<llvm::RoundingMode> mode);
  bool constrained(llvm::CallBase &c);
  Term fcmp(llvm::CmpInst::Predicate p, const llvm::Value *a, const llvm::Value *b);
  Term fcmp(llvm::CmpInst::Predicate p, Term a, Term b, llvm::Type *ty,
            unsigned &splits, bool arm = false);
  struct FloatComparison {
    Term value;
    llvm::APFloat constant;
    llvm::CmpInst::Predicate predicate;
  };
  // Metadata only: answers remain in the path's Facts, never in this map.
  llvm::DenseMap<const void *, FloatComparison> floatComparisons;
  void learnFloat(const Term &condition, bool holds, Facts &into, unsigned &splits,
                  unsigned depth = 0);
  int decideFloat(const Term &condition) const;

  // Whether the float with these bits is in one of the classes of mask, as
  // llvm.is.fpclass takes it.
  Term fpClass(const Term &x, llvm::Type *ty, unsigned mask);
  bool fpIntrinsic(llvm::CallBase &c);
  // v's value when its term is a constant float of an IEEE format.
  std::optional<llvm::APFloat> constFloat(const llvm::Value *v);
  std::optional<llvm::APFloat> constFloat(Term value, llvm::Type *ty);
  // The constant float f as a value of type ty, and the same for the result
  // of an operation on constants, except null for a NaN outside the solver's
  // theory, whose bits are the hardware's (fp2bv, x86_fp80).
  Term floatValue(const llvm::APFloat &f, llvm::Type *ty);
  Term folded(const llvm::APFloat &r, llvm::Type *ty);
  // Records that x, a float of type ty, is a NaN, so that constFloat gives
  // one for it: in the solver's theory toBits still gives it any NaN's bits,
  // and an x86_fp80 x keeps its own (fp80NaNs). Other types are not recorded.
  void knownNaN(const Term &x, llvm::Type *ty);
  // The NaN x87 gives for an operation on the x86_fp80 values a and b (a
  // twice for one operand) whose result is a NaN; constant for constants.
  Term x87NaN(Term a, Term b);
  // r, the result of such an operation, with x87's NaN where it is a NaN;
  // r itself for a type other than x86_fp80.
  Term x87(Term r, Term a, Term b, llvm::Type *ty);

  Terms &t;
  camada::SMTSolver &s;
  memory::Memory &mem;
  camada::FPEncoding fpEncoding;
  llvm::DenseMap<const llvm::Value *, Term> env;
  struct ConstEval {
    llvm::DenseMap<const llvm::Value *, Term> cached;
    llvm::DenseMap<const llvm::Value *, llvm::SmallVector<Term, 2>> undef;
  };
  ConstEval *constEval = nullptr;
  // The address of each constant getelementptr with constant indices, and the
  // value of its pointer operand it was made from: the same term at every use
  // while that value is the same (an undef operand's never is).
  llvm::DenseMap<const llvm::Value *, std::pair<Term, Term>> constantGeps;
  std::vector<std::pair<const llvm::Value *, Term>> undoLog;
  std::vector<std::pair<const llvm::Value *, Term>> suffixLog;
  llvm::DenseMap<const llvm::Value *, Term> checkpointSaved;
  std::vector<BindingPosition> bindingPositions;
  unsigned logDepth = 0;
  size_t prefixCursor = 0;
  bool checkpointActive = false;
  // In the solver's theory, one term per constant float, keyed by its bits
  // (so -0 and +0 stay apart), and the bits of each such term; for a NaN
  // they say only that it is one (knownNaN), since toBits gives any NaN's.
  llvm::DenseMap<std::pair<const llvm::fltSemantics *, llvm::APInt>, Term> floatTerms;
  llvm::DenseMap<const void *, llvm::APInt> floatBits; // by Term id
  // x86_fp80 values known to be NaN whose bits may not be, by Term id.
  llvm::DenseSet<const void *> fp80NaNs;
  // The floating-point term a bit-vector from toBits() came from, keyed by
  // bit-vector Term id and IEEE format, so fromBits(toBits(v, ty), ty)
  // returns v without a round-trip through mkBVToIEEEFP.
  llvm::DenseMap<std::pair<const void *, const llvm::fltSemantics *>, Term> bitsFloat;
  // The floats fabs, fneg and copysign made in the solver's theory, by Term
  // id, with their operands: such a result's bits are its operand's with the
  // sign changed (toBits), NaN or not, which bits taken from the result
  // itself would not keep for a NaN (#599).
  struct SignOp {
    enum Kind { Abs, Neg, Copy } kind;
    Term x, sign; // sign: copysign's second operand
  };
  llvm::DenseMap<const void *, SignOp> signOps;
  // Keep the snapshot alive so its fact pointers remain valid and any
  // mutation produces a different root. Joins need the original links.
  struct Resolved {
    Term root;
    const Fact *last;
  };
  Facts resolvedFacts;
  llvm::DenseMap<const Fact *, Resolved> resolved;
  Resolved resolve(const Facts &facts, Term x);
  // Retaining the snapshot makes mutations copy on write, so identity is
  // a version even when narrow calls set between two of its queries.
  Facts narrowFacts;
  uint64_t narrowVersion = 0;
  Terms::NarrowMemo narrowMemo;
  // Built lazily from assumedFacts and extended while its premises survive.
  std::optional<Terms::OrderRelations> assumedOrders;
  // Results of assuming() for the facts snapshot in assumedFacts, keyed by Term id,
  // and the nodes its walks of data folded in full (Terms::assuming's memo):
  // a value built from an earlier one is walked down to that one only.
  // Boolean values, which Boolean facts fold too, get a new memo per walk:
  // with a shared one their walks reach further, and lib_glob_append's
  // formula grew by 9% and took a quarter longer to solve.
  Facts assumedFacts;
  llvm::DenseMap<const void *, Term> assumedCache;
  Terms::Assumed assumedNodes;
  // Terms::scratchClears after the last assuming(): while it is unchanged,
  // Terms' scratch holds ranges under assumedFacts only.
  uint64_t assumedClears = 0;
  // The symbols fresh() made; per name, the next number it gives, the
  // numbers at the active checkpoint, and how many it has made.
  unsigned freshCount = 0;
  llvm::StringMap<unsigned> freshNext, checkpointNext, freshMade;
};

std::string describe(const llvm::Value *v);

} // namespace vereda::encode
