#include "solver/float_boxes.h"
#include <algorithm>
#include <camada/camadafeatures.h>
#include <cmath>
#include <llvm/ADT/APFloat.h>
#include <llvm/ADT/APSInt.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/IR/ConstantRange.h>
#include <optional>
#if CAMADA_HAVE_BITWUZLA
#include <camada/solvers/bitwuzlasolver.h>
#endif

using namespace llvm;

namespace vereda::solver {

#if CAMADA_HAVE_BITWUZLA
namespace {

const fltSemantics *semantics(BitwuzlaTerm t) {
  auto sort = bitwuzla_term_get_sort(t);
  auto e = bitwuzla_sort_fp_get_exp_size(sort), m = bitwuzla_sort_fp_get_sig_size(sort);
  if (e == 5 && m == 11) return &APFloat::IEEEhalf();
  if (e == 8 && m == 24) return &APFloat::IEEEsingle();
  if (e == 11 && m == 53) return &APFloat::IEEEdouble();
  if (e == 15 && m == 113) return &APFloat::IEEEquad();
  return nullptr;
}

// A set of values that contains the term's value. A float is the numbers in
// [lo, hi] when number is set, compared numerically, so a range with zero
// holds both zeros, and NaN when nan is set. exact says that the term has a
// single value, sign of zero included.
struct Value {
  enum Kind { Bool, BV, FP, Other } kind = Other;
  bool canTrue = true, canFalse = true;
  std::optional<ConstantRange> bits;
  std::optional<APFloat> lo, hi;
  bool number = false, nan = false, exact = false;

  static Value boolean(bool t, bool f) {
    Value v;
    v.kind = Bool, v.canTrue = t, v.canFalse = f;
    return v;
  }
  static Value range(ConstantRange r) {
    Value v;
    v.kind = BV, v.bits = std::move(r);
    return v;
  }
  static Value onlyNaN(const fltSemantics &sem) {
    Value v = numbers(APFloat::getZero(sem), APFloat::getZero(sem), true);
    v.number = false, v.exact = true;
    return v;
  }
  static Value numbers(APFloat lo, APFloat hi, bool nan) {
    Value v;
    v.kind = FP, v.number = true, v.nan = nan;
    // A bound that is not a number says nothing.
    if (lo.isNaN()) lo = APFloat::getInf(lo.getSemantics(), true);
    if (hi.isNaN()) hi = APFloat::getInf(hi.getSemantics());
    v.lo = std::move(lo), v.hi = std::move(hi);
    return v;
  }
  static Value anyFloat(const fltSemantics &sem) {
    return numbers(APFloat::getInf(sem, true), APFloat::getInf(sem), true);
  }
  static Value point(const APFloat &f) {
    if (f.isNaN()) return onlyNaN(f.getSemantics());
    Value v = numbers(f, f, false);
    v.exact = true;
    return v;
  }
  bool contains(const APFloat &f) const {
    return number && *lo <= f && f <= *hi;
  }
  bool zero() const { return contains(APFloat::getZero(lo->getSemantics())); }
  bool infinite() const { return number && (lo->isInfinity() || hi->isInfinity()); }
  bool operator==(const Value &o) const {
    return kind == o.kind && canTrue == o.canTrue && canFalse == o.canFalse && bits == o.bits &&
           number == o.number && nan == o.nan && exact == o.exact && lo.has_value() == o.lo.has_value() &&
           (!lo || (lo->bitwiseIsEqual(*o.lo) && hi->bitwiseIsEqual(*o.hi)));
  }
  bool single() const {
    return kind == Bool ? canTrue != canFalse : kind == BV ? bits->isSingleElement() : exact;
  }
};

struct Node {
  BitwuzlaKind kind;
  SmallVector<unsigned, 3> kids;
  BitwuzlaTerm term;
  Value value; // of a constant, and the starting set of an input
  uint64_t x = 0, y = 0;
  unsigned width = 0;
  const fltSemantics *sem = nullptr;
  bool input = false, constant = false, bitsOf = false, isBool = false;
};

Value hull(const Value &a, const Value &b) {
  if (a.kind == Value::Bool)
    return Value::boolean(a.canTrue || b.canTrue, a.canFalse || b.canFalse);
  if (a.kind == Value::BV)
    return Value::range(a.bits->unionWith(*b.bits));
  if (a.kind != Value::FP)
    return {};
  if (!a.number || !b.number) {
    Value v = a.number ? a : b;
    if (a.nan != b.nan || a.number != b.number) v.exact = false;
    v.nan = a.nan || b.nan;
    return v;
  }
  Value v = Value::numbers(*a.lo < *b.lo ? *a.lo : *b.lo, *a.hi > *b.hi ? *a.hi : *b.hi,
                           a.nan || b.nan);
  v.exact = a.exact && b.exact && a.lo->bitwiseIsEqual(*b.lo);
  return v;
}

// Position in the order of the numbers, both zeros at 0, and the number back.
APInt ordinal(const APFloat &f) {
  APInt magnitude = abs(f).bitcastToAPInt();
  return f.isNegative() ? -magnitude : magnitude;
}
APFloat fromOrdinal(const fltSemantics &sem, const APInt &o) {
  APFloat f(sem, o.abs());
  return o.isNegative() ? -f : f;
}

// The number of values, one bit wider so that the full set fits.
APInt count(const ConstantRange &r) {
  unsigned w = r.getBitWidth();
  return r.isFullSet() ? APInt::getOneBitSet(w + 1, w) : (r.getUpper() - r.getLower()).zext(w + 1);
}

// How many halvings a value may still need, and its two halves, which cover it.
unsigned size(const Value &v) {
  if (v.single()) return 0;
  if (v.kind == Value::Bool) return 1;
  if (v.kind == Value::BV) return (count(*v.bits) - 1).getActiveBits();
  if (v.nan) return APFloat::semanticsSizeInBits(v.lo->getSemantics()) + 1;
  return std::max(1u, (ordinal(*v.hi) - ordinal(*v.lo)).getActiveBits());
}

// Covers the numbers between two ordinals, both ends included.
Value between(const fltSemantics &sem, const APInt &lo, const APInt &hi) {
  if (lo == hi && !lo.isZero()) return Value::point(fromOrdinal(sem, lo));
  return Value::numbers(fromOrdinal(sem, lo), fromOrdinal(sem, hi), false);
}

std::pair<Value, Value> halves(const Value &v) {
  if (v.kind == Value::Bool)
    return {Value::boolean(false, true), Value::boolean(true, false)};
  if (v.kind == Value::BV) {
    APInt lo = v.bits->getLower(), n = count(*v.bits).lshr(1).trunc(lo.getBitWidth());
    return {Value::range(ConstantRange::getNonEmpty(lo, lo + n)),
            Value::range(ConstantRange::getNonEmpty(lo + n, v.bits->getUpper()))};
  }
  const auto &sem = v.lo->getSemantics();
  if (v.nan)
    return {Value::onlyNaN(sem), between(sem, ordinal(*v.lo), ordinal(*v.hi))};
  if (v.lo->isZero() && v.hi->isZero())
    return {Value::point(APFloat::getZero(sem, true)), Value::point(APFloat::getZero(sem))};
  APInt lo = ordinal(*v.lo), hi = ordinal(*v.hi);
  APInt mid = lo + (hi - lo).lshr(1);
  return {between(sem, lo, mid), between(sem, mid + 1, hi)};
}

Value middle(Value v) {
  while (!v.single()) {
    // Prefer a number, then the last value of the lower half.
    auto [a, b] = halves(v);
    if (v.kind == Value::FP && v.nan) {
      v = b;
      continue;
    }
    if (v.kind == Value::Bool) return a;
    if (v.kind == Value::BV) return Value::range(ConstantRange(b.bits->getLower()));
    return Value::point(*b.lo);
  }
  return v;
}

// The formula as a list of nodes, operands first.
struct Formula {
  std::vector<Node> nodes;
  // The query at hand: the claim and the facts over its inputs, their nodes
  // that a box changes, and the inputs among them.
  std::vector<unsigned> roots, live, inputs;
  std::vector<Value> values;
  std::vector<char> matters; // by node, for openInputs
  std::vector<char> changed; // by node, for possible; never set for a constant
  bool current = false;      // values are those of some box of this query
  bool floating = false;     // the query has a floating-point value
  // Comparing two equal numbers has either result: wanted, and in the values.
  bool loose = false, wasLoose = false;
  // What the last box leaves open: the conditions without a value, and the
  // exponents that the results still range over.
  std::pair<size_t, size_t> unsettled;
  DenseMap<BitwuzlaTerm, unsigned> index;
  DenseMap<BitwuzlaTerm, BitwuzlaTerm> defined; // by an asserted equality
  DenseMap<BitwuzlaTerm, BitwuzlaTerm> bitsOf;  // v, given to_fp(v) = f
  DenseMap<BitwuzlaTerm, BitwuzlaTerm> source;  // the assertion defining a term

