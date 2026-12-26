#include "analysis/octagons.h"
#include "analysis/call_slice.h"
#include "analysis/intervals.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <functional>
#include <numeric>

using namespace llvm;

namespace vereda::analysis {
namespace {

// A projection denotes R intersected with x == residue (mod stride), in
// unsigned representatives. Zero stride denotes a singleton. We retain odd
// factors only if the quotient by 2^width is known for the whole operation.
// 128 bits suffice for the full product of two unsigned 64-bit values.
using Wide = unsigned __int128;
using V = const Value *;
unsigned bits(V v) {
  Type *t = v->getType();
  if (auto *f = dyn_cast<Function>(v))
    t = f->getReturnType();
  if (auto *g = dyn_cast<GlobalVariable>(v))
    t = g->getValueType();
  if (auto *a = dyn_cast<AllocaInst>(v))
    t = a->getAllocatedType();
  return t->isIntegerTy() ? t->getIntegerBitWidth() : 0;
}

bool supported(V v) { return bits(v) && bits(v) <= 64; }

struct Fact {
  ConstantRange range;
  uint64_t stride = 1, residue = 0;

  explicit Fact(ConstantRange r, uint64_t m = 1, uint64_t a = 0)
      : range(r), stride(m), residue(m ? a % m : a) {
    if (range.isEmptySet())
      range = ConstantRange::getFull(r.getBitWidth());
    if (!m)
      range = ConstantRange(APInt(width(), a));
    if (m > 1 && !range.isWrappedSet()) {
      // Round both endpoints inward. A wrapped arc can have a different
      // phase on each side of zero. Do not bridge the gap.
      Wide lo = min(), hi = max();
      lo += (residue + Wide(m) - lo % m) % m;
      if (lo <= hi) {
        hi -= (hi - lo) % m;
        range = ConstantRange::getNonEmpty(APInt(width(), lo),
                                           APInt(width(), hi) + 1);
      }
    }
    if (auto *c = range.getSingleElement()) {
      stride = 0;
      residue = c->getZExtValue();
    }
  }

  static Fact top(unsigned w) { return Fact(ConstantRange::getFull(w)); }
  unsigned width() const { return range.getBitWidth(); }
  Wide modulus() const { return Wide(1) << width(); }
  uint64_t min() const { return range.getUnsignedMin().getZExtValue(); }
  uint64_t max() const { return range.getUnsignedMax().getZExtValue(); }
  bool operator==(const Fact &) const = default;

  Fact join(const Fact &b) const {
    uint64_t d = std::max(residue, b.residue) - std::min(residue, b.residue);
    return Fact(range.unionWith(b.range),
                std::gcd(std::gcd(stride, b.stride), d), residue);
  }

  // Meet is used for narrowing and for reducing a projection by other
  // projections. Either congruence is sound, prefer a multiple.
  Fact meet(const Fact &b) const {
    auto &s = stride && b.stride % stride == 0 ? b : *this;
    return Fact(range.intersectWith(b.range), s.stride, s.residue);
  }

  // Compute a quotient-adjusted congruence. Adding a full period to a
  // subtraction keeps all intermediate expressions nonnegative.
  static Fact wrapped(ConstantRange r, Wide lo, Wide hi, Wide representative,
                      uint64_t m) {
    unsigned w = r.getBitWidth();
    Wide period = Wide(1) << w;
    if ((lo >> w) != (hi >> w))
      m &= -m; // gcd(m, 2^w)
    if (m <= 1)
      return Fact(r);
    // Truncation can leave all low bits fixed. A modulus as large as
    // the target period does not fit in a target-width APInt.
    if (m >= period && m % period == 0)
      return Fact(ConstantRange(APInt(w, representative % period)));
    Wide correction = ((lo >> w) % m) * (period % m) % m;
    Wide phase = (representative % m + m - correction) % m;
    if (m >= period)
      return phase < period ? Fact(ConstantRange(APInt(w, phase))) : Fact(r);
    return Fact(r, m, phase);
  }

  Fact combine(const Fact &b, bool plus) const {
    uint64_t m = std::gcd(stride, b.stride);
    if (plus)
      return wrapped(range.add(b.range), Wide(min()) + b.min(),
                     Wide(max()) + b.max(), Wide(residue) + b.residue, m);
    return wrapped(range.sub(b.range), modulus() + min() - b.max(),
                   modulus() + max() - b.min(), modulus() + residue - b.residue,
                   m);
  }

  Fact negate() const {
    return Fact(ConstantRange(APInt(width(), 0))).combine(*this, false);
  }

  Fact castTo(Instruction::CastOps op, unsigned w) const {
    ConstantRange r = range.castOp(op, w);
    if (stride <= 1)
      return Fact(r);
    if (op == Instruction::Trunc)
      return wrapped(r, min(), max(), residue, stride);
    if (op == Instruction::SExt) {
      Wide sign = modulus() / 2;
      if (max() >= sign) {
        if (min() < sign)
          return Fact(r, stride & -stride, residue);
        return Fact(r, stride, ((Wide(1) << w) - modulus() + residue) % stride);
      }
    }
    return Fact(r, stride, residue);
  }

