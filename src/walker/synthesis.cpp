#include "walker/synthesis.h"
#include <llvm/ADT/BitVector.h>
#include <llvm/ADT/DynamicAPInt.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/raw_ostream.h>
#include <limits>
#include <numeric>

using namespace llvm;
namespace vereda::walker {
namespace {
using Integer = DynamicAPInt;
using Vector = std::vector<Integer>;

// Feasibility dictionary for the dual simplex method with zero objective.
// A row means denominator * basic = constant + sum(a[j] * nonbasic[j]).
// Every variable is nonnegative. Clear denominators after substitution,
// dividing out common factors to keep small transition differences cheap.
struct Row {
  size_t basic;
  Integer denominator{1}, constant;
  Vector a;

  void substitute(size_t j, const Row &pivot) {
    Integer factor = a[j];
    if (factor == 0)
      return;
    a[j] = 0;
    denominator *= pivot.denominator;
    constant = constant * pivot.denominator + factor * pivot.constant;
    Integer common = gcd(denominator, abs(constant));
    for (size_t k = 0; k < a.size(); ++k) {
      a[k] = a[k] * pivot.denominator + factor * pivot.a[k];
      if (common != 1)
        common = gcd(common, abs(a[k]));
    }
    if (common != 1) {
      denominator /= common;
      constant /= common;
      for (auto &v : a)
        v /= common;
    }
  }
};

// Try a single column with one strict witness and no increases first.
// The strict witness may change as the cone shrinks. Keeping the first
// can turn resets into huge coefficients. The LP fallback requires strict
// descent on every sample and splits each coefficient into two parts.
Vector coefficients(ArrayRef<Vector> samples) {
  size_t n = samples.front().size();
  // A column that already satisfies every inequality is a feasible
  // basis. Prefer it to a pivot that mixes interpretations across a wrap:
  // the latter can require coefficients as wide as the loop state.
  for (size_t j = 0; j < n; ++j) {
    Integer v;
    bool consistent = true;
    for (auto &sample : samples) {
      const auto &d = sample[j];
      if (d == 0)
        continue;
      if (v != 0 && (d > 0) != (v > 0)) {
        consistent = false;
        break;
      }
      v = d;
    }
    if (consistent && v != 0) {
      Vector result(n);
      result[j] = v > 0 ? 1 : -1;
      return result;
    }
  }
  std::vector<size_t> variables(2 * n);
  std::iota(variables.begin(), variables.end(), size_t{0});
  std::vector<Row> rows;
  for (auto &sample : samples) {
    Row &r = rows.emplace_back();
    r.basic = variables.size() + rows.size();
    // These strict inequalities do not preclude a lexicographic rank:
    // on any finite sample, scale earlier components to outweigh later
    // ones. Conversely, a strict solution is itself a one-component rank.
    r.constant = -1;
    r.a = sample;
    for (auto &v : sample)
      r.a.push_back(-v);
  }
  for (;;) {
    // Bland's least-index rule on both sides prevents degenerate cycles.
    Row *pivot = nullptr;
    for (auto &r : rows)
      if (r.constant < 0 && (!pivot || r.basic < pivot->basic))
        pivot = &r;
    if (!pivot)
      break;
    size_t j = variables.size();
    for (size_t k = 0; k < variables.size(); ++k)
      if (pivot->a[k] > 0 && (j == variables.size() || variables[k] < variables[j]))
        j = k;
    if (j == variables.size())
      return {};
    std::swap(pivot->basic, variables[j]);
    pivot->constant = -pivot->constant;
    std::swap(pivot->denominator, pivot->a[j]);
    for (size_t k = 0; k < variables.size(); ++k)
      if (k != j)
        pivot->a[k] = -pivot->a[k];
    for (auto &r : rows)
      if (&r != pivot)
        r.substitute(j, *pivot);
  }
  Integer scale(1);
  for (auto &r : rows)
    if (r.basic < 2 * n && r.constant != 0)
      scale = lcm(scale, r.denominator);
  Vector result(n);
  for (auto &r : rows)
    if (r.basic < 2 * n && r.constant != 0) {
      Integer v = r.constant * (scale / r.denominator);
      result[r.basic % n] += r.basic < n ? v : -v;
    }
  Integer common;
  for (auto &v : result)
    common = gcd(common, abs(v));
  if (common == 0)
    return {};
  for (auto &v : result)
    v /= common;
  // Find the coarsest dyadic rounding of the feasible ray that still
  // satisfies all sampled nonincrease inequalities. Keep at least one
  // strict witness. The actual transition is checked exactly either way.
  Integer scaleDown(1);
  for (const auto &v : result)
    while (scaleDown <= abs(v))
      scaleDown *= 2;
  for (; scaleDown > 1; scaleDown /= 2) {
    Vector trial;
    for (auto &v : result) {
      auto x = (abs(v) + scaleDown / 2) / scaleDown;
      trial.push_back(v < 0 ? -x : x);
    }
    bool strict = false;
    if (all_of(samples, [&](const Vector &d) {
          Integer margin;
          for (size_t i = 0; i < n; ++i)
            margin += d[i] * trial[i];
          strict |= margin > 0;
          return margin >= 0;
        }) && strict)
      return trial;
  }
  return result;
}

APInt bits(const Integer &v) {
  if (v == 0)
    return APInt(1, 0);
  SmallString<32> digits;
  raw_svector_ostream os(digits);
  os << abs(v);
  APInt a(APInt::getBitsNeeded(digits, 10) + 1, digits, 10);
  return v < 0 ? -a : a;
}
} // namespace

bool synthesise(encode::Terms &t, encode::Term next, ArrayRef<encode::Term> pre,
                ArrayRef<encode::Term> post, RankQuery query, bool checkStutterFirst) {
  assert(pre.size() == post.size());
  if (pre.empty())
    return false;
  SmallVector<encode::Term> watch(pre);
  watch.append(post.begin(), post.end());
  // Each coordinate contributes its unsigned and signed interpretation.
  // The LP sees mathematical differences, never a wrapped subtraction.
  auto difference = [&](ArrayRef<APInt> model) {
    Vector d;
    for (bool sign : {false, true})
      for (size_t i = 0; i < pre.size(); ++i) {
        auto lift = [&](APInt v) {
          return Integer(sign ? v : v.zext(v.getBitWidth() + 1));
        };
        d.push_back(lift(model[i]) - lift(model[i + pre.size()]));
      }
    return d;
  };
  // Previously proved components tie on 'next'. A new component removes
  // at least its witness and lowers the dimension of the remaining span.
  // Within a component each counterexample cuts off the last solution.
  // There are only finitely many distinct bit-vector differences.
  // A simultaneous stutter rules out every strict rank. Once
  // excluded it remains impossible on each smaller tie relation.
  auto canStutter = [&] {
    auto stutter = next;
    for (size_t i = 0; i < pre.size(); ++i)
      stutter = t.land(stutter, t.eq(pre[i], post[i]));
    std::vector<APInt> unused;
    return !query(stutter, {}, unused);
  };
  if (checkStutterFirst && canStutter())
    return false;
  bool checkedStutter = checkStutterFirst;
  std::vector<APInt> model;
  // Once no single column ranks a component, collect samples afresh and
  // let only the 'moving' columns change in them. The candidates then
  // weigh those columns alone, and samples that cancel, which refute every
  // rank, are found in that small space. A column joins only when the
  // current candidate ranks all transitions that leave it at rest, hence
  // at most once. True means that no transition at all satisfies 'bad'.
  bool mixed = false;
  BitVector moving(pre.size());
  auto refuted = [&](encode::Term bad) {
    auto relation = t.land(next, bad);
    auto rest = [&](size_t i) { return t.eq(pre[i], post[i]); };
    model.clear();
    if (mixed && moving.any() && !moving.all()) {
      auto resting = relation;
      for (size_t i = 0; i < pre.size(); ++i)
        if (!moving[i])
          resting = t.land(resting, rest(i));
      if (!query(resting, watch, model))
        return false;
      model.clear();
    }
    if (query(relation, watch, model))
      return true;
    if (!mixed)
      return false;
    for (size_t i = 0; i < pre.size() && model.size() == watch.size(); ++i) {
      if (moving[i])
        continue;
      auto trial = t.land(relation, rest(i));
      if (model[i] != model[i + pre.size()]) {
        std::vector<APInt> found;
        if (query(trial, watch, found)) {
          moving.set(i);
          continue;
        }
        model = std::move(found);
      }
      relation = trial;
    }
    return false;
  };
  while (!query(next, watch, model)) {
    std::vector<Vector> samples;
    mixed = false;
    moving.reset();
    for (;;) {
      if (model.size() != watch.size())
        return false;
      Vector d = difference(model);
      if (is_contained(samples, d))
        return false; // A consistent model must exclude the last feasible point.
      samples.push_back(std::move(d));
      Vector weights = coefficients(samples);
      if (weights.empty())
        return false;
      // A singleton basis is already normalised to +1 or -1. Compare
      // the observations directly, without constructing a wide subtractor.
      if (count_if(weights, [](const Integer &k) { return k != 0; }) == 1) {
        auto found = find_if(weights, [](const Integer &k) { return k != 0; });
        size_t j = found - weights.begin(), i = j % pre.size();
        auto x = pre[i], y = post[i];
        if (*found < 0)
          std::swap(x, y);
        auto increase = j < pre.size() ? t.ult(x, y) : t.slt(x, y);
        if (refuted(increase)) {
          next = t.land(next, t.eq(x, y));
          break;
        }
        continue;
      }
      if (!checkedStutter && canStutter())
        return false;
      checkedStutter = true;
      if (!mixed) {
        mixed = true;
        samples.clear();
        if (refuted(t.boolean(true)))
          return false;
        continue;
      }

      // A transition increasing at least one weighted term while
      // decreasing none refutes every rank with these coefficient signs.
      // This comparison-only query can reject a large multiplier before
      // building it. UNSAT here is never enough to accept a candidate.
      auto noDecrease = t.boolean(true);
      auto changed = t.boolean(false);
      for (size_t j = 0; j < weights.size(); ++j) {
        if (weights[j] == 0)
          continue;
        size_t i = j % pre.size();
        auto x = pre[i], y = post[i];
        if (weights[j] < 0)
          std::swap(x, y);
        noDecrease = t.land(noDecrease, j < pre.size() ? t.ule(x, y) : t.sle(x, y));
        changed = t.lor(changed, t.lnot(t.eq(x, y)));
      }
      if (!refuted(t.land(noDecrease, changed)))
        continue;
      // The exact signed width of pre - post is w + 1 for either
      // interpretation. Build the high bit separately so that common
      // operands in the modular low part can cancel. This subtraction
      // represents the full gap even across unsigned or signed wrap.
      SmallVector<APInt> coeff;
      uint64_t width = 0;
      for (size_t j = 0; j < weights.size(); ++j) {
        auto &k = coeff.emplace_back(bits(weights[j]));
        if (!k.isZero())
          width = std::max(width, uint64_t(pre[j % pre.size()].width()) + 1 + k.getBitWidth());
      }
      // Widen before multiplication and allow for the sum of all terms.
      width += Log2_64_Ceil(weights.size());
      if (width > std::numeric_limits<unsigned>::max())
        return false;
      auto zero = t.bv(0, width);
      // Within equal-weight terms of one interpretation the post values
      // can be permuted without changing the sum. Pair them so that
      // modular differences can fold before the exact high bit is added.
      SmallVector<encode::Term> after(post);
      after.append(post.begin(), post.end());
      auto gap = zero;
      for (size_t j = 0; j < coeff.size(); ++j) {
        if (coeff[j].isZero())
          continue;
        size_t i = j % pre.size();
        auto x = pre[i];
        size_t end = j < pre.size() ? pre.size() : coeff.size();
        for (size_t k = j; k < end; ++k)
          if (weights[k] == weights[j] && after[k].width() == x.width() &&
              t.constant(t.sub(x, after[k]))) {
            std::swap(after[j], after[k]);
            break;
          }
        auto y = after[j];
        auto less = j < pre.size() ? t.ult(x, y) : t.slt(x, y);
        auto high = t.ite(less, t.bv(1, 1), t.bv(0, 1));
        auto d = t.concat(high, t.sub(x, y));
        gap = t.add(gap, t.mul(t.sext(d, width - d.width()), t.bv(coeff[j].sext(width))));
      }
      if (refuted(t.slt(gap, zero))) {
        next = t.land(next, t.eq(gap, zero));
        break;
      }
    }
  }
  return true;
}

bool synthesiseMultiphase(encode::Terms &t, encode::Term next,
                          ArrayRef<encode::Term> pre, ArrayRef<encode::Term> post,
                          RankQuery query) {
  assert(pre.size() == post.size());
  if (pre.size() < 2)
    return false;
  std::vector<APInt> unused;
  // A simultaneous stutter rules out every multiphase ranking as well.
  auto stutter = next;
  for (size_t i = 0; i < pre.size(); ++i)
    stutter = t.land(stutter, t.eq(pre[i], post[i]));
  if (!query(stutter, {}, unused))
    return false;
  // Search for a column i and sign/zero phase predicate P(pre[i]) such that:
  //   1. While staying in !P, pre[i] strictly progresses toward the boundary 0
  //      (or !P -> !P is unreachable for P := (pre[i] == 0)), ranking phase 1.
  //   2. P is closed under next (next && P(pre[i]) => P(post[i])).
  //   3. The closed P phase has a lexicographic ranking via synthesise().
  for (size_t i = 0; i < pre.size(); ++i) {
    if (!pre[i].isBV() || pre[i] == post[i])
      continue;
    unsigned w = pre[i].width();
    auto zero = t.bv(0, w);
    struct Phase {
      encode::Term pPre, pPost, phase1Bad;
    };
    SmallVector<Phase, 5> phases;
    phases.push_back({t.eq(pre[i], zero), t.eq(post[i], zero), t.boolean(true)});
    if (w > 1) {
      auto notDec = t.lnot(t.slt(post[i], pre[i]));
      auto notInc = t.lnot(t.slt(pre[i], post[i]));
      phases.push_back({t.slt(pre[i], zero), t.slt(post[i], zero), notDec});
      phases.push_back({t.sle(pre[i], zero), t.sle(post[i], zero), notDec});
      phases.push_back({t.slt(zero, pre[i]), t.slt(zero, post[i]), notInc});
      phases.push_back({t.sle(zero, pre[i]), t.sle(zero, post[i]), notInc});
    }
    for (const auto &ph : phases) {
      auto phase1 = t.land(next, t.land(t.lnot(ph.pPre), t.lnot(ph.pPost)));
      if (!query(t.land(phase1, ph.phase1Bad), {}, unused))
        continue;
      if (!query(t.land(next, t.land(ph.pPre, t.lnot(ph.pPost))), {}, unused))
        continue;
      auto phase2 = t.land(next, ph.pPre);
      if (query(phase2, {}, unused) || query(t.land(next, t.lnot(ph.pPre)), {}, unused))
        continue;
      if (synthesise(t, phase2, pre, post, query, /*checkStutterFirst=*/true))
        return true;
    }
  }
  return false;
}
} // namespace vereda::walker