  static SmallVector<BitwuzlaTerm, 4> children(BitwuzlaTerm t) {
    size_t n = 0;
    auto *c = bitwuzla_term_get_children(t, &n);
    return {c, c + n};
  }

  void collect(BitwuzlaTerm fact, SmallVectorImpl<BitwuzlaTerm> &facts) {
    SmallVector<BitwuzlaTerm> work{fact};
    while (!work.empty()) {
      auto t = work.pop_back_val();
      auto kind = bitwuzla_term_get_kind(t);
      auto c = children(t);
      if (kind == BITWUZLA_KIND_AND) {
        work.append(c.begin(), c.end());
        continue;
      }
      if ((kind == BITWUZLA_KIND_EQUAL || kind == BITWUZLA_KIND_IFF) && c.size() == 2) {
        auto name = [](BitwuzlaTerm x) {
          auto k = bitwuzla_term_get_kind(x);
          return k == BITWUZLA_KIND_APPLY || k == BITWUZLA_KIND_CONSTANT;
        };
        bool used = false;
        for (unsigned i : {0u, 1u})
          if (name(c[i])) {
            if ((used = defined.try_emplace(c[i], c[1 - i]).second)) source[c[i]] = t;
            break;
          } else if (bitwuzla_term_get_kind(c[i]) == BITWUZLA_KIND_FP_TO_FP_FROM_BV &&
                     name(children(c[i])[0])) {
            auto v = children(c[i])[0];
            if ((used = bitsOf.try_emplace(v, c[1 - i]).second)) source[v] = t;
            break;
          }
        if (used) continue;
      }
      facts.push_back(t);
    }
  }

  // Unknown terms become inputs: whatever they equal lies in some box.
  unsigned add(BitwuzlaTerm root) {
    SmallVector<std::pair<BitwuzlaTerm, bool>> work{{root, false}};
    DenseSet<BitwuzlaTerm> open;
    auto next = [&](BitwuzlaTerm t) -> BitwuzlaTerm {
      if (auto it = defined.find(t); it != defined.end()) return it->second;
      if (auto it = bitsOf.find(t); it != bitsOf.end()) return it->second;
      return nullptr;
    };
    while (!work.empty()) {
      auto [t, done] = work.pop_back_val();
      if (index.contains(t)) continue;
      auto kind = bitwuzla_term_get_kind(t);
      auto def = next(t);
      SmallVector<BitwuzlaTerm, 4> kids;
      if (def)
        kids = {def};
      else if (handled(kind))
        kids = children(t);
      if (!done) {
        open.insert(t);
        work.push_back({t, true});
        for (auto k : kids)
          if (!index.contains(k)) {
            if (open.contains(k)) { // a definition that leads back to itself
              defined.erase(k), bitsOf.erase(k);
              cut.insert(t);
              continue;
            }
            work.push_back({k, false});
          }
        continue;
      }
      open.erase(t);
      Node n;
      n.kind = kind, n.term = t;
      n.isBool = bitwuzla_term_is_bool(t);
      if (bitwuzla_term_is_bv(t))
        n.width = bitwuzla_sort_bv_get_size(bitwuzla_term_get_sort(t));
      if (bitwuzla_term_is_fp(t))
        n.sem = semantics(t);
      bool ready = !cut.contains(t) && llvm::all_of(kids, [&](auto k) { return index.contains(k); });
      if (ready && def && defined.contains(t))
        n.kind = BITWUZLA_KIND_VARIABLE; // stands for its definition
      else if (ready && def)
        n.bitsOf = true;
      if (ready)
        for (auto k : kids)
          n.kids.push_back(index[k]);
      if (bitwuzla_term_is_value(t))
        constant(n);
      else if (!ready || kids.empty())
        unknown(n);
      else {
        size_t count = 0;
        if (!def && bitwuzla_term_is_indexed(t)) {
          auto *ix = bitwuzla_term_get_indices(t, &count);
          n.x = ix[0], n.y = count > 1 ? ix[1] : 0;
        }
      }
      index[t] = nodes.size();
      nodes.push_back(std::move(n));
    }
    return index[root];
  }
  DenseSet<BitwuzlaTerm> cut;

  static bool handled(BitwuzlaKind k) {
    switch (k) {
    case BITWUZLA_KIND_AND: case BITWUZLA_KIND_OR: case BITWUZLA_KIND_NOT: case BITWUZLA_KIND_XOR:
    case BITWUZLA_KIND_IMPLIES: case BITWUZLA_KIND_IFF: case BITWUZLA_KIND_EQUAL:
    case BITWUZLA_KIND_ITE:
    case BITWUZLA_KIND_BV_ADD: case BITWUZLA_KIND_BV_SUB: case BITWUZLA_KIND_BV_MUL:
    case BITWUZLA_KIND_BV_AND: case BITWUZLA_KIND_BV_OR: case BITWUZLA_KIND_BV_XOR:
    case BITWUZLA_KIND_BV_NOT: case BITWUZLA_KIND_BV_NEG: case BITWUZLA_KIND_BV_SHL:
    case BITWUZLA_KIND_BV_SHR: case BITWUZLA_KIND_BV_ASHR: case BITWUZLA_KIND_BV_UDIV:
    case BITWUZLA_KIND_BV_UREM: case BITWUZLA_KIND_BV_CONCAT: case BITWUZLA_KIND_BV_EXTRACT:
    case BITWUZLA_KIND_BV_ZERO_EXTEND: case BITWUZLA_KIND_BV_SIGN_EXTEND:
    case BITWUZLA_KIND_BV_REDAND: case BITWUZLA_KIND_BV_REDOR:
    case BITWUZLA_KIND_BV_ULT: case BITWUZLA_KIND_BV_ULE: case BITWUZLA_KIND_BV_UGT:
    case BITWUZLA_KIND_BV_UGE: case BITWUZLA_KIND_BV_SLT: case BITWUZLA_KIND_BV_SLE:
    case BITWUZLA_KIND_BV_SGT: case BITWUZLA_KIND_BV_SGE:
    case BITWUZLA_KIND_FP_ABS: case BITWUZLA_KIND_FP_NEG: case BITWUZLA_KIND_FP_ADD:
    case BITWUZLA_KIND_FP_SUB: case BITWUZLA_KIND_FP_MUL: case BITWUZLA_KIND_FP_DIV:
    case BITWUZLA_KIND_FP_SQRT: case BITWUZLA_KIND_FP_FMA: case BITWUZLA_KIND_FP_RTI:
    case BITWUZLA_KIND_FP_EQUAL: case BITWUZLA_KIND_FP_LT: case BITWUZLA_KIND_FP_LEQ:
    case BITWUZLA_KIND_FP_GT: case BITWUZLA_KIND_FP_GEQ: case BITWUZLA_KIND_FP_IS_NAN:
    case BITWUZLA_KIND_FP_IS_INF: case BITWUZLA_KIND_FP_IS_ZERO: case BITWUZLA_KIND_FP_IS_NORMAL:
    case BITWUZLA_KIND_FP_IS_SUBNORMAL: case BITWUZLA_KIND_FP_IS_NEG: case BITWUZLA_KIND_FP_IS_POS:
    case BITWUZLA_KIND_FP_FP:
    case BITWUZLA_KIND_FP_TO_FP_FROM_BV: case BITWUZLA_KIND_FP_TO_FP_FROM_FP:
    case BITWUZLA_KIND_FP_TO_FP_FROM_SBV: case BITWUZLA_KIND_FP_TO_FP_FROM_UBV:
    case BITWUZLA_KIND_FP_TO_SBV: case BITWUZLA_KIND_FP_TO_UBV:
      return true;
    default:
      return false;
    }
  }