  Fact binary(Instruction::BinaryOps op, const Fact &b) const {
    ConstantRange r = range.binaryOp(op, b.range);
    if (op == Instruction::Mul) {
      if (!stride && b.stride)
        return b.binary(op, *this);
      // Every product is divisible by gcd(a,m) * gcd(b,n). For a
      // constant multiplier retain the phase as well.
      Wide m = b.stride ? Wide(std::gcd(stride, residue)) *
                              std::gcd(b.stride, b.residue)
                        : Wide(stride) * b.residue;
      if (m >= modulus())
        m = (m & -m) % modulus();
      return wrapped(r, Wide(min()) * b.min(), Wide(max()) * b.max(),
                     Wide(residue) * b.residue, m);
    }
    if (!b.stride) {
      if (op == Instruction::URem && b.residue)
        return Fact(r, std::gcd(stride, b.residue), residue);
      if (op == Instruction::And && b.residue + 1 &&
          isPowerOf2_64(b.residue + 1))
        return Fact(r, std::gcd(stride, b.residue + 1), residue);
      if (op == Instruction::Shl && b.residue < width())
        return binary(
            Instruction::Mul,
            Fact(ConstantRange(APInt::getOneBitSet(width(), b.residue))));
    }
    return Fact(r);
  }
};

using Thresholds = DenseMap<unsigned, std::vector<APInt>>;

// Keep the previous arc while it covers the new one. On growth, extrapolate
// in the ordering in which the hull does not cross the cut. Bounds move to
// program thresholds or to the endpoints of that ordering.
Fact widen(const Fact &old, const Fact &now, const Thresholds &marks) {
  Fact both = old.join(now);
  if (old.range.contains(now.range) || both.range.isFullSet())
    return both;
  unsigned w = old.width();
  bool sign = both.range.isWrappedSet();
  auto key = [&](APInt x) { return sign ? x ^ APInt::getSignMask(w) : x; };
  auto lower = [&](const Fact &f) {
    return key(sign ? f.range.getSignedMin() : f.range.getUnsignedMin());
  };
  auto upper = [&](const Fact &f) {
    return key(sign ? f.range.getSignedMax() : f.range.getUnsignedMax());
  };
  APInt lo = lower(both), hi = upper(both);
  bool down = lo.ult(lower(old)), up = hi.ugt(upper(old));
  APInt l = down ? APInt::getZero(w) : lo;
  APInt h = up ? APInt::getAllOnes(w) : hi;
  // Crossing either order cut can turn a bounded progression into
  // a full arc. Keep both signed and unsigned endpoints as thresholds.
  APInt cut = APInt::getSignMask(w);
  if (down && lo.uge(cut))
    l = cut;
  if (up && hi.ult(cut))
    h = cut - 1;
  if (auto it = marks.find(w); it != marks.end()) {
    const auto &m = it->second;
    auto ult = [](const APInt &a, const APInt &b) { return a.ult(b); };
    auto begin = m.begin(), end = m.end();
    auto split = sign ? std::lower_bound(begin, end, cut, ult) : end;
    auto slice = [&](const APInt &bound) {
      if (!sign)
        return std::pair{begin, end};
      return bound.uge(cut) ? std::pair{begin, split} : std::pair{split, end};
    };
    if (down) {
      auto [b, e] = slice(lo);
      auto pos = std::upper_bound(b, e, key(lo), ult);
      if (pos != b) {
        APInt t = key(*(pos - 1));
        if (t.ugt(l))
          l = t;
      }
    }
    if (up) {
      auto [b, e] = slice(hi);
      auto pos = std::lower_bound(b, e, key(hi), ult);
      if (pos != e) {
        APInt t = key(*pos);
        if (t.ult(h))
          h = t;
      }
    }
  }
  return Fact(ConstantRange::getNonEmpty(key(l), key(h) + 1), both.stride,
              both.residue);
}

// Each row represents the two wrapped octagonal projections x+y and x-y.
// Their inverses cost no storage. A missing projection is the independent
// sum/difference of the unary ranges. Keep no implied rows.
struct State {
  SmallVector<V, 4> keys;
  DenseMap<V, Fact> scalar;
  // Canonicalize only the key. Negating a wrapped difference can lose
  // stride information, so keep the fact in its original direction.
  using Key = std::tuple<V, V, unsigned>;
  struct Row {
    Fact fact;
    bool reversed;
    bool operator==(const Row &) const = default;
  };
  DenseMap<Key, Row> pairs;
  DenseMap<V, SmallDenseSet<V, 4>> adjacent;

  static Key key(V x, V y, bool plus) {
    if (std::less<V>{}(y, x))
      std::swap(x, y);
    return {x, y, plus};
  }

  void store(V x, V y, bool plus, Fact f) {
    Key k = key(x, y, plus);
    adjacent[x].insert(y);
    adjacent[y].insert(x);
    pairs.insert_or_assign(k, Row{std::move(f), x != std::get<0>(k)});
  }

  bool operator==(const State &other) const {
    return keys == other.keys && scalar == other.scalar && pairs == other.pairs;
  }

  Fact get(V x) const {
    if (auto *c = dyn_cast<ConstantInt>(x))
      return Fact(ConstantRange(c->getValue()));
    if (auto it = scalar.find(x); it != scalar.end())
      return it->second;
    return Fact::top(bits(x));
  }

  bool related(V x, V y, bool plus) const {
    return (x == y && !plus && !isa<UndefValue>(x)) ||
           pairs.contains(key(x, y, plus));
  }

  Fact pair(V x, V y, bool plus) const {
    if (x == y && !plus && !isa<UndefValue>(x))
      return Fact(ConstantRange(APInt(bits(x), 0)));
    Fact independent = get(x).combine(get(y), plus);
    Key k = key(x, y, plus);
    if (auto it = pairs.find(k); it != pairs.end()) {
      const auto &[fact, reversed] = it->second;
      if (!plus && reversed != (x != std::get<0>(k)))
        return fact.negate().meet(independent);
      return fact.meet(independent);
    }
    return independent;
  }

  void put(V x, V y, bool plus, Fact f) {
    Fact independent = get(x).combine(get(y), plus);
    f = f.meet(independent);
    if (f != independent)
      store(x, y, plus, std::move(f));
  }

  void forget(V x) {
    if (!scalar.erase(x))
      return;
    if (auto it = adjacent.find(x); it != adjacent.end()) {
      auto neighbors = std::move(it->second);
      adjacent.erase(it);
      for (V v : neighbors) {
        pairs.erase(key(x, v, false));
        pairs.erase(key(x, v, true));
        if (v != x) {
          auto peer = adjacent.find(v);
          peer->second.erase(x);
          if (peer->second.empty())
            adjacent.erase(peer);
        }
      }
    }
    llvm::erase(keys, x);
  }

  // Include the implicit zero difference of a dimension with itself.
  void neighbors(V x, SmallSetVector<V, 8> &out) const {
    if (scalar.contains(x))
      out.insert(x);
    if (auto it = adjacent.find(x); it != adjacent.end())
      out.insert(it->second.begin(), it->second.end());
  }

  void add(V x, Fact f) {
    if (scalar.try_emplace(x, f).second)
      keys.push_back(x);
  }

  void copy(V x, V y) {
    if (x == y)
      return;
    forget(x);
    add(x, get(y));
    SmallSetVector<V, 8> peers;
    neighbors(y, peers);
    for (V v : peers)
      if (v != x && bits(v) == bits(x))
        for (bool plus : {false, true})
          if (related(y, v, plus))
            put(x, v, plus, pair(y, v, plus));
  }

  void binary(V x, V a, V b, bool sum) {
    // Associativity in Z/2^w lets either operand carry a relation.
    // For x = a-b, x +/- v = (a +/- v) - b = a - (b -/+ v).
    Fact left = get(a), right = get(b);
    Fact result = pair(a, b, sum);
    SmallSetVector<V, 8> peers;
    // With unit strides both groupings give the independent wrapped arc
    // for unrelated dimensions. Other strides can round intermediate arcs.
    if (left.stride == 1 && right.stride == 1) {
      neighbors(a, peers);
      neighbors(b, peers);
    } else
      peers.insert(keys.begin(), keys.end());
    SmallVector<std::tuple<V, bool, Fact>> row;
    for (V v : peers)
      if (v != x && bits(v) == bits(x))
        for (bool plus : {false, true})
          row.emplace_back(v, plus, pair(a, v, plus).combine(right, sum)
              .meet(left.combine(pair(b, v, plus == sum), sum)));
    forget(x);
    add(x, result);
    for (auto &[v, plus, p] : row)
      put(x, v, plus, p);
  }

  // Project away the dead dimensions and substitute all phis together.
  // In particular, an incoming value can be another phi being overwritten.
  State project(ArrayRef<std::pair<V, V>> mappings) const {
    if (mappings.size() == keys.size() &&
        std::equal(keys.begin(), keys.end(), mappings.begin(),
                   [](V x, const auto &p) {
                     return p.first == x && p.second == x;
                   }))
      return *this;
    State next;
    // Only explicit rows and repeated sources can introduce a relation
    // stronger than the product of the renamed unary projections.
    DenseMap<V, SmallVector<V, 1>> rename;
    for (auto [x, a] : mappings) {
      next.add(x, get(a));
      auto &targets = rename[a];
      if (!isa<UndefValue>(a))
        for (V y : targets)
          next.put(x, y, false, Fact(ConstantRange(APInt(bits(x), 0))));
      targets.push_back(x);
    }
    for (const auto &[key, row] : pairs) {
      auto [a, b, plus] = key;
      if (row.reversed)
        std::swap(a, b);
      auto left = rename.find(a), right = rename.find(b);
      if (left != rename.end() && right != rename.end())
        for (V x : left->second)
          for (V y : right->second)
            next.put(x, y, plus, row.fact);
    }
    return next;
  }

  State merge(const State &other,
              function_ref<Fact(const Fact &, const Fact &)> combine) const {
    if (*this == other)
      return *this;
    State result;
    DenseMap<V, size_t> position;
    SmallVector<V> changed;
    for (V x : keys)
      if (other.scalar.contains(x)) {
        position[x] = result.keys.size();
        Fact a = get(x), b = other.get(x);
        result.add(x, combine(a, b));
        if (a != b)
          changed.push_back(x);
      }

    // Keep the orientation of differences in result key order, even when
    // the two predecessors stored opposite orientations of the same row.
    auto mergeRow = [&](V x, V y, bool plus) {
      result.put(x, y, plus, combine(pair(x, y, plus), other.pair(x, y, plus)));
    };
    auto explicitRows = [&](const State &source, bool skipShared) {
      for (const auto &[key, fact] : source.pairs) {
        auto [x, y, plus] = key;
        auto a = position.find(x), b = position.find(y);
        if (a == position.end() || b == position.end() || x == y ||
            (skipShared && related(x, y, plus)))
          continue;
        if (a->second < b->second)
          std::swap(x, y);
        mergeRow(x, y, plus);
      }
    };
    explicitRows(*this, false);
    explicitRows(other, true);

    // An implicit row can acquire a correlation only if both operands
    // changed. In particular, a select may change just its result.
    for (size_t i = 0; i < changed.size(); ++i) {
      V x = changed[i];
      for (V y : ArrayRef(changed).take_front(i))
        if (bits(x) == bits(y))
          for (bool plus : {false, true})
            if (!related(x, y, plus) && !other.related(x, y, plus))
              mergeRow(x, y, plus);
    }
    return result;
  }

  State join(const State &other) const {
    return merge(other, [](auto &a, auto &b) { return a.join(b); });
  }

  // A branch can restrict the other end of a relation too. In particular
  // a condition on a load narrows its cell until the next write.
  bool narrow(V x, ConstantRange region) {
    Fact old = get(x);
    auto r = old.range.intersectWith(region);
    if (r.isEmptySet())
      return false;
    if (scalar.contains(x) && r != old.range) {
      Fact now(r, old.stride, old.residue);
      scalar.insert_or_assign(x, now);
      // Without a stored relation the independent product already
      // allows every value of y with every remaining value of x.
      auto it = adjacent.find(x);
      if (it == adjacent.end())
        return true;
      for (V y : it->second) {
        if (x == y)
          continue;
        Fact &f = scalar.find(y)->second;
        f = f.meet(pair(y, x, false).combine(now, true));
        f = f.meet(pair(y, x, true).combine(now, false));
      }
    }
    return true;
  }