  void constant(Node &n) {
    n.constant = true;
    auto t = n.term;
    if (bitwuzla_term_is_bool(t))
      n.value = Value::boolean(bitwuzla_term_is_true(t), !bitwuzla_term_is_true(t));
    else if (bitwuzla_term_is_bv(t))
      n.value = Value::range(APInt(n.width, bitwuzla_term_value_get_str_fmt(t, 2), 2));
    else if (bitwuzla_term_is_fp(t) && n.sem) {
      const char *s, *e, *m;
      bitwuzla_term_value_get_fp_ieee(t, &s, &e, &m, 2);
      std::string text = std::string(s) + e + m;
      n.value = Value::point(APFloat(*n.sem, APInt(text.size(), text, 2)));
    } else
      n.value.exact = bitwuzla_term_is_rm(t);
  }

  Value top(const Node &n) const {
    if (n.isBool) return Value::boolean(true, true);
    if (n.width) return Value::range(ConstantRange::getFull(n.width));
    if (n.sem) return Value::anyFloat(*n.sem);
    return {};
  }
  void unknown(Node &n) {
    n.kids.clear();
    n.value = top(n);
    // An array, a rounding mode or an odd format has no box to halve.
    n.input = n.value.kind != Value::Other;
    n.constant = !n.input;
  }

  static std::optional<APFloat::roundingMode> rounding(const Node &n) {
    if (!bitwuzla_term_is_rm_value(n.term)) return std::nullopt;
    switch (bitwuzla_term_value_get_rm(n.term)) {
    case BITWUZLA_RM_RNE: return APFloat::rmNearestTiesToEven;
    case BITWUZLA_RM_RNA: return APFloat::rmNearestTiesToAway;
    case BITWUZLA_RM_RTN: return APFloat::rmTowardNegative;
    case BITWUZLA_RM_RTP: return APFloat::rmTowardPositive;
    case BITWUZLA_RM_RTZ: return APFloat::rmTowardZero;
    default: return std::nullopt;
    }
  }

  static Value compare(const ConstantRange &a, const ConstantRange &b, CmpInst::Predicate p) {
    return Value::boolean(!a.icmp(CmpInst::getInversePredicate(p), b), !a.icmp(p, b));
  }

  // Corner values bound a rounded operation that is monotone in each operand.
  static Value corners(ArrayRef<APFloat> c, bool nan, bool exact) {
    if (exact) return Value::point(c[0]);
    APFloat lo = c[0], hi = c[0];
    for (const auto &f : c) {
      if (f.isNaN())
        return Value::numbers(f, f, true);
      if (f < lo) lo = f;
      if (f > hi) hi = f;
    }
    return Value::numbers(lo, hi, nan);
  }

  Value arithmeticOp(BitwuzlaKind kind, const Value &a, const Value &b,
                     APFloat::roundingMode m, const fltSemantics &sem) const {
    if (!a.number || !b.number) return Value::onlyNaN(sem);
    bool exact = a.exact && b.exact, nan = a.nan || b.nan;
    auto op = [&](APFloat x, const APFloat &y) {
      switch (kind) {
      case BITWUZLA_KIND_FP_ADD: x.add(y, m); break;
      case BITWUZLA_KIND_FP_SUB: x.subtract(y, m); break;
      case BITWUZLA_KIND_FP_MUL: x.multiply(y, m); break;
      default: x.divide(y, m); break;
      }
      return x;
    };
    if (exact) return Value::point(op(*a.lo, *b.lo));
    if (kind == BITWUZLA_KIND_FP_ADD || kind == BITWUZLA_KIND_FP_SUB) {
      nan |= a.infinite() && b.infinite();
      if (kind == BITWUZLA_KIND_FP_ADD)
        return Value::numbers(op(*a.lo, *b.lo), op(*a.hi, *b.hi), nan);
      return Value::numbers(op(*a.lo, *b.hi), op(*a.hi, *b.lo), nan);
    }
    if (kind == BITWUZLA_KIND_FP_MUL)
      nan |= (a.zero() && b.infinite()) || (a.infinite() && b.zero());
    else {
      if (b.zero()) return Value::anyFloat(sem);
      nan |= a.infinite() && b.infinite();
    }
    return corners({op(*a.lo, *b.lo), op(*a.lo, *b.hi), op(*a.hi, *b.lo), op(*a.hi, *b.hi)}, nan,
                   false);
  }

  Value evaluate(const Node &n) const {
    auto kid = [&](unsigned i) -> const Value & { return values[n.kids[i]]; };
    if (n.bitsOf) { // the encoding of a number; a NaN has many
      const Value &f = kid(0);
      if (f.kind != Value::FP || f.nan || !f.number || (!f.exact && f.zero()) ||
          f.lo->isNegative() != f.hi->isNegative())
        return top(n);
      APInt a = f.lo->bitcastToAPInt(), b = f.hi->bitcastToAPInt();
      if (a.ugt(b)) std::swap(a, b);
      return Value::range(ConstantRange::getNonEmpty(a, b + 1));
    }
    if (n.sem && llvm::any_of(n.kids, [&](unsigned k) {
          return bitwuzla_term_is_fp(nodes[k].term) && values[k].kind != Value::FP;
        }))
      return top(n);
    auto pick = [&](bool t, bool f) { return Value::boolean(t, f); };
    switch (n.kind) {
    case BITWUZLA_KIND_VARIABLE: return kid(0);
    case BITWUZLA_KIND_AND: {
      bool t = true, f = false;
      for (unsigned i = 0; i < n.kids.size(); ++i) t &= kid(i).canTrue, f |= kid(i).canFalse;
      return pick(t, f);
    }
    case BITWUZLA_KIND_OR: {
      bool t = false, f = true;
      for (unsigned i = 0; i < n.kids.size(); ++i) t |= kid(i).canTrue, f &= kid(i).canFalse;
      return pick(t, f);
    }
    case BITWUZLA_KIND_NOT: return pick(kid(0).canFalse, kid(0).canTrue);
    case BITWUZLA_KIND_IMPLIES:
      if (n.kids.size() != 2) return top(n);
      return pick(kid(0).canFalse || kid(1).canTrue, kid(0).canTrue && kid(1).canFalse);
    case BITWUZLA_KIND_XOR: case BITWUZLA_KIND_IFF: case BITWUZLA_KIND_EQUAL: {
      if (n.kids.size() != 2) return top(n);
      const Value &a = kid(0), &b = kid(1);
      if (a.kind == Value::Bool) {
        bool same = (a.canTrue && b.canTrue) || (a.canFalse && b.canFalse);
        bool differ = (a.canTrue && b.canFalse) || (a.canFalse && b.canTrue);
        return n.kind == BITWUZLA_KIND_XOR ? pick(differ, same) : pick(same, differ);
      }
      if (n.kids[0] == n.kids[1]) return pick(true, false);
      if (a.kind == Value::BV) return compare(*a.bits, *b.bits, CmpInst::ICMP_EQ);
      if (a.kind == Value::FP && b.kind == Value::FP) { // the same value, not fp.eq
        if (a.exact && b.exact) {
          bool same = a.number == b.number && (!a.number || a.lo->bitwiseIsEqual(*b.lo));
          return pick(same, !same);
        }
        return pick((a.nan && b.nan) || (a.number && b.number && *a.lo <= *b.hi && *b.lo <= *a.hi),
                    true);
      }
      return top(n);
    }
    case BITWUZLA_KIND_ITE:
      if (!kid(0).canFalse) return kid(1);
      if (!kid(0).canTrue) return kid(2);
      return kid(1).kind == Value::Other ? Value{} : hull(kid(1), kid(2));
    default: break;
    }
    if (n.kind >= BITWUZLA_KIND_BV_ADD && n.kind <= BITWUZLA_KIND_BV_ZERO_EXTEND)
      return evaluateBits(n);
    return evaluateFloat(n);
  }