  bool assume(V condition, bool holds) {
    if (auto *z = dyn_cast<ZExtInst>(condition))
      condition = z->getOperand(0);
    if (auto *c = dyn_cast<ConstantInt>(condition))
      return !c->isZero() == holds;
    auto *cmp = dyn_cast<ICmpInst>(condition);
    if (!cmp || !cmp->getOperand(0)->getType()->isIntegerTy() ||
        !supported(cmp->getOperand(0)))
      return true;
    V a = cmp->getOperand(0), b = cmp->getOperand(1);
    auto p = holds ? cmp->getPredicate() : cmp->getInversePredicate();
    if (!narrow(a, ConstantRange::makeAllowedICmpRegion(p, get(b).range)) ||
        !narrow(b, ConstantRange::makeAllowedICmpRegion(
                       ICmpInst::getSwappedPredicate(p), get(a).range)))
      return false;
    if (!scalar.contains(a) || !scalar.contains(b) || a == b)
      return true;
    // Project x <= y in the requested order. x-y can wrap the sign bit,
    // so its lower bound is min(x)-max(y), not INT_MIN.
    if (p == ICmpInst::ICMP_UGT || p == ICmpInst::ICMP_UGE ||
        p == ICmpInst::ICMP_SGT || p == ICmpInst::ICMP_SGE) {
      std::swap(a, b);
      p = ICmpInst::getSwappedPredicate(p);
    }
    APInt zero(bits(a), 0);
    ConstantRange diff = ConstantRange::getFull(bits(a));
    if (p == ICmpInst::ICMP_EQ || p == ICmpInst::ICMP_NE)
      diff = ConstantRange::makeExactICmpRegion(p, zero);
    else {
      bool sign = ICmpInst::isSigned(p);
      auto left = get(a).range, right = get(b).range;
      APInt lo = sign ? left.getSignedMin() - right.getSignedMax()
                      : left.getUnsignedMin() - right.getUnsignedMax();
      diff =
          ConstantRange::getNonEmpty(lo, zero + ICmpInst::isTrueWhenEqual(p));
    }
    Fact d = pair(a, b, false).meet(Fact(diff));
    store(a, b, false, std::move(d));
    return true;
  }
};

using Block = const BasicBlock *;
struct Plan {
  SmallVector<Block> order;
  DenseSet<Block> headers;
  DenseMap<Block, SmallVector<V>> live;
  DenseMap<const Instruction *, SmallVector<V>> dead;
  Thresholds marks;
  bool relevant = false;
  SmallSetVector<V, 4> used;
  std::optional<State> input, returned;
  SmallSetVector<const Function *, 4> callers;
};

// Work backwards from loop variables and scalar writes. An integer used
// only in a branch with no tracked operand cannot change a projection.
// Keep finite, literal-only global state in the existing unary domain,
// unless it feeds a tracked data dependency. Otherwise pure control-state
// machines would form a dense product of unrelated status codes.
class Engine {
  DenseSet<V> needed, cells;
  DenseMap<V, Fact> literals;
  DenseMap<const Function *, Plan> plans;
  DenseMap<Block, State> results;
  SetVector<const Function *> pending;
  // A fresh analysis-only argument names each cell's value at entry. No
  // original value or temporary is rebound in the analysed IR.
  DenseMap<V, std::unique_ptr<Argument>> snapshot;
  CandidateCallOptions calls;

public:
  static bool cell(V v) {
    if (!supported(v))
      return false;
    if (auto *a = dyn_cast<AllocaInst>(v))
      if (!a->isStaticAlloca() || a->isArrayAllocation())
        return false;
    for (const User *u : v->users()) {
      if (auto *read = dyn_cast<LoadInst>(u)) {
        if (read->getPointerOperand() != v || !read->isSimple() ||
            !read->getType()->isIntegerTy(bits(v)))
          return false;
      } else if (auto *write = dyn_cast<StoreInst>(u)) {
        if (write->getPointerOperand() != v || !write->isSimple() ||
            !write->getValueOperand()->getType()->isIntegerTy(bits(v)))
          return false;
      } else if (!isa<LifetimeIntrinsic>(u) || !isa<AllocaInst>(v))
        return false;
    }
    return true;
  }

private:
  bool endsPath(const CallBase &call) const {
    if (calls.unreachCall && isa<CallInst>(call))
      if (auto *f = ir::calledFunction(call))
        return f->getName() == "reach_error";
    return false;
  }

  void prepare(const Function &entry) {
    SmallVector<V> todo;
    DenseSet<V> eligible;
    for (const auto &g : entry.getParent()->globals())
      if (cell(&g)) {
        eligible.insert(&g);
        auto domain = literalDomain(g);
        if (!domain.empty()) {
          Fact f(domain.front());
          for (auto &r : drop_begin(domain))
            f = f.join(Fact(r));
          literals.try_emplace(&g, f);
        }
      }
    SmallVector<const Function *> visit{&entry};
    CallSlice slice;
    while (!visit.empty()) {
      auto *f = visit.pop_back_val();
      if (f->isDeclaration() || plans.contains(f))
        continue;
      Plan &plan = plans[f];
      DenseSet<Block> seen;
      for (Block b : ReversePostOrderTraversal<const Function *>(f)) {
        seen.insert(b);
        plan.order.push_back(b);
        if (any_of(predecessors(b),
                   [&](Block p) { return !seen.contains(p) || p == b; })) {
          plan.headers.insert(b);
        }
        for (const Instruction &i : *b) {
          if (auto *a = dyn_cast<AllocaInst>(&i); a && cell(a))
            eligible.insert(a);

          if (auto *call = dyn_cast<CallBase>(&i))
            if (auto *callee = ir::calledFunction(*call)) {
              if (endsPath(*call)) {
                slice.relevant.insert(f);
                continue;
              }
              if (callee->isDeclaration())
                continue;
              slice.sites[callee].push_back(call);
              visit.push_back(callee);
            }
          if (isa<ICmpInst, SwitchInst>(i))
            for (V operand : i.operands())
              if (auto *c = dyn_cast<ConstantInt>(operand); c && supported(c)) {
                const APInt &v = c->getValue();
                auto &marks = plan.marks[bits(c)];
                marks.insert(marks.end(), {v - 1, v, v + 1});
              }
        }
      }
      for (auto &[w, marks] : plan.marks) {
        llvm::sort(marks,
                   [](const APInt &a, const APInt &b) { return a.ult(b); });
        marks.erase(std::unique(marks.begin(), marks.end()), marks.end());
      }
    }
    // Under unreach-call seed loop dimensions in functions that can
    // reach the property. Other callees enter through an actual data
    // dependency, such as a result or a write to a tracked cell. A call
    // whose outputs are dead needs no analysis of its private loops.
    slice.includeCallers();
    for (auto &[f, plan] : plans) {
      if (!slice.relevant.empty() && !slice.relevant.contains(f))
        continue;
      for (Block b : plan.order) {
        if (plan.headers.contains(b))
          for (const auto &phi : b->phis())
            todo.push_back(&phi);
        for (const auto &i : *b)
          for (V operand : i.operands())
            if (eligible.contains(operand) && !literals.contains(operand))
              todo.push_back(operand);
      }
    }
    while (!todo.empty()) {
      V v = todo.pop_back_val();
      if (!supported(v) || (isa<Constant>(v) && !isa<GlobalVariable>(v)) ||
          !needed.insert(v).second)
        continue;
      if (eligible.contains(v)) {
        if (literals.contains(v))
          continue;
        cells.insert(v);
        for (auto *u : v->users())
          if (auto *s = dyn_cast<StoreInst>(u))
            todo.push_back(s->getValueOperand());
          else if (auto *l = dyn_cast<LoadInst>(u);
                   l &&
                   any_of(l->users(), [](auto *u) { return isa<ICmpInst>(u); }))
            todo.push_back(l);
      } else if (auto *l = dyn_cast<LoadInst>(v)) {
        todo.push_back(l->getPointerOperand());
      } else if (isa<Argument, CallBase>(v)) {
        slice.addInputs(v, todo);
      } else if (auto *sel = dyn_cast<SelectInst>(v)) {
        todo.push_back(sel->getTrueValue());
        todo.push_back(sel->getFalseValue());
      } else if (isa<BinaryOperator, PHINode, CastInst, FreezeInst>(v)) {
        for (V arg : cast<Instruction>(v)->operands())
          if (arg->getType()->isIntegerTy())
            todo.push_back(arg);
      }
      // A symbolic bound may never be assigned to a carried value.
      if (v->getType()->isIntegerTy())
        for (auto *u : v->users())
          if (auto *cmp = dyn_cast<ICmpInst>(u))
            todo.push_back(cmp->getOperand(cmp->getOperand(0) == v));
    }
    SmallVector<V> externalCells;
    for (const auto &g : entry.getParent()->globals())
      if ((!g.hasInitializer() || g.isExternallyInitialized()) && cells.contains(&g))
        externalCells.push_back(&g);
    // A callee state includes precisely its transitive scalar footprint.
    // Include opaque writes to cells without a program-owned definition. Joins
    // in an unrelated function need no copy of this Cartesian product.
    for (auto &function : *entry.getParent()) {
      auto *f = &function;
      auto pos = plans.find(f);
      if (pos == plans.end())
        continue;
      Plan &plan = pos->second;
      bool clobbered = false;
      plan.relevant =
          any_of(slice.sites[f], [&](auto *call) { return needed.contains(call); });
      for (auto &i : instructions(f)) {
        plan.relevant |= needed.contains(&i);
        if (auto *call = dyn_cast<CallBase>(&i)) {
          auto *callee = ir::calledFunction(*call);
          if (!clobbered && (!callee || callee->isDeclaration()) && !endsPath(*call) &&
              mayClobber(*call)) {
            plan.used.insert(externalCells.begin(), externalCells.end());
            clobbered = true;
          }
        }
        for (V v : i.operands())
          if (isa<GlobalVariable>(v) && cells.contains(v))
            plan.used.insert(v);
      }
      plan.relevant |= !plan.used.empty();
      if (plan.relevant)
        pending.insert(f);
    }
    while (!pending.empty()) {
      auto *callee = pending.pop_back_val();
      const Plan &p = plans.find(callee)->second;
      for (auto *site : slice.sites[callee]) {
        auto *caller = site->getFunction();
        Plan &q = plans.find(caller)->second;
        bool changed = !q.relevant;
        q.relevant = true;
        for (V v : p.used)
          changed |= q.used.insert(v);
        if (changed)
          pending.insert(caller);
      }
    }
    for (auto &[f, plan] : plans)
      if (plan.relevant)
        liveness(*f, plan);
  }

  static bool mayClobber(const CallBase &c) {
    // A terminal call has no post-state to propagate. An invoke can
    // still reach its unwind destination even with noreturn.
    if (isa<CallInst>(c) && c.doesNotReturn() &&
        isa_and_nonnull<UnreachableInst>(c.getNextNode()))
      return false;
    if (!c.mayWriteToMemory() || c.onlyAccessesArgMemory())
      return false;
    if (auto *callee = ir::calledFunction(c)) {
      auto name = callee->getName();
      return !(name.starts_with("__VERIFIER_nondet_") ||
               name == "__VERIFIER_assert" || name == "__VERIFIER_assume");
    }
    return true;
  }

  // Propagate each use backwards to its definition. Phi operands are
  // read on the corresponding predecessor edge. A comparison is used
  // again at the branch or assume that consumes its result.
  void liveness(const Function &f, Plan &plan) {
    auto mark = [&](V v) {
      if (!needed.contains(v) ||
          (!v->getType()->isIntegerTy() && !cells.contains(v)))
        return;
      auto *def = dyn_cast<Instruction>(v);
      SmallVector<Block> pending;
      DenseSet<Block> liveOut;
      DenseMap<Block, const Instruction *> last;
      auto use = [&](const Instruction *i) {
        Block b = i->getParent();
        if (!last[b] || last[b]->comesBefore(i))
          last[b] = i;
        pending.push_back(b);
      };
      for (const Use &u : v->uses()) {
        auto *i = dyn_cast<Instruction>(u.getUser());
        if (!i || i->getFunction() != &f)
          continue;
        if (auto *phi = dyn_cast<PHINode>(i)) {
          Block b = phi->getIncomingBlock(u);
          liveOut.insert(b);
          pending.push_back(b);
        } else {
          use(i);
          if (isa<ICmpInst>(i))
            for (auto *reader : i->users())
              if (auto *test = dyn_cast<Instruction>(reader);
                  test && !isa<PHINode>(test))
                use(test);
        }
      }
      DenseSet<Block> seen;
      while (!pending.empty()) {
        Block b = pending.pop_back_val();
        if ((def && def->getParent() == b) || !seen.insert(b).second)
          continue;
        plan.live[b].push_back(v);
        for (Block p : predecessors(b))
          if (liveOut.insert(p).second)
            pending.push_back(p);
      }
      for (auto [b, i] : last)
        if (!liveOut.contains(b) && !i->isTerminator())
          plan.dead[i].push_back(v);
    };
    for (auto &i : instructions(f))
      mark(&i);
  }

  static bool update(std::optional<State> &old, State incoming,
                     const Thresholds &marks) {
    if (old) {
      incoming = old->merge(incoming, [&](const Fact &a, const Fact &b) {
        return widen(a, b, marks);
      });
      if (incoming == *old)
        return false;
    }
    old = std::move(incoming);
    return true;
  }

  // A summary relates the integer return and output cells to input cells
  // and formals. Substitute the actual arguments and eliminate the frozen
  // inputs using x +/- z = (x - old) + (actual +/- z). Thus a callee
  // increment keeps a relation with a caller counter even across many calls.
  void apply(State &s, const CallBase &c, const State &summary,
             ArrayRef<std::pair<V, V>> inputs, const Function &callee) {
    const auto &globals = plans.find(&callee)->second.used;
    SmallVector<std::pair<V, V>> outputs;
    for (V g : globals)
      outputs.emplace_back(g, g);
    if (needed.contains(&c) && c.getType() == callee.getReturnType())
      outputs.emplace_back(&c, &callee);
    State next = s;
    for (V g : globals)
      next.forget(g);
    for (auto [out, post] : outputs) {
      Fact f = summary.get(post);
      for (auto [old, actual] : inputs)
        if (bits(out) == bits(old) && summary.related(post, old, false))
          f = f.meet(
              summary.pair(post, old, false).combine(s.get(actual), true));
      next.add(out, f);
    }
    for (size_t i = 0; i < outputs.size(); ++i) {
      auto [out, post] = outputs[i];
      for (auto [other, y] : ArrayRef(outputs).take_front(i))
        if (bits(out) == bits(other))
          for (bool plus : {false, true})
            if (summary.related(post, y, plus))
              next.put(out, other, plus, summary.pair(post, y, plus));
      for (V v : s.keys) {
        if (globals.contains(v) || bits(v) != bits(out))
          continue;
        for (bool plus : {false, true}) {
          std::optional<Fact> p;
          for (auto [old, actual] : inputs)
            if (bits(out) == bits(old) && summary.related(post, old, false) &&
                s.related(actual, v, plus)) {
              Fact through = summary.pair(post, old, false)
                                 .combine(s.pair(actual, v, plus), true);
              p = p ? p->meet(through) : through;
            }
          if (p)
            next.put(out, v, plus, *p);
        }
      }
    }
    s = std::move(next);
  }