  ConstantRange concat(const Node &n) const {
    ConstantRange v = *values[n.kids[0]].bits;
    for (unsigned k : ArrayRef(n.kids).drop_front()) {
      const auto &part = *values[k].bits;
      unsigned low = part.getBitWidth(), w = v.getBitWidth() + low;
      v = v.zeroExtend(w).shl(APInt(w, low)).add(part.zeroExtend(w));
    }
    return v;
  }

  Value evaluateBits(const Node &n) const {
    auto r = [&](unsigned i) -> const ConstantRange & { return *values[n.kids[i]].bits; };
    auto fold = [&](auto f) {
      ConstantRange v = r(0);
      for (unsigned i = 1; i < n.kids.size(); ++i) v = f(v, r(i));
      return Value::range(v);
    };
    auto shift = [&](const ConstantRange &by) { return by.getUnsignedMax().ult(n.width); };
    switch (n.kind) {
    case BITWUZLA_KIND_BV_ADD: return fold([](auto &a, auto &b) { return a.add(b); });
    case BITWUZLA_KIND_BV_MUL: return fold([](auto &a, auto &b) { return a.multiply(b); });
    case BITWUZLA_KIND_BV_AND: return fold([](auto &a, auto &b) { return a.binaryAnd(b); });
    case BITWUZLA_KIND_BV_OR: return fold([](auto &a, auto &b) { return a.binaryOr(b); });
    case BITWUZLA_KIND_BV_XOR: return fold([](auto &a, auto &b) { return a.binaryXor(b); });
    case BITWUZLA_KIND_BV_SUB: return Value::range(r(0).sub(r(1)));
    case BITWUZLA_KIND_BV_NOT: return Value::range(r(0).binaryNot());
    case BITWUZLA_KIND_BV_NEG: return Value::range(ConstantRange(APInt::getZero(n.width)).sub(r(0)));
    // LLVM leaves a shift by the width or more, and a division by zero,
    // undefined. The solver's terms are total, so those keep every value.
    case BITWUZLA_KIND_BV_SHL: return shift(r(1)) ? Value::range(r(0).shl(r(1))) : top(n);
    case BITWUZLA_KIND_BV_SHR: return shift(r(1)) ? Value::range(r(0).lshr(r(1))) : top(n);
    case BITWUZLA_KIND_BV_ASHR: return shift(r(1)) ? Value::range(r(0).ashr(r(1))) : top(n);
    case BITWUZLA_KIND_BV_UDIV:
      return r(1).contains(APInt::getZero(n.width)) ? top(n) : Value::range(r(0).udiv(r(1)));
    case BITWUZLA_KIND_BV_UREM:
      return r(1).contains(APInt::getZero(n.width)) ? top(n) : Value::range(r(0).urem(r(1)));
    case BITWUZLA_KIND_BV_CONCAT: return Value::range(concat(n));
    case BITWUZLA_KIND_BV_REDAND: case BITWUZLA_KIND_BV_REDOR: {
      // One bit: whether every bit is set, or whether any is.
      bool all = n.kind == BITWUZLA_KIND_BV_REDAND;
      unsigned w = r(0).getBitWidth();
      APInt odd = all ? APInt::getAllOnes(w) : APInt::getZero(w);
      if (!r(0).contains(odd)) return Value::range(ConstantRange(APInt(1, !all)));
      return r(0).isSingleElement() ? Value::range(ConstantRange(APInt(1, all))) : top(n);
    }
    case BITWUZLA_KIND_BV_EXTRACT: {
      unsigned w = r(0).getBitWidth();
      return Value::range(r(0).lshr(APInt(w, n.y)).truncate(n.width));
    }
    case BITWUZLA_KIND_BV_ZERO_EXTEND: return n.x ? Value::range(r(0).zeroExtend(n.width)) : Value::range(r(0));
    case BITWUZLA_KIND_BV_SIGN_EXTEND: return n.x ? Value::range(r(0).signExtend(n.width)) : Value::range(r(0));
    case BITWUZLA_KIND_BV_ULT: return compare(r(0), r(1), CmpInst::ICMP_ULT);
    case BITWUZLA_KIND_BV_ULE: return compare(r(0), r(1), CmpInst::ICMP_ULE);
    case BITWUZLA_KIND_BV_UGT: return compare(r(0), r(1), CmpInst::ICMP_UGT);
    case BITWUZLA_KIND_BV_UGE: return compare(r(0), r(1), CmpInst::ICMP_UGE);
    case BITWUZLA_KIND_BV_SLT: return compare(r(0), r(1), CmpInst::ICMP_SLT);
    case BITWUZLA_KIND_BV_SLE: return compare(r(0), r(1), CmpInst::ICMP_SLE);
    case BITWUZLA_KIND_BV_SGT: return compare(r(0), r(1), CmpInst::ICMP_SGT);
    case BITWUZLA_KIND_BV_SGE: return compare(r(0), r(1), CmpInst::ICMP_SGE);
    default: return top(n);
    }
  }