  bool invoke(State &s, const CallBase &c) {
    auto *callee = ir::calledFunction(c);
    if (callee && !callee->isDeclaration()) {
      Plan &plan = plans.find(callee)->second;
      if (!plan.relevant)
        return true;
      plan.callers.insert(c.getFunction());
      SmallVector<std::pair<V, V>> inputs;
      for (V g : plan.used)
        inputs.emplace_back(snapshot.find(g)->second.get(), g);
      for (auto &arg : callee->args())
        if (needed.contains(&arg))
          if (V actual = ir::calledArgument(c, arg))
            inputs.emplace_back(&arg, actual);
      State seed = s.project(inputs);
      for (auto &arg : callee->args())
        if (needed.contains(&arg))
          seed.add(&arg, Fact::top(bits(&arg)));
      if (update(plan.input, std::move(seed), plan.marks))
        pending.insert(callee);
      if (!plan.returned)
        return false;
      apply(s, c, *plan.returned, inputs, *callee);
      return true;
    }
    if (callee && callee->isDeclaration()) {
      StringRef name = callee->getName();
      if (name == "__VERIFIER_assume" && c.arg_size() == 1)
        return s.assume(c.getArgOperand(0), true);
      if (name == "__VERIFIER_assert" || name.starts_with("__VERIFIER_nondet_"))
        return true;
      if (!calls.multiProperty && name == "__VERIFIER_error")
        return false;
    }
    if (mayClobber(c))
      for (V g : plans.find(c.getFunction())->second.used) {
        if (auto *global = cast<GlobalVariable>(g);
            global->hasInitializer() && !global->isExternallyInitialized())
          continue;
        s.forget(g);
        s.add(g, Fact::top(bits(g)));
      }
    return true;
  }

  bool transfer(State &s, const Instruction &i) {
    if (auto *store = dyn_cast<StoreInst>(&i)) {
      if (cells.contains(store->getPointerOperand()))
        s.copy(store->getPointerOperand(), store->getValueOperand());
      return true;
    }
    if (auto *call = dyn_cast<CallBase>(&i)) {
      if (endsPath(*call))
        return false;
      if (auto *life = dyn_cast<LifetimeIntrinsic>(call)) {
        V a = life->getArgOperand(0);
        if (cells.contains(a)) {
          s.forget(a);
          s.add(a, Fact::top(bits(a)));
        }
      } else if (!invoke(s, *call))
        return false;
    }
    if (!needed.contains(&i) ||
        (!i.getType()->isIntegerTy() && !cells.contains(&i)))
      return true;
    if (auto *load = dyn_cast<LoadInst>(&i);
        load && cells.contains(load->getPointerOperand())) {
      s.copy(&i, load->getPointerOperand());
    } else if (auto *l = dyn_cast<LoadInst>(&i);
               l && literals.contains(l->getPointerOperand())) {
      s.add(&i, literals.find(l->getPointerOperand())->second);
    } else if (auto *op = dyn_cast<BinaryOperator>(&i)) {
      V a = op->getOperand(0), b = op->getOperand(1);
      if (op->getOpcode() == Instruction::Add ||
          op->getOpcode() == Instruction::Sub)
        s.binary(&i, a, b, op->getOpcode() == Instruction::Add);
      else
        s.add(&i, s.get(a).binary(op->getOpcode(), s.get(b)));
    } else if (auto *cast = dyn_cast<CastInst>(&i);
               cast && cast->getOperand(0)->getType()->isIntegerTy() &&
               supported(cast->getOperand(0))) {
      s.add(&i, s.get(cast->getOperand(0)).castTo(cast->getOpcode(), bits(&i)));
    } else if (auto *sel = dyn_cast<SelectInst>(&i)) {
      State other = s;
      bool t = s.assume(sel->getCondition(), true);
      bool f = other.assume(sel->getCondition(), false);
      if (!t && !f)
        return false;
      if (t)
        s.copy(&i, sel->getTrueValue());
      if (f)
        other.copy(&i, sel->getFalseValue());
      if (f)
        s = t ? s.join(other) : std::move(other);
    } else if (auto *fr = dyn_cast<FreezeInst>(&i)) {
      s.copy(&i, fr->getOperand(0));
    } else
      s.add(&i, Fact::top(bits(&i)));
    return true;
  }