  Value evaluateFloat(const Node &n) const {
    auto kid = [&](unsigned i) -> const Value & { return values[n.kids[i]]; };
    auto known = [&] { return n.sem ? rounding(nodes[n.kids[0]]) : std::nullopt; };
    // Monotone in its one operand, NaN for NaN.
    auto monotone = [&](const Value &a, auto f) {
      if (!a.number) return Value::onlyNaN(*n.sem);
      if (a.exact) return Value::point(f(*a.lo));
      return Value::numbers(f(*a.lo), f(*a.hi), a.nan);
    };
    switch (n.kind) {
    case BITWUZLA_KIND_FP_NEG: {
      const Value &a = kid(0);
      if (!a.number) return a;
      Value v = Value::numbers(-*a.hi, -*a.lo, a.nan);
      v.exact = a.exact;
      return v;
    }
    case BITWUZLA_KIND_FP_ABS: {
      const Value &a = kid(0);
      if (!a.number) return a;
      APFloat x = abs(*a.lo), y = abs(*a.hi);
      Value v = Value::numbers(a.zero() ? APFloat::getZero(*n.sem) : x < y ? x : y,
                               x < y ? y : x, a.nan);
      v.exact = a.exact;
      return v;
    }
    case BITWUZLA_KIND_FP_ADD: case BITWUZLA_KIND_FP_SUB:
    case BITWUZLA_KIND_FP_MUL: case BITWUZLA_KIND_FP_DIV: {
      auto m = known();
      return m ? arithmeticOp(n.kind, kid(1), kid(2), *m, *n.sem) : top(n);
    }
    case BITWUZLA_KIND_FP_FMA: {
      auto m = known();
      const Value &a = kid(1), &b = kid(2), &c = kid(3);
      if (!m) return top(n);
      if (!a.number || !b.number || !c.number) return Value::onlyNaN(*n.sem);
      auto fma = [&](APFloat x, const APFloat &y, const APFloat &z) {
        x.fusedMultiplyAdd(y, z, *m);
        return x;
      };
      if (a.exact && b.exact && c.exact) return Value::point(fma(*a.lo, *b.lo, *c.lo));
      if (a.infinite() || b.infinite() || c.infinite()) return top(n);
      SmallVector<APFloat, 8> r;
      for (auto *x : {&*a.lo, &*a.hi})
        for (auto *y : {&*b.lo, &*b.hi})
          for (auto *z : {&*c.lo, &*c.hi}) r.push_back(fma(*x, *y, *z));
      return corners(r, a.nan || b.nan || c.nan, false);
    }
    case BITWUZLA_KIND_FP_SQRT: {
      // The host's root is correctly rounded in binary64, and rounding it
      // again to binary32 gives the correctly rounded binary32 root.
      auto m = known();
      const Value &a = kid(1);
      bool single = n.sem == &APFloat::IEEEsingle();
      if (!m || *m != APFloat::rmNearestTiesToEven ||
          (!single && n.sem != &APFloat::IEEEdouble()))
        return top(n);
      auto zero = APFloat::getZero(*n.sem);
      if (!a.number || *a.hi < zero) return Value::onlyNaN(*n.sem);
      auto root = [&](const APFloat &f) {
        return single ? APFloat(float(std::sqrt(double(f.convertToFloat()))))
                      : APFloat(std::sqrt(f.convertToDouble()));
      };
      if (a.exact) return Value::point(root(*a.lo));
      return Value::numbers(*a.lo < zero ? zero : root(*a.lo), root(*a.hi), a.nan || *a.lo < zero);
    }
    case BITWUZLA_KIND_FP_RTI: {
      auto m = known();
      return m ? monotone(kid(1), [&](APFloat f) { f.roundToIntegral(*m); return f; }) : top(n);
    }
    case BITWUZLA_KIND_FP_TO_FP_FROM_FP: {
      auto m = known();
      return m ? monotone(kid(1), [&](APFloat f) {
        bool loses;
        f.convert(*n.sem, *m, &loses);
        return f;
      }) : top(n);
    }
    case BITWUZLA_KIND_FP_FP: // sign, exponent and significand
    case BITWUZLA_KIND_FP_TO_FP_FROM_BV: {
      if (!n.sem) return top(n);
      ConstantRange b = concat(n);
      APInt lo = b.getUnsignedMin(), hi = b.getUnsignedMax();
      APFloat x(*n.sem, lo), y(*n.sem, hi);
      if (lo == hi) return Value::point(x);
      // Encodings of one sign are ordered as the numbers are, then NaN.
      if (lo.isNegative() != hi.isNegative() || x.isNaN() || y.isNaN()) return top(n);
      return lo.isNegative() ? Value::numbers(y, x, false) : Value::numbers(x, y, false);
    }
    case BITWUZLA_KIND_FP_TO_FP_FROM_SBV: case BITWUZLA_KIND_FP_TO_FP_FROM_UBV: {
      auto m = known();
      if (!m) return top(n);
      bool sign = n.kind == BITWUZLA_KIND_FP_TO_FP_FROM_SBV;
      const auto &b = *kid(1).bits;
      auto convert = [&](const APInt &i) {
        APFloat f(*n.sem);
        f.convertFromAPInt(i, sign, *m);
        return f;
      };
      if (b.isSingleElement()) return Value::point(convert(*b.getSingleElement()));
      return Value::numbers(convert(sign ? b.getSignedMin() : b.getUnsignedMin()),
                            convert(sign ? b.getSignedMax() : b.getUnsignedMax()), false);
    }
    case BITWUZLA_KIND_FP_TO_SBV: case BITWUZLA_KIND_FP_TO_UBV: {
      auto m = rounding(nodes[n.kids[0]]);
      const Value &a = kid(1);
      if (!m || a.kind != Value::FP || !a.number || a.nan) return top(n);
      bool isExact, sign = n.kind == BITWUZLA_KIND_FP_TO_SBV;
      APSInt lo(n.width, !sign), hi(n.width, !sign);
      if ((a.lo->convertToInteger(lo, *m, &isExact) & APFloat::opInvalidOp) ||
          (a.hi->convertToInteger(hi, *m, &isExact) & APFloat::opInvalidOp))
        return top(n);
      return Value::range(ConstantRange::getNonEmpty(lo, APInt(hi) + 1));
    }
    default: break;
    }
    // Predicates.
    const Value &a = kid(0);
    if (a.kind != Value::FP) return top(n);
    if (n.kids.size() == 2) {
      const Value &b = kid(1);
      if (b.kind != Value::FP) return top(n);
      bool nan = a.nan || b.nan;
      if (!a.number || !b.number) return Value::boolean(false, true);
      if (loose && a.exact && b.exact && *a.lo == *b.lo) return Value::boolean(true, true);
      auto less = [&](const Value &x, const Value &y) {
        return Value::boolean(*x.lo < *y.hi, nan || *x.hi >= *y.lo);
      };
      auto atMost = [&](const Value &x, const Value &y) {
        return Value::boolean(*x.lo <= *y.hi, nan || *x.hi > *y.lo);
      };
      switch (n.kind) {
      case BITWUZLA_KIND_FP_LT: return less(a, b);
      case BITWUZLA_KIND_FP_GT: return less(b, a);
      case BITWUZLA_KIND_FP_LEQ: return atMost(a, b);
      case BITWUZLA_KIND_FP_GEQ: return atMost(b, a);
      case BITWUZLA_KIND_FP_EQUAL:
        return Value::boolean(*a.lo <= *b.hi && *b.lo <= *a.hi,
                              nan || !(*a.lo == *a.hi && *b.lo == *b.hi && *a.lo == *b.lo));
      default: return top(n);
      }
    }
    const auto &sem = a.lo->getSemantics();
    auto test = [&](auto p) { return p(*a.lo) ? Value::boolean(true, false) : Value::boolean(false, true); };
    switch (n.kind) {
    case BITWUZLA_KIND_FP_IS_NAN: return Value::boolean(a.nan, a.number);
    case BITWUZLA_KIND_FP_IS_INF:
      return Value::boolean(a.infinite(), a.nan || !(a.number && a.lo->isInfinity() && *a.lo == *a.hi));
    case BITWUZLA_KIND_FP_IS_ZERO:
      return Value::boolean(a.zero(), a.nan || !(a.number && a.lo->isZero() && a.hi->isZero()));
    default: break;
    }
    if (!a.number) return Value::boolean(false, true);
    if (a.exact) switch (n.kind) {
      case BITWUZLA_KIND_FP_IS_NORMAL: return test([](const APFloat &f) { return f.isNormal(); });
      case BITWUZLA_KIND_FP_IS_SUBNORMAL: return test([](const APFloat &f) { return f.isDenormal(); });
      case BITWUZLA_KIND_FP_IS_NEG: return test([](const APFloat &f) { return f.isNegative(); });
      case BITWUZLA_KIND_FP_IS_POS: return test([](const APFloat &f) { return !f.isNegative(); });
      default: return top(n);
      }
    auto zero = APFloat::getZero(sem);
    if (n.kind == BITWUZLA_KIND_FP_IS_NEG) return Value::boolean(*a.lo <= zero, a.nan || *a.hi >= zero);
    if (n.kind == BITWUZLA_KIND_FP_IS_POS) return Value::boolean(*a.hi >= zero, a.nan || *a.lo <= zero);
    return top(n);
  }