  // The function worklist handles recursion and shared callees without
  // a host-stack frame per IR call. New contexts grow the input summary.
  // A growing return summary schedules its callers, including itself.
  void run(const Function &f, Plan &plan) {
    State seed = *plan.input;
    SmallVector<std::pair<V, V>> inherited;
    for (V v : seed.keys)
      inherited.emplace_back(v, v);
    for (V g : plan.used) {
      seed.copy(g, snapshot.find(g)->second.get());
      inherited.emplace_back(g, g);
    }
    DenseMap<Block, State> out, heads;
    std::optional<State> returns;
    auto pass = [&](bool descending) {
      bool changed = false;
      for (Block b : plan.order) {
        std::optional<State> current;
        if (b == &f.getEntryBlock())
          current = seed;
        for (Block p : predecessors(b)) {
          auto it = out.find(p);
          if (it == out.end())
            continue;
          State edge = it->second;
          if (auto *br = dyn_cast<CondBrInst>(p->getTerminator());
              br && br->getSuccessor(0) != br->getSuccessor(1) &&
              !edge.assume(br->getCondition(), br->getSuccessor(0) == b))
            continue;
          auto mappings = inherited;
          if (auto live = plan.live.find(b); live != plan.live.end())
            for (V v : live->second)
              if (!isa<Argument>(v))
                mappings.emplace_back(v, v);
          for (auto &phi : b->phis())
            if (needed.contains(&phi))
              mappings.emplace_back(&phi, phi.getIncomingValueForBlock(p));
          State next = edge.project(mappings);
          current = current ? current->join(next) : std::move(next);
        }
        if (!current)
          continue;
        State &s = *current;
        if (plan.headers.contains(b)) {
          auto [it, first] = heads.try_emplace(b, s);
          State &old = it->second;
          if (!first)
            s = old.merge(s, [&](const Fact &a, const Fact &b) {
              return descending ? a.meet(b) : widen(a, b, plan.marks);
            });
          changed |= first || s != old;
          old = s;
          if (descending)
            results.insert_or_assign(b, s);
        }
        bool reachable = true;
        for (const Instruction &i :
             make_range(b->getFirstNonPHIIt(), b->end())) {
          if (!transfer(s, i)) {
            reachable = false;
            break;
          }
          if (auto last = plan.dead.find(&i); last != plan.dead.end())
            for (V v : last->second)
              s.forget(v);
        }
        if (!reachable) {
          out.erase(b);
          continue;
        }
        if (auto *ret = dyn_cast<ReturnInst>(b->getTerminator());
            ret && descending) {
          auto mappings = inherited;
          if (ret->getReturnValue() &&
              ret->getReturnValue()->getType()->isIntegerTy() &&
              supported(ret->getReturnValue()))
            mappings.emplace_back(&f, ret->getReturnValue());
          State next = s.project(mappings);
          returns = returns ? returns->join(next) : std::move(next);
        }
        out.insert_or_assign(b, std::move(s));
      }
      return changed;
    };
    // Every cycle crosses a retreating edge. Ascend until no projection
    // grows there, then apply one descending transfer to recover guards.
    while (!plan.headers.empty() && pass(false))
      ;
    pass(true);
    if (returns && update(plan.returned, std::move(*returns), plan.marks))
      for (auto *caller : plan.callers)
        pending.insert(caller);
  }

public:
  explicit Engine(CandidateCallOptions calls) : calls(calls) {}

  std::vector<Candidate> analyse(const Function &entry) {
    prepare(entry);
    if (needed.empty() ||
        none_of(plans, [](auto &p) { return !p.second.headers.empty(); }))
      return {};
    State initial;
    for (V v : plans.find(&entry)->second.used) {
      auto *g = cast<GlobalVariable>(v);
      auto &saved = snapshot[g];
      saved = std::make_unique<Argument>(g->getValueType());
      initial.add(saved.get(), g->hasInitializer()
                                   ? initial.get(g->getInitializer())
                                   : Fact::top(bits(v)));
    }
    for (auto &a : entry.args())
      if (needed.contains(&a))
        initial.add(&a, Fact::top(bits(&a)));
    plans.find(&entry)->second.input = std::move(initial);
    pending.insert(&entry);
    while (!pending.empty()) {
      auto *f = pending.pop_back_val();
      run(*f, plans.find(f)->second);
    }
    std::vector<Candidate> out;
    for (const auto &f : *entry.getParent())
      for (const auto &b : f)
        if (auto pos = results.find(&b); pos != results.end())
          emit(&b, pos->second, out);
    return out;
  }