  // The changing nodes below a root, operands first, and its inputs.
  void cone(ArrayRef<unsigned> from, std::vector<unsigned> &inner,
            std::vector<unsigned> &leaves) const {
    std::vector<unsigned> work(from.begin(), from.end());
    DenseSet<unsigned> seen;
    while (!work.empty()) {
      unsigned i = work.back();
      work.pop_back();
      if (nodes[i].constant || !seen.insert(i).second) continue;
      (nodes[i].input ? leaves : inner).push_back(i);
      work.insert(work.end(), nodes[i].kids.begin(), nodes[i].kids.end());
    }
    llvm::sort(inner);
    llvm::sort(leaves);
  }

  // Values of the nodes added since the last call that no box changes.
  void settle() {
    for (size_t i = values.size(); i < nodes.size(); ++i) {
      auto &n = nodes[i];
      if (!n.constant && !n.input &&
          llvm::all_of(n.kids, [&](unsigned k) { return nodes[k].constant; })) {
        n.value = evaluate(n);
        n.constant = true;
      }
      values.push_back(n.value);
    }
  }

  // Shrinks a box to what the roots require of its inputs, given the values
  // just computed for it. Only inputs compared directly, or after an exact
  // widening, are shrunk. False if nothing changed; an empty box stays as it
  // is, for its halves to be refuted.
  bool shrink(MutableArrayRef<Value> box) const {
    bool changed = false;
    // Keeps the numbers of input k in [lo, hi]; not a NaN if number is set.
    auto keep = [&](unsigned k, const APFloat *lo, const APFloat *hi, bool number) {
      auto it = llvm::lower_bound(inputs, k);
      if (it == inputs.end() || *it != k) return;
      Value &v = box[it - inputs.begin()];
      if (v.kind != Value::FP || v.exact || !v.number) return;
      APFloat a = *v.lo, b = *v.hi;
      if (lo && *lo > a) a = *lo;
      if (hi && *hi < b) b = *hi;
      bool nan = v.nan && !number;
      if (a > b || (a == *v.lo && b == *v.hi && nan == v.nan)) return;
      v = Value::numbers(a, b, nan);
      v.exact = !nan && a == b && !a.isZero();
      changed = true;
    };
    // Node k compares with a bound on the given side.
    auto bound = [&](unsigned k, const APFloat &c, bool below, bool strict, bool number) {
      if (c.isNaN()) return;
      const Node *n = &nodes[k];
      APFloat b = c;
      if (n->kind == BITWUZLA_KIND_VARIABLE && !n->input) k = n->kids[0], n = &nodes[k];
      if (n->kind == BITWUZLA_KIND_FP_TO_FP_FROM_FP && !n->input && n->sem) {
        k = n->kids[1];
        const auto *from = nodes[k].sem;
        if (!from || !APFloat::isRepresentableBy(*from, *n->sem)) return;
        // The nearest value of the narrow format on the inner side.
        bool loses;
        b.convert(*from, below ? APFloat::rmTowardNegative : APFloat::rmTowardPositive, &loses);
        strict &= !loses;
      }
      if (strict && !b.isInfinity()) b.next(below);
      keep(k, below ? nullptr : &b, below ? &b : nullptr, number);
    };
    SmallVector<std::pair<unsigned, bool>> work;
    for (unsigned r : roots) work.push_back({r, true});
    DenseSet<std::pair<unsigned, unsigned>> seen;
    while (!work.empty()) {
      auto [i, want] = work.pop_back_val();
      const Node &n = nodes[i];
      if (n.constant || n.input || !seen.insert({i, want}).second) continue;
      switch (n.kind) {
      case BITWUZLA_KIND_VARIABLE: work.push_back({n.kids[0], want}); break;
      case BITWUZLA_KIND_NOT: work.push_back({n.kids[0], !want}); break;
      case BITWUZLA_KIND_AND: case BITWUZLA_KIND_OR: {
        bool all = want == (n.kind == BITWUZLA_KIND_AND);
        SmallVector<unsigned> able; // operands that can still have the wanted value
        for (unsigned k : n.kids)
          if (all || (want ? values[k].canTrue : values[k].canFalse)) able.push_back(k);
        if (all || able.size() == 1)
          for (unsigned k : able) work.push_back({k, want});
        break;
      }
      case BITWUZLA_KIND_FP_IS_NAN:
        if (!want) keep(n.kids[0], nullptr, nullptr, true);
        break;
      case BITWUZLA_KIND_FP_LT: case BITWUZLA_KIND_FP_LEQ:
      case BITWUZLA_KIND_FP_GT: case BITWUZLA_KIND_FP_GEQ: {
        if (n.kids.size() != 2) break;
        unsigned a = n.kids[0], b = n.kids[1]; // a < b or a <= b
        if (n.kind == BITWUZLA_KIND_FP_GT || n.kind == BITWUZLA_KIND_FP_GEQ) std::swap(a, b);
        bool strict = n.kind == BITWUZLA_KIND_FP_LT || n.kind == BITWUZLA_KIND_FP_GT;
        if (!want) { // b < a or b <= a, unless one is a NaN
          std::swap(a, b);
          strict = !strict;
        }
        const Value &x = values[a], &y = values[b];
        if (x.kind != Value::FP || y.kind != Value::FP || !x.number || !y.number) break;
        if (want || !y.nan) bound(a, *y.hi, true, strict, want);
        if (want || !x.nan) bound(b, *x.lo, false, strict, want);
        break;
      }
      default: break;
      }
    }
    return changed;
  }

  // The inputs that can still change an open root in the box just evaluated,
  // widest first. The arm not taken cannot.
  SmallVector<size_t> openInputs(ArrayRef<Value> box, SmallVectorImpl<unsigned> &integer) {
    matters.resize(nodes.size());
    for (const auto *part : {&live, &inputs})
      for (unsigned i : *part) matters[i] = false;
    auto mark = [&](unsigned k) { matters[k] |= !nodes[k].constant && !values[k].single(); };
    for (unsigned r : roots) mark(r);
    for (unsigned i : reverse(live)) {
      if (!matters[i]) continue;
      const auto &kids = nodes[i].kids;
      // Exponents measure the range of a float, including direct views of
      // its bits. Record the uncertain operands outside that measure.
      if (values[i].kind == Value::Bool)
        for (unsigned k : kids)
          if (nodes[k].width && !nodes[k].bitsOf && !values[k].single())
            integer.push_back(k);
      if (nodes[i].kind == BITWUZLA_KIND_ITE && values[kids[0]].single())
        mark(kids[values[kids[0]].canTrue ? 1 : 2]);
      else
        for (unsigned k : kids) mark(k);
    }
    SmallVector<size_t> found;
    for (size_t i = 0; i < inputs.size(); ++i)
      if (matters[inputs[i]]) found.push_back(i);
    llvm::stable_sort(found, [&](size_t a, size_t b) { return size(box[a]) > size(box[b]); });
    return found;
  }

  // Says that each input has the value it had at the point just evaluated.
  void assertPoint(Bitwuzla *solver) const {
    auto *tm = bitwuzla_get_term_mgr(solver);
    for (unsigned i : inputs) {
      const Value &v = values[i];
      auto t = nodes[i].term, value = t;
      auto sort = bitwuzla_term_get_sort(t);
      auto word = [&](const APInt &b) {
        return bitwuzla_mk_bv_value(tm, bitwuzla_mk_bv_sort(tm, b.getBitWidth()),
                                    toString(b, 2, false).c_str(), 2);
      };
      if (v.kind == Value::Bool)
        value = v.canTrue ? bitwuzla_mk_true(tm) : bitwuzla_mk_false(tm);
      else if (v.kind == Value::BV)
        value = word(*v.bits->getSingleElement());
      else if (!v.number)
        value = bitwuzla_mk_fp_nan(tm, sort);
      else
        value = bitwuzla_mk_term1_indexed2(tm, BITWUZLA_KIND_FP_TO_FP_FROM_BV,
                                           word(v.lo->bitcastToAPInt()),
                                           bitwuzla_sort_fp_get_exp_size(sort),
                                           bitwuzla_sort_fp_get_sig_size(sort));
      bitwuzla_assert(solver, bitwuzla_mk_term2(tm, BITWUZLA_KIND_EQUAL, t, value));
    }
  }

  // Adds what a value leaves open, or takes it back.
  void count(const Value &v, bool add) {
    size_t n = v.kind == Value::Bool && !v.single();
    unsettled.first += add ? n : -n;
    if (v.kind != Value::FP || !v.number || v.exact) return;
    unsigned fraction = APFloat::semanticsPrecision(v.lo->getSemantics()) - 1;
    n = v.nan + (ordinal(*v.hi).ashr(fraction) - ordinal(*v.lo).ashr(fraction)).getZExtValue();
    unsettled.second += add ? n : -n;
  }

  // Takes the part of the formula that a query over the roots needs.
  void select() {
    live.clear();
    inputs.clear();
    cone(roots, live, inputs);
    current = false;
    floating = false;
    for (const auto *part : {&live, &inputs})
      for (unsigned i : *part) floating |= bitwuzla_term_is_fp(nodes[i].term);
  }

  // Whether the roots can all hold in the box; certain when they must. The
  // values stay those of the last box, so only what depends on an input that
  // differs from it is evaluated again. After select() everything is.
  bool possible(ArrayRef<Value> box, bool &certain) {
    changed.resize(nodes.size());
    if (!current) unsettled = {0, 0};
    auto set = [&](unsigned i, Value v) {
      changed[i] = !current || !(v == values[i]);
      if (!changed[i]) return;
      if (current) count(values[i], false);
      count(v, true);
      values[i] = std::move(v);
    };
    for (size_t i = 0; i < inputs.size(); ++i)
      set(inputs[i], box[i]);
    auto compares = [](BitwuzlaKind k) {
      return k == BITWUZLA_KIND_FP_LT || k == BITWUZLA_KIND_FP_LEQ || k == BITWUZLA_KIND_FP_GT ||
             k == BITWUZLA_KIND_FP_GEQ || k == BITWUZLA_KIND_FP_EQUAL;
    };
    for (unsigned i : live)
      if (!current || (loose != wasLoose && compares(nodes[i].kind)) ||
          llvm::any_of(nodes[i].kids, [&](unsigned k) { return changed[k]; }))
        set(i, evaluate(nodes[i]));
      else
        changed[i] = false;
    current = true;
    wasLoose = loose;
    certain = true;
    for (unsigned r : roots) {
      if (!values[r].canTrue) return false;
      certain &= !values[r].canFalse;
    }
    return true;
  }