  static void emit(Block b, const State &s, std::vector<Candidate> &out) {
    SmallVector<V> keys;
    for (V x : s.keys) {
      if (auto *inst = dyn_cast<Instruction>(x);
          inst && inst->getFunction() != b->getParent())
        continue;
      if (auto *arg = dyn_cast<Argument>(x);
          arg && arg->getParent() != b->getParent())
        continue;
      keys.push_back(x);
    }
    auto carried = [&](V v) {
      auto *phi = dyn_cast<PHINode>(v);
      return isa<GlobalVariable, AllocaInst>(v) ||
             (phi && phi->getParent() == b);
    };
    auto propose = [&](Fact f, V x, V y, bool plus) {
      unsigned w = bits(x);
      APInt one(w, 1);
      Candidate c{b, {{x, one}}, {}};
      if (y)
        c.terms.emplace_back(y, plus ? one : -one);
      auto independent = y ? s.get(x).combine(s.get(y), plus) : Fact::top(w);
      Fact byStride(ConstantRange::getFull(w), f.stride, f.residue);
      if (!f.range.isFullSet() && !f.range.contains(independent.range) &&
          (f.stride <= 1 || !f.range.contains(byStride.range))) {
        c.allowed.push_back(f.range);
        out.push_back(c);
      }
      if (f.stride > 1 && independent.stride % f.stride) {
        c.id = nextCandidateId();
        c.modulus = APInt(w, f.stride);
        c.allowed = {ConstantRange(APInt(w, f.residue))};
        out.push_back(std::move(c));
      }
    };
    DenseMap<V, size_t> index;
    index.reserve(keys.size());
    for (size_t i = 0; i < keys.size(); ++i)
      index.try_emplace(keys[i], i);
    struct Entry {
      size_t i, j;
      bool plus;
    };
    SmallVector<Entry, 16> active;
    for (const auto &[k, row] : s.pairs) {
      auto itA = index.find(std::get<0>(k));
      auto itB = index.find(std::get<1>(k));
      if (itA == index.end() || itB == index.end())
        continue;
      size_t i = std::max(itA->second, itB->second);
      size_t j = std::min(itA->second, itB->second);
      if (i == j)
        continue;
      V x = keys[i], y = keys[j];
      if (bits(x) == bits(y) && (carried(x) || carried(y)))
        active.push_back({i, j, bool(std::get<2>(k))});
    }
    llvm::sort(active, [](const Entry &a, const Entry &b) {
      return std::tie(a.i, a.j, a.plus) < std::tie(b.i, b.j, b.plus);
    });
    size_t cursor = 0;
    for (size_t i = 0; i < keys.size(); ++i) {
      V x = keys[i];
      if (carried(x))
        propose(s.get(x), x, nullptr, false);
      while (cursor < active.size() && active[cursor].i == i) {
        const Entry &e = active[cursor++];
        propose(s.pair(x, keys[e.j], e.plus), x, keys[e.j], e.plus);
      }
    }
  }
};

} // namespace

std::vector<Candidate> octagonCandidates(const Function &entry,
                                         CandidateCallOptions calls) {
  return entry.isDeclaration() ? std::vector<Candidate>{}
                               : Engine(calls).analyse(entry);
}

bool octagonGlobal(const GlobalVariable &g) {
  return !g.isConstant() && !g.use_empty() && Engine::cell(&g) && literalDomain(g).empty();
}

// Does a previously scheduled projection cover a proposal? Folding a
// constant into an unsigned remainder would not commute with wrap.
bool coversOctagon(const Candidate &prior, const Candidate &proposal) {
  if (prior.header != proposal.header || prior.ifSignedLE ||
      prior.condition || proposal.condition || proposal.ifSignedLE ||
      proposal.allowed.size() != 1)
    return false;
  unsigned w = proposal.allowed.front().getBitWidth();
  auto linear = [&](const Candidate &c) {
    if (c.witness || c.prefixStore || c.positiveProduct || c.allowed.empty() ||
        c.terms.empty() ||
        (c.modulus && (c.modulus->getBitWidth() != w || c.modulus->ule(1))))
      return false;
    SmallPtrSet<V, 4> seen;
    for (auto &[v, k] : c.terms)
      if (!v || k.getBitWidth() != w || bits(v) != w ||
          (!isa<ConstantInt>(v) && !seen.insert(v).second))
        return false;
    return all_of(c.allowed, [&](auto &r) { return r.getBitWidth() == w; });
  };
  if (!linear(prior) || !linear(proposal) ||
      !proposal.terms.front().second.isOne())
    return false;
  APInt offset(w, 0), factor(w, 0);
  for (auto &[v, a] : prior.terms) {
    if (auto *c = dyn_cast<ConstantInt>(v)) {
      offset += c->getValue() * a;
    } else if (v == proposal.terms.front().first)
      factor += a;
  }
  if (factor.isZero())
    return false;
  for (auto &[v, a] : prior.terms) {
    if (isa<ConstantInt>(v))
      continue;
    if (none_of(proposal.terms, [&](auto &t) {
          if (t.first != v)
            return false;
          APInt delta = t.second * factor - a;
          if (delta.isZero())
            return true;
          // In a power-of-two remainder, coefficients differing by a
          // full modulus are equal, e.g. x+y and x-y modulo two.
          return proposal.modulus && proposal.modulus->isPowerOf2() &&
                 delta.countr_zero() >=
                     proposal.modulus->logBase2() + factor.countr_zero();
        }))
      return false;
  }
  for (auto &[v, a] : proposal.terms)
    if (none_of(prior.terms, [&](auto &t) { return t.first == v; }))
      return false;
  auto r = proposal.allowed.front();
  if (prior.modulus) {
    return proposal.modulus && factor.isOne() && offset.isZero() &&
           prior.modulus->urem(*proposal.modulus).isZero() &&
           all_of(prior.allowed, [&](auto &p) {
             return p.isSingleElement() &&
                    r.contains(p.getLower().urem(*proposal.modulus));
           });
  }
  if (proposal.modulus) {
    auto m = *proposal.modulus;
    if (factor.isOne() || factor.isAllOnes())
      return all_of(prior.allowed, [&](auto &p) {
        return p.isSingleElement() &&
               r.contains(((p.getLower() - offset) * factor).urem(m));
      });
    if (m.isPowerOf2() && factor.isPowerOf2() &&
        factor.countr_zero() + m.logBase2() <= w)
      return all_of(prior.allowed, [&](auto &p) {
        return p.isSingleElement() &&
               r.contains(
                   (p.getLower() - offset).lshr(factor.countr_zero()).urem(m));
      });
    return false;
  }
  if (factor.isAllOnes())
    r = ConstantRange(APInt(w, 0)).sub(r);
  else if (!factor.isOne())
    return false;
  return all_of(prior.allowed,
                [&](auto &p) { return r.contains(p.subtract(offset)); });
}

// An earlier equation can imply a unary projection by interval
// substitution. For binary ranges, prefer an independent basis when
// the lazy batch already determines each changing operand from the
// others. This second test selects proposals and is not implication.
// Keep independent residues even if a queued equation looks stronger:
// a low-bit relation can survive a failed full-width induction.
bool preferExistingBasis(const Candidate &c, ArrayRef<Candidate> original,
                         ArrayRef<Candidate> queued) {
  if (c.modulus || c.allowed.size() != 1 || c.terms.empty() ||
      !c.terms[0].second.isOne())
    return false;
  auto w = c.allowed[0].getBitWidth();
  auto scalar = [&](const Candidate &p) {
    return p.header == c.header && !p.ifSignedLE && !p.condition && !p.witness &&
           !p.positiveProduct && !p.prefixStore && !p.modulus &&
           p.allowed.size() == 1 && p.allowed[0].getBitWidth() == w;
  };
  auto coeff = [&](const Candidate &eq, V v) {
    APInt a(w, 0);
    for (auto &[other, k] : eq.terms)
      if (other == v)
        a += k;
    return a;
  };
  bool unary = c.terms.size() == 1;
  for (auto &eq : unary ? original : queued) {
    if (!scalar(eq) || !eq.allowed[0].isSingleElement() ||
        any_of(eq.terms, [&](auto &t) {
          return t.second.getBitWidth() != w || !t.first || bits(t.first) != w;
        }))
      continue;
    if (!unary) {
      // An odd coefficient is invertible modulo 2^w. Constants and
      // fixed SSA inputs do not add a changing coordinate.
      if (all_of(c.terms, [&](auto &t) {
            V v = t.first;
            auto *phi = dyn_cast<PHINode>(v);
            return (!isa<GlobalVariable, AllocaInst>(v) &&
                    !(phi && phi->getParent() == c.header)) ||
                   coeff(eq, v)[0];
          }))
        return true;
      continue;
    }
    V x = c.terms[0].first;
    auto a = coeff(eq, x);
    if (!a.isOne() && !a.isAllOnes())
      continue;
    auto projected = eq.allowed[0];
    for (auto &[v, k] : eq.terms) {
      if (v == x)
        continue;
      if (auto *val = dyn_cast<ConstantInt>(v)) {
        projected = projected.subtract(k * val->getValue());
        continue;
      }
      auto it = find_if(original, [&](const Candidate &p) {
        return scalar(p) && p.terms.size() == 1 && p.terms[0].first == v &&
               p.terms[0].second.isOne();
      });
      if (it == original.end()) {
        projected = ConstantRange::getFull(w);
        break;
      }
      projected = projected.sub(it->allowed[0].multiply(ConstantRange(k)));
    }
    if (a.isAllOnes())
      projected = ConstantRange(APInt(w, 0)).sub(projected);
    if (c.allowed[0].contains(projected))
      return true;
  }
  return false;
}

} // namespace vereda::analysis