  // Whether the roots fail at a point only because two numbers compared there
  // are equal, as y > 1 does where y is 1.
  bool touches(ArrayRef<Value> point) {
    bool certain;
    loose = true;
    bool result = possible(point, certain);
    loose = false;
    return result;
  }
};

} // namespace

// Refutes the formula's roots, or stops at a point where they all hold or at
// a box where no halving makes progress. A halving that refutes a half always
// does. One that leaves two boxes does if together they leave less open than
// the whole, so there are at most as many of those as conditions and exponents
// open at first. When branching, it is enough that each half leaves less open.
// The number of boxes can then be exponential in that count. Around a point
// that fails only by a tie, no range has room to spare, and boxes would shrink
// almost to single values, so branching stops there.
// A query without floating-point values is only evaluated, never split: the
// solver decides it well, and it can have thousands of inputs.
static BoxResult::Kind refute(Formula &f, bool branch, BoxResult &out) {
  out.inputs = std::max<unsigned>(out.inputs, f.inputs.size());
  out.nodes += f.live.size();
  SmallVector<Value> start;
  for (unsigned i : f.inputs)
    start.push_back(f.nodes[i].value);
  // Leaves the values of the shrunk box in place. False: refuted.
  auto visit = [&](SmallVector<Value> &box) {
    bool certain;
    ++out.boxes;
    return f.possible(box, certain) && (!f.shrink(box) || f.possible(box, certain));
  };
  struct Open {
    SmallVector<Value> box;
    std::pair<size_t, size_t> unsettled;
  };
  if (!visit(start))
    return BoxResult::Refuted;
  // Midpoints can miss a feasible assignment on the boundary until
  // almost every representable value has been separated. Interleave one
  // corner of the original box with each branching split. Never run a
  // separate exponential search, and never use corners to refute a box.
  struct Axis {
    size_t input;
    APFloat lo, hi;
  };
  SmallVector<Value> corner;
  SmallVector<Axis> axes;
  if (branch && f.floating)
    for (const Value &v : start) {
      if (v.kind == Value::FP && v.number && !v.lo->bitwiseIsEqual(*v.hi)) {
        axes.push_back({corner.size(), *v.lo, *v.hi});
        corner.push_back(Value::point(*v.lo));
      } else
        corner.push_back(middle(v));
    }
  auto advance = [&] {
    // Binary increment, with one digit per varying floating input.
    for (const auto &[i, lo, hi] : axes) {
      if (corner[i].lo->bitwiseIsEqual(lo)) {
        corner[i] = Value::point(hi);
        return;
      }
      corner[i] = Value::point(lo);
    }
    axes.clear();
  };
  std::vector<Open> open;
  open.push_back({std::move(start), f.unsettled});
  while (!open.empty()) {
    auto here = std::move(open.back());
    open.pop_back();
    bool certain;
    f.possible(here.box, certain);
    SmallVector<unsigned> integer;
    auto order = f.openInputs(here.box, integer);
    auto point = here.box;
    for (auto &v : point)
      v = middle(v);
    bool holds = f.possible(point, certain);
    if (holds || order.empty() || !f.floating)
      return holds && certain ? BoxResult::Reached : BoxResult::Open;
    if (branch && f.touches(point))
      return BoxResult::Open;
    // Splitting an independent floating input shrinks both halves of
    // its range. Check whether that range contributes to every remaining
    // numerical decision, without going through an integer predicate.
    bool preparedIndep = false;
    bool hasNumerical = false;
    SmallVector<char> reachesInt, depends;
    auto independent = [&](size_t at) {
      if (integer.empty()) return true;
      if (here.box[at].kind != Value::FP) return false;
      if (!preparedIndep) {
        preparedIndep = true;
        reachesInt.assign(f.nodes.size(), false);
        for (unsigned k : integer)
          reachesInt[k] = true;
        for (unsigned i : llvm::reverse(f.live)) {
          if (!f.matters[i]) continue;
          const auto &n = f.nodes[i];
          if (n.isBool) {
            if (!hasNumerical &&
                llvm::any_of(n.kids, [&](unsigned k) { return f.nodes[k].sem && f.matters[k]; }))
              hasNumerical = true;
            continue;
          }
          if (reachesInt[i])
            for (unsigned k : n.kids)
              reachesInt[k] = true;
        }
      }
      if (!hasNumerical || reachesInt[f.inputs[at]])
        return false;
      depends.assign(f.nodes.size(), false);
      depends[f.inputs[at]] = true;
      for (unsigned i : f.live) {
        if (!f.matters[i]) continue;
        const auto &n = f.nodes[i];
        bool affected = llvm::any_of(n.kids, [&](unsigned k) { return depends[k]; });
        if (n.isBool) {
          if (llvm::any_of(n.kids, [&](unsigned k) { return f.nodes[k].sem && f.matters[k]; })) {
            if (!affected) return false;
          }
        } else
          depends[i] = affected;
      }
      return true;
    };
    enum { None, Exponents, Conditions } best = None;
    SmallVector<Open> next;
    for (size_t at : order) {
      auto [low, high] = halves(here.box[at]);
      SmallVector<Open> left;
      size_t total = 0;
      auto gain = Conditions;
      for (auto *half : {&high, &low}) {
        auto box = here.box;
        box[at] = std::move(*half);
        if (!visit(box)) continue;
        left.push_back({std::move(box), f.unsettled});
        const auto &now = left.back().unsettled;
        total += now.first + now.second;
        gain = std::min(gain, now.first < here.unsettled.first ? Conditions
                              : now < here.unsettled ? Exponents : None);
      }
      if (left.size() < 2)
        gain = Conditions;
      else if (!branch || (gain > best && !independent(at)))
        gain = total < here.unsettled.first + here.unsettled.second ? Conditions : None;
      if (gain > best) {
        best = gain;
        next = std::move(left);
      }
      if (best == Conditions) break;
    }
    if (best == None)
      return BoxResult::Open;
    if (next.size() == 2 && !axes.empty()) {
      if (f.possible(corner, certain) && certain)
        return BoxResult::Reached;
      advance();
    }
    // Every box has to be refuted, so try first the one more likely to fail.
    llvm::stable_sort(next, [](const Open &a, const Open &b) { return a.unsettled < b.unsettled; });
    for (auto &o : next) open.push_back(std::move(o));
  }
  return BoxResult::Refuted;
}

BoxResult refuteByBoxes(camada::SMTSolver &s, ArrayRef<camada::SMTExprRef> given, bool branch,
                        function_ref<std::optional<bool>(size_t)> confirm) {
  BoxResult out;
  if (given.empty()) {
    out.kind = BoxResult::Refuted;
    return out;
  }
  if (given[0]->getBackendKind() != camada::SMTBackendKind::Bitwuzla)
    return out;
  // The instance is replaced when the solver is renewed, so ask for it now.
  struct Access : camada::BitwuzlaSolver {
    using BitwuzlaSolver::context;
  };
  auto *instance = (static_cast<camada::BitwuzlaSolver &>(s).*(&Access::context))();
  size_t count = 0;
  // An assumption stays asserted until the solver's next change of scope.
  // It is no fact, so leave its scope before reading the assertions.
  s.push();
  auto restore = scope_exit([&] { s.pop(); });
  auto *asserted = bitwuzla_get_assertions(instance, &count);
  const std::vector<BitwuzlaTerm> assertions(asserted, asserted + count);
  Formula f;
  SmallVector<BitwuzlaTerm> facts;
  for (auto t : assertions)
    f.collect(t, facts);
  // Alternatives need not share inputs, so refute each on its own.
  SmallVector<std::pair<size_t, unsigned>> claims;
  DenseSet<BitwuzlaTerm> seen;
  for (size_t i = 0; i < given.size(); ++i) {
    SmallVector<BitwuzlaTerm> work{camada::toSolverExpr<camada::BitwExpr>(*given[i]).Expr};
    while (!work.empty()) {
      auto t = work.pop_back_val();
      if (!seen.insert(t).second)
        continue;
      if (bitwuzla_term_get_kind(t) == BITWUZLA_KIND_OR)
        work.append(Formula::children(t));
      else
        claims.push_back({i, f.add(t)});
    }
  }
  struct Fact {
    unsigned root;
    std::vector<unsigned> inputs;
  };
  std::vector<Fact> known;
  for (auto t : facts)
    known.push_back({f.add(t), {}});
  f.settle();
  for (auto &fact : known) {
    std::vector<unsigned> inner;
    f.cone(fact.root, inner, fact.inputs);
  }
  out.kind = BoxResult::Refuted;
  for (auto [claim, c] : claims) {
    out.claim = claim;
    f.roots.assign(1, c);
    f.select();
    // A fact takes part only when it brings no input of its own.
    std::vector<unsigned> others;
    for (const auto &fact : known) {
      if (fact.inputs.empty())
        continue;
      bool anyShared = false, allShared = true;
      for (unsigned i : fact.inputs) {
        if (std::binary_search(f.inputs.begin(), f.inputs.end(), i))
          anyShared = true;
        else
          allShared = false;
      }
      if (!anyShared)
        continue;
      if (allShared)
        f.roots.push_back(fact.root);
      else
        others.push_back(fact.root);
    }
    if (f.roots.size() > 1)
      f.select();
    out.kind = refute(f, branch, out);
    if (out.kind == BoxResult::Refuted)
      continue;
    bool unknown = llvm::any_of(f.inputs, [&](unsigned i) {
      return f.nodes[i].kind != BITWUZLA_KIND_CONSTANT;
    });
    std::optional<bool> confirmed;
    if (out.kind == BoxResult::Reached && confirm) {
      f.assertPoint(instance); // in the scope opened above
      confirmed = confirm(claim);
      if (confirmed == false)
        out.kind = BoxResult::Open;
    }
    if (out.kind == BoxResult::Reached && !confirmed && (unknown || !others.empty())) {
      // Facts left out, or the operation an input stands for, may exclude the
      // point. The solver decides that. The values given fold the arithmetic,
      // but only in a solver that has not taken in the assertions yet.
      auto *options = bitwuzla_options_new();
      auto *fresh = bitwuzla_new(bitwuzla_get_term_mgr(instance), options);
      f.assertPoint(fresh);
      others.push_back(c);
      for (unsigned i : others)
        bitwuzla_assert(fresh, f.nodes[i].term);
      if (unknown)
        for (auto t : assertions)
          bitwuzla_assert(fresh, t);
      std::vector<unsigned> inner, leaves;
      f.cone(others, inner, leaves);
      for (unsigned i : inner)
        if (auto it = f.source.find(f.nodes[i].term); it != f.source.end())
          bitwuzla_assert(fresh, it->second);
      if (bitwuzla_check_sat(fresh) != BITWUZLA_SAT)
        out.kind = BoxResult::Open;
      bitwuzla_delete(fresh);
      bitwuzla_options_delete(options);
    }
    break;
  }
  if (out.kind == BoxResult::Refuted)
    out.claim = given.size();
  return out;
}
#else
BoxResult refuteByBoxes(camada::SMTSolver &, ArrayRef<camada::SMTExprRef>, bool,
                        function_ref<std::optional<bool>(size_t)>) {
  return {};
}
#endif

} // namespace vereda::solver
