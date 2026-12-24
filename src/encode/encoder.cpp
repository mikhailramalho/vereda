#include "encode/encoder.h"
#include <bit>

#include <llvm/ADT/APSInt.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Support/KnownBits.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/IntrinsicsX86.h>
#include <llvm/Support/raw_ostream.h>
#include <bit>
#include <cmath>
#include <cstring>

using namespace llvm;
using camada::SMTSortRef;

namespace vereda::encode {

std::string describe(const Value *v) {
  std::string str;
  raw_string_ostream os(str);
  v->print(os);
  return str;
}

static std::string describe(const Type *ty) {
  std::string str;
  raw_string_ostream os(str);
  ty->print(os);
  return str;
}

// The format of a supported floating-point type (IEEE interchange formats and
// x86_fp80, which differs only by its explicit integer bit); null for
// ppc_fp128.
static const fltSemantics *ieee(Type *ty) {
  if (!ty->isFloatingPointTy() || ty->isPPC_FP128Ty())
    return nullptr;
  return &ty->getFltSemantics();
}

// The element width of a vector of integers (i1 as one bit), pointers or
// IEEE floats; 0 for anything else.
unsigned Encoder::vectorElementWidth(Type *ty) {
  auto *vt = dyn_cast<FixedVectorType>(ty);
  if (!vt)
    return 0;
  Type *e = vt->getElementType();
  if (e->isIntegerTy())
    return e->getIntegerBitWidth();
  if (e->isPointerTy())
    return mem.pointerSort()->getWidth();
  if (ieee(e))
    return e->getPrimitiveSizeInBits();
  return 0;
}

// The width of ty's bits as a field of a packed struct: an integer (i1 as
// one bit), a pointer, an IEEE float, a vector of these, or a struct of all
// of these, as clang returns small structs on x86-64 ({ptr, i32}); 0 for
// anything else.
unsigned Encoder::packedWidth(Type *root) {
  unsigned width = 0;
  SmallVector<Type *, 8> work{root};
  while (!work.empty()) {
    Type *ty = work.pop_back_val();
    if (ty->isIntegerTy()) {
      width += ty->getIntegerBitWidth();
    } else if (ty->isPointerTy()) {
      width += mem.pointerSort()->getWidth();
    } else if (ieee(ty)) {
      width += ty->getPrimitiveSizeInBits();
    } else if (unsigned w = vectorElementWidth(ty)) {
      width += w * cast<FixedVectorType>(ty)->getNumElements();
    } else if (auto *st = dyn_cast<StructType>(ty)) {
      if (st->getNumElements() == 0)
        return 0;
      work.append(st->element_begin(), st->element_end());
    } else {
      return 0;
    }
  }
  return width;
}

// A field's value as the bits a packed struct holds, and back.
Term Encoder::toField(Term v, Type *ty) {
  return ty->isIntegerTy(1) ? fromBool(v, 1) : toBits(v, ty);
}

Term Encoder::fromField(Term bits, Type *ty) {
  return ty->isIntegerTy(1) ? toBool(bits) : fromBits(bits, ty);
}

// v with the bits from low up replaced by part.
Term Encoder::replaceBits(Term v, unsigned low, Term part) {
  unsigned high = low + part.width(), all = v.width();
  if (high < all)
    part = t.concat(t.extract(v, all - 1, high), part);
  return low > 0 ? t.concat(part, t.extract(v, low - 1, 0)) : part;
}

SMTSortRef Encoder::sort(Type *ty) {
  if (ty->isIntegerTy(1))
    return s.mkBoolSort();
  if (ieee(ty))
    return useNative(ty) ? fpSort(ty) : s.mkBVSort(ty->getPrimitiveSizeInBits());
  if (unsigned w = vectorElementWidth(ty))
    return s.mkBVSort(w * cast<FixedVectorType>(ty)->getNumElements());
  if (ty->isPointerTy())
    return mem.pointerSort();
  if (unsigned width = packedWidth(ty))
    return s.mkBVSort(width);
  throw Unsupported("type " + describe(ty));
}

Term Encoder::fresh(Type *ty, const std::string &name, bool outside) {
  // Inputs are numbered per name, and restoring a checkpoint rewinds the
  // numbers, so the walk after it, its replayed header included, gives
  // each input the name the abandoned walk gave the same one: the retained
  // solver then reuses what it built for them (#969). An induction
  // checkpoint retracts suffix constraints before reusing these inputs.
  // Base walks discard the checkpoint if the suffix added constraints.
  unsigned n = freshNext[name]++;
  if (unsigned &made = freshMade[name]; n == made) {
    ++made;
    ++freshCount;
  }
  std::string id = name + "#" + std::to_string(n);
  // A pointer from outside the program is an address converted to one, so
  // it points to no object the program kept to itself (memory.h, #137).
  if (ty->isPointerTy()) {
    unsigned bits = mem.pointerBits();
    Term a = t.symbol(id, s.mkBVSort(bits));
    return outside ? mem.outsideAddress(a) : mem.fromAddress(a);
  }
  // A canonical x86_fp80 has 79 independent bits; bit 63 is 1 iff exp != 0.
  if (ty->isX86_FP80Ty())
    return ieee79ToFP80(t.symbol(id, s.mkBVSort(79)));
  return t.symbol(id, sort(ty));
}

Encoder::Resolved Encoder::resolve(const Facts &facts, Term x) {
  const Fact *f = facts.find(key(x));
  if (!f || !f->equal)
    return {x, f};
  // A direct binding already costs one hop. Memoize longer chains only,
  // sharing their suffixes between root and bounds queries.
  const Fact *next = facts.find(key(f->equal));
  if (!next || !next->equal)
    return {f->equal, next ? next : f};
  if (!resolvedFacts.same(facts)) {
    resolved.clear();
    resolvedFacts = facts;
  }
  SmallVector<const Fact *, 8> path;
  Resolved result;
  while (true) {
    if (auto it = resolved.find(f); it != resolved.end()) {
      result = it->second;
      break;
    }
    path.push_back(f);
    f = next;
    next = facts.find(key(f->equal));
    if (!next || !next->equal) {
      // A constant has no record. Its bounds are on the preceding link.
      result = {f->equal, next ? next : f};
      break;
    }
  }
  for (const Fact *link : path)
    resolved.try_emplace(link, result);
  return result;
}

Term Encoder::root(const Facts &facts, Term x) {
  return resolve(facts, x).root;
}

std::optional<Terms::Bounds> Encoder::known(const Facts &facts, const Term &x) {
  const Fact *f = resolve(facts, x).last;
  return f ? f->bounds : std::nullopt;
}

Term Encoder::assuming(Term e) {
  if (!facts.size() || t.constant(e))
    return e;
  bool same = assumedFacts.same(facts);
  if (!same) {
    // A growing path can add a comparison on every iteration. Extend its
    // order graph with the new Boolean facts. If any premise disappears
    // or changes truth value, rebuild lazily from the surviving facts.
    if (assumedOrders)
      Facts::diff(assumedFacts, facts, [&](auto k, const Fact *old, const Fact *now) {
        if (!assumedOrders || k.second != 0)
          return;
        if (old && now && old->equal == now->equal)
          return;
        const void *id = reinterpret_cast<const void *>(k.first);
        if (assumedOrders->premises.contains(id))
          assumedOrders.reset();
        else if (now && (t.isTrue(now->equal) || t.isFalse(now->equal)))
          t.addOrderFact(*assumedOrders, id, t.isTrue(now->equal));
      });
    assumedCache.clear();
    assumedNodes.clear();
    assumedFacts = facts;
  }
  if (auto it = assumedCache.find(e.id()); it != assumedCache.end())
    return it->second;
  // Boolean facts fold Boolean values only (branch and check conditions):
  // inside data, a pointer chosen by a guard the path knows, they would make
  // each path store different terms, and a join then keeps every byte as a
  // choice where both sides stored the same one (github_1069 went from 0.4
  // to 3.3 GB by bound 25).
  auto bounds = [&](const Term &x) { return known(facts, x); };
  auto orders = [&]() -> const Terms::OrderRelations & {
    if (!assumedOrders) {
      assumedOrders.emplace();
      facts.forEach([&](auto k, const Fact &f) {
        if (k.second == 0 && (t.isTrue(f.equal) || t.isFalse(f.equal)))
          t.addOrderFact(*assumedOrders, reinterpret_cast<const void *>(k.first),
                         t.isTrue(f.equal));
      });
    }
    return *assumedOrders;
  };
  auto truth = [&](const Term &x) {
    Term v = root(facts, x);
    if (t.isTrue(v)) return 1;
    if (t.isFalse(v)) return 0;
    if (int d = decideFloat(x); d >= 0) return d;
    if (!assumedOrders && !t.orderQuery(x))
      return -1;
    return t.orderTruth(orders(), x, bounds);
  };
  // The ranges the last walk found under these facts hold here too: a
  // value built over many steps is then walked one step per query instead
  // of to the node budget, so a fact far below it still folds (#1258).
  bool keep = same && t.scratchClears == assumedClears;
  Term r = e.isBool() ? t.assuming(e, bounds, 256, truth, nullptr, keep, orders)
                      : t.assuming(e, bounds, 256, {}, &assumedNodes, keep);
  assumedClears = t.scratchClears;
  if (r != e)
    mem.rewritten(e, r);
  assumedCache[e.id()] = r;
  return r;
}

void Encoder::learn(const Term &cond, Facts &into) {
  // A term's facts go to the end of its chain, which stands for it.
  t.equalities(cond, true, [&](const Term &x, const Term &y) {
    Term rx = root(into, x), ry = root(into, y);
    if (t.constant(rx))
      std::swap(rx, ry);
    if (rx == ry || t.constant(rx)) // two constants: no execution takes the path
      return;
    if (const APInt *c = t.constant(ry)) {
      std::optional<Terms::Bounds> b;
      if (c->getBitWidth() <= 64)
        b = Terms::Bounds{c->getZExtValue(), c->getZExtValue(), c->getSExtValue(),
                          c->getSExtValue()};
      into.set(key(rx), {ry, b});
      return;
    }
    // Two terms: the one that is a leaf stands for both, with the bounds
    // both have; when neither is, only the bounds meet (narrow, below).
    if (!t.leaf(ry))
      std::swap(rx, ry);
    if (!t.leaf(ry))
      return;
    std::optional<Terms::Bounds> a = known(into, rx), b = known(into, ry);
    if (!b) {
      b = a;
    } else if (a) {
      Terms::Bounds both = Terms::intersect(*a, *b);
      if (both.ulo <= both.uhi && both.slo <= both.shi)
        b = both;
    }
    into.set(key(rx), {ry, std::nullopt});
    if (b)
      into.set(key(ry), {Term(), b});
  });
  auto version = [&] {
    if (!narrowFacts.same(into)) {
      narrowFacts = into;
      ++narrowVersion;
    }
    return narrowVersion;
  };
  SmallVector<std::pair<Term, Terms::Bounds>, 4> choices;
  t.narrow(cond, true, [&](const Term &x) { return known(into, x); },
           [&](const Term &x, const Terms::Bounds &b) {
             if (Term r = root(into, x); !t.constant(r))
               into.set(key(r), {Term(), b});
             Term g, yes, no;
             // Keep inferred predicates small; learning large phi guards can
             // reshape later formulas enough to hurt solver preprocessing.
             if (t.choice(x, g, yes, no) && t.within(g, 4))
               choices.emplace_back(x, b);
           }, &narrowMemo, version);
  // A bound excluding a choice arm also determines that choice's guard.
  for (auto &[x, b] : choices) {
    Term g, yes, no;
    t.choice(x, g, yes, no);
    auto outside = [&](const Term &arm) {
      const APInt *v = t.constant(arm);
      if (!v) return false;
      uint64_t u = v->getZExtValue();
      int64_t n = v->getSExtValue();
      return u < b.ulo || u > b.uhi || n < b.slo || n > b.shi ||
             llvm::is_contained(b.excluded, u);
    };
    bool a = outside(yes), c = outside(no);
    if (a != c)
      t.truths(g, !a, [&](const Term &v, bool holds) {
        if (v.isBool() && !t.constant(v))
          into.set(key(v), {t.boolean(holds), std::nullopt});
      });
  }
  unsigned floatSplits = 4;
  t.truths(cond, true, [&](const Term &x, bool holds) {
    learnFloat(x, holds, into, floatSplits);
    if (x.isBool() && !t.constant(x))
      into.set(key(x), {t.boolean(holds), std::nullopt});
  });
}

std::optional<Encoder::Fact> Encoder::join(const Fact &a, const Fact &b) {
  Fact r{a.equal == b.equal ? a.equal : Term(), std::nullopt};
  if (a.bounds && b.bounds) {
    r.bounds = Terms::Bounds{std::min(a.bounds->ulo, b.bounds->ulo),
                             std::max(a.bounds->uhi, b.bounds->uhi),
                             std::min(a.bounds->slo, b.bounds->slo),
                             std::max(a.bounds->shi, b.bounds->shi)};
    // A value each side excludes, or leaves outside its bounds, stays out.
    auto out = [](const Terms::Bounds &s, uint64_t v) {
      return v < s.ulo || v > s.uhi || llvm::is_contained(s.excluded, v);
    };
    for (const Terms::Bounds *s : {&*a.bounds, &*b.bounds})
      for (uint64_t v : s->excluded)
        if (out(*a.bounds, v) && out(*b.bounds, v) &&
            !llvm::is_contained(r.bounds->excluded, v) &&
            r.bounds->excluded.size() < Terms::MaxExcluded)
          r.bounds->excluded.push_back(v);
  }
  if (a.floating && b.floating) {
    FloatBounds f = *a.floating;
    const FloatBounds &g = *b.floating;
    if (!f.numeric) {
      f = g;
    } else if (g.numeric) {
      auto lo = f.lo.compare(g.lo), hi = f.hi.compare(g.hi);
      if (lo == APFloat::cmpGreaterThan) f.lo = g.lo, f.loOpen = g.loOpen;
      else if (lo == APFloat::cmpEqual) f.loOpen &= g.loOpen;
      if (hi == APFloat::cmpLessThan) f.hi = g.hi, f.hiOpen = g.hiOpen;
      else if (hi == APFloat::cmpEqual) f.hiOpen &= g.hiOpen;
    }
    f.nan = a.floating->nan || g.nan;
    r.floating = std::make_shared<FloatBounds>(std::move(f));
  }
  if (!r.equal && !r.bounds && !r.floating)
    return std::nullopt;
  return r;
}

bool Encoder::isOutsideInput(const Value *v) const {
  // An enclosing value is stable across the selected iteration. Called
  // functions have their own frame bindings, even on a repeated call.
  if (!v->getType()->isIntegerTy())
    return false;
  auto &loop = outsideInputs->loop;
  auto *f = loop.getHeader()->getParent();
  if (auto *arg = dyn_cast<Argument>(v))
    return arg->getParent() == f;
  auto *i = dyn_cast<Instruction>(v);
  return i && i->getFunction() == f && !loop.contains(i);
}

void Encoder::bindOutsideInput(const Value *v, const Term &term) {
  if (isOutsideInput(v))
    outsideInputs->bindings[v] = term;
}

Term Encoder::outsideValue(const Value *v) {
  if (auto it = outsideInputs->bindings.find(v); it != outsideInputs->bindings.end())
    return it->second;
  // Ignore bindings from before the scalar transition: even a known first
  // entry value must be arbitrary on an enclosing-loop re-entry.
  Term input = fresh(v->getType(), "input");
  bind(v, input);
  return input;
}

Term Encoder::value(const Value *v) {
  if (outsideInputs && isOutsideInput(v))
    return root(facts, outsideValue(v));
  if (auto it = env.find(v); it != env.end())
    return root(facts, it->second);
  if (constEval) {
    if (auto it = constEval->cached.find(v); it != constEval->cached.end())
      return it->second;
    if (auto it = constEval->undef.find(v); it != constEval->undef.end() && !it->second.empty())
      return it->second.pop_back_val();
  }
  auto isLeaf = [&](const Value *val) -> bool {
    if (isa<ConstantInt, UndefValue, ConstantPointerNull, GlobalVariable, Function>(val))
      return true;
    if (auto *cf = dyn_cast<ConstantFP>(val))
      return ieee(cf->getType()) != nullptr;
    return false;
  };
  auto encodeLeaf = [&](const Value *val) -> Term {
    if (auto *ci = dyn_cast<ConstantInt>(val))
      return ci->getBitWidth() == 1 ? t.boolean(ci->isOne()) : t.bv(ci->getValue());
    if (isa<UndefValue>(val)) // also poison
      return fresh(val->getType(), "undef");
    if (isa<ConstantPointerNull>(val))
      return mem.null();
    if (auto *cf = dyn_cast<ConstantFP>(val))
      return floatValue(cf->getValueAPF(), cf->getType());
    if (auto *g = dyn_cast<GlobalVariable>(val))
      return mem.global(g);
    return mem.global(cast<Function>(val));
  };
  if (isLeaf(v))
    return encodeLeaf(v);

  auto isPackedAggregate = [&](const Value *val) {
    Type *ty = val->getType();
    return (vectorElementWidth(ty) || (ty->isStructTy() && packedWidth(ty))) &&
           isa<Constant>(val);
  };
  auto encodeCompound = [&](const Value *val) -> Term {
    Type *ty = val->getType();
    if (isPackedAggregate(val)) {
      auto *c = cast<Constant>(val);
      unsigned n = ty->isStructTy() ? ty->getStructNumElements()
                                    : cast<FixedVectorType>(ty)->getNumElements();
      auto element = [&](unsigned i) {
        Constant *e = c->getAggregateElement(i); // null for some constant expressions
        if (!e)
          throw Unsupported("value " + describe(val));
        return toField(value(e), e->getType());
      };
      Term r = element(n - 1);
      for (unsigned i = n - 1; i-- > 0;)
        r = t.concat(r, element(i));
      return r;
    }
    if (auto *ce = dyn_cast<ConstantExpr>(val)) {
      if (auto *g = dyn_cast<GEPOperator>(ce)) {
        if (!g->hasAllConstantIndices())
          return gep(*g);
        Term base = value(g->getPointerOperand());
        auto it = constantGeps.find(ce);
        if (it == constantGeps.end() || it->second.first != base)
          it = constantGeps.insert_or_assign(ce, std::make_pair(base, gep(*g, base))).first;
        return it->second.second;
      }
      if (ce->isCast())
        return castTo(ce->getOpcode(), ce->getOperand(0), ce->getType());
      if (Instruction::isBinaryOp(ce->getOpcode()))
        return binary(ce->getOpcode(), ce->getOperand(0), ce->getOperand(1));
    }
    throw Unsupported("value " + describe(val));
  };

  if (constEval)
    return encodeCompound(v);

  // Fast path: when every direct operand is a leaf or already in env (the
  // common case for constant GEPs and flat aggregates), evaluate directly
  // without allocating worklist maps.
  auto isSimple = [&](const Value *op) { return !op || env.contains(op) || isLeaf(op); };
  bool allSimple = true;
  if (isPackedAggregate(v)) {
    auto *c = cast<Constant>(v);
    Type *ty = v->getType();
    unsigned n = ty->isStructTy() ? ty->getStructNumElements()
                                  : cast<FixedVectorType>(ty)->getNumElements();
    for (unsigned i = 0; i < n; ++i)
      if (!isSimple(c->getAggregateElement(i))) {
        allSimple = false;
        break;
      }
  } else if (auto *ce = dyn_cast<ConstantExpr>(v)) {
    for (const Use &u : ce->operands())
      if (!isSimple(u.get())) {
        allSimple = false;
        break;
      }
  }
  if (allSimple)
    return encodeCompound(v);

  // Evaluate nested constant expressions and packed aggregate constants
  // bottom-up so value/gep/castTo/binary never recurse with expression depth.
  // Nodes whose subtree holds an undef/poison are not cached in eval.cached,
  // so every occurrence produces fresh undef symbols.
  ConstEval eval;
  DenseSet<const Value *> hasUndef;
  struct EvalScope {
    ConstEval *&slot;
    ConstEval *prev;
    ~EvalScope() { slot = prev; }
  } scope{constEval, constEval};
  constEval = &eval;

  SmallVector<std::pair<const Value *, bool>, 16> work{{v, false}};
  while (!work.empty()) {
    auto [cur, ready] = work.pop_back_val();
    if (env.contains(cur) || eval.cached.contains(cur) || isLeaf(cur))
      continue;
    if (!ready) {
      work.push_back({cur, true});
      if (isPackedAggregate(cur)) {
        auto *c = cast<Constant>(cur);
        Type *ty = cur->getType();
        unsigned n = ty->isStructTy() ? ty->getStructNumElements()
                                      : cast<FixedVectorType>(ty)->getNumElements();
        for (unsigned i = 0; i < n; ++i)
          if (Constant *e = c->getAggregateElement(i))
            if (!env.contains(e) && !eval.cached.contains(e) && !isLeaf(e))
              work.push_back({e, false});
      } else if (auto *ce = dyn_cast<ConstantExpr>(cur)) {
        for (const Use &u : reverse(ce->operands()))
          if (!env.contains(u.get()) && !eval.cached.contains(u.get()) && !isLeaf(u.get()))
            work.push_back({u.get(), false});
      }
      continue;
    }
    bool undefSubtree = false;
    auto checkUndef = [&](const Value *op) {
      if (op && (isa<UndefValue>(op) || hasUndef.contains(op)))
        undefSubtree = true;
    };
    if (isPackedAggregate(cur)) {
      auto *c = cast<Constant>(cur);
      Type *ty = cur->getType();
      unsigned n = ty->isStructTy() ? ty->getStructNumElements()
                                    : cast<FixedVectorType>(ty)->getNumElements();
      for (unsigned i = 0; i < n; ++i)
        checkUndef(c->getAggregateElement(i));
    } else if (auto *ce = dyn_cast<ConstantExpr>(cur)) {
      for (const Use &u : ce->operands())
        checkUndef(u.get());
    }
    Term r = encodeCompound(cur);
    if (undefSubtree) {
      hasUndef.insert(cur);
      eval.undef[cur].push_back(std::move(r));
    } else {
      eval.cached[cur] = std::move(r);
    }
  }
  if (auto it = eval.cached.find(v); it != eval.cached.end())
    return it->second;
  return eval.undef[v].pop_back_val();
}

Term Encoder::resize(Term v, unsigned width, bool isSigned) {
  if (v.isBool())
    v = fromBool(v, 1);
  unsigned from = v.width();
  if (from < width)
    return isSigned ? t.sext(v, width - from) : t.zext(v, width - from);
  return from > width ? t.extract(v, width - 1, 0) : v;
}

Term Encoder::gep(const GEPOperator &g, Term base) {
  unsigned bits = mem.pointerBits();
  APInt offset(bits, 0);
  SmallMapVector<Value *, APInt, 4> variable;
  if (g.getType()->isVectorTy() ||
      !g.collectOffset(mem.layout(), bits, variable, offset))
    throw Unsupported("getelementptr " + describe(&g));
  Term delta = t.bv(offset);
  for (auto &[index, scale] : variable)
    delta = t.add(delta, t.mul(resize(value(index), bits, true), t.bv(scale)));
  return mem.advance(base ? base : value(g.getPointerOperand()), delta);
}

// x86_fp80 stores an explicit integer bit at bit 63 (0 when the 15-bit biased
// exponent is zero, 1 otherwise for canonical values); SMT-LIB's
// (_ FloatingPoint 15 64) omits it, giving a 79-bit IEEE interchange layout.
// Normalize x87 pseudo-denormals (exp == 0, bit 63 == 1) to exp == 1 (same
// numeric value, e.g. LDBL_MIN when frac == 0), and map unsupported x87
// encodings (exp != 0, bit 63 == 0: unnormal, pseudo-infinity, pseudo-NaN) to
// a quiet NaN, matching x87 hardware (#IA -> QNaN / unordered).
Term Encoder::fp80ToIEEE79(Term bv80) {
  Term sign = t.extract(bv80, 79, 79);
  Term exp = t.extract(bv80, 78, 64);
  Term intBit = t.extract(bv80, 63, 63);
  Term frac = t.extract(bv80, 62, 0);
  Term expZero = t.eq(exp, t.bv(0, 15));
  Term intZero = t.eq(intBit, t.bv(0, 1));
  Term pseudoDenorm = t.land(expZero, t.lnot(intZero));
  Term unsupported = t.land(t.lnot(expZero), intZero);
  Term ieeeExp =
      t.ite(unsupported, t.bvnot(t.bv(0, 15)), t.ite(pseudoDenorm, t.bv(1, 15), exp));
  Term qnanFrac = t.bv(APInt::getSignMask(63)); // bit 62 set (quiet NaN)
  Term ieeeFrac = t.ite(unsupported, qnanFrac, frac);
  return t.concat(t.concat(sign, ieeeExp), ieeeFrac);
}

Term Encoder::ieee79ToFP80(Term bv79) {
  Term signExp = t.extract(bv79, 78, 63);
  Term exp = t.extract(bv79, 77, 63);
  Term intBit = t.ite(t.eq(exp, t.bv(0, 15)), t.bv(0, 1), t.bv(1, 1));
  return t.concat(t.concat(signExp, intBit), t.extract(bv79, 62, 0));
}

SMTSortRef Encoder::fpSort(Type *ty) { return fpSort(ty, fpEncodingOf(ty)); }

SMTSortRef Encoder::fpSort(Type *ty, camada::FPEncoding encoding) {
  const fltSemantics *sem = ieee(ty);
  if (!sem)
    throw Unsupported("type " + describe(ty));
  unsigned precision = APFloat::semanticsPrecision(*sem); // with the hidden/integer bit
  unsigned expBits = ty->isX86_FP80Ty() ? 15 : APFloat::semanticsSizeInBits(*sem) - precision;
  return s.mkFPSort(expBits, precision - 1, encoding);
}

camada::SMTExprRef Encoder::fp(const Value *v) { return fp(value(v), v->getType()); }

camada::SMTExprRef Encoder::fp(Term x, Type *ty) {
  if (useNative(ty))
    return t.solverTerm(x);
  if (ty->isX86_FP80Ty())
    x = fp80ToIEEE79(x);
  return s.mkBVToIEEEFP(t.solverTerm(x), fpSort(ty));
}

Term Encoder::fpBinary(unsigned opcode, Term a, Term b, Type *ty,
                       std::optional<RoundingMode> mode) {
  // Canonicalize constants by negating their value, without introducing
  // solver nodes. Keep symbolic subtraction primitive: expanding x-y into
  // x+(-y) adds negations throughout library range reduction and kernels.
  // A recorded unary negation can instead be removed, so x+(-y) shares x-y.
  // These identities hold in every rounding mode, including signed zero.
  // BV arithmetic retains its distinct NaN sign/payload conventions.
  if (useNative(ty)) {
    if (auto it = floatBits.find(b.id()); it != floatBits.end()) {
      if (opcode == Instruction::FSub) {
        APFloat f(*ieee(ty), it->second);
        f.changeSign();
        b = floatValue(f, ty);
        opcode = Instruction::FAdd;
      }
    } else if (auto it = signOps.find(b.id());
               it != signOps.end() && it->second.kind == SignOp::Neg) {
      b = it->second.x;
      opcode = opcode == Instruction::FAdd ? Instruction::FSub : Instruction::FAdd;
    }
  }
  auto x = fp(a, ty), y = fp(b, ty), rounding = roundingFor(mode, ty);
  switch (opcode) {
  case Instruction::FAdd: return bits(s.mkFPAdd(x, y, rounding), ty);
  case Instruction::FSub: return bits(s.mkFPSub(x, y, rounding), ty);
  default: throw Unsupported(std::string("instruction ") + Instruction::getOpcodeName(opcode));
  }
}

Term Encoder::fpMinMax(unsigned id, Term a, Term b, Type *ty, bool nsz) {
  if (a == b)
    return a;
  bool min = id == Intrinsic::minnum || id == Intrinsic::minimum || id == Intrinsic::minimumnum;
  bool nanOut = id == Intrinsic::maximum || id == Intrinsic::minimum;
  auto ca = constFloat(a, ty), cb = constFloat(b, ty);
  if (ca && cb) {
    // Select the original operand, preserving the encoded NaN payload.
    if (ca->isNaN())
      return nanOut ? a : b;
    if (cb->isNaN())
      return nanOut ? b : a;
    if (!ca->isZero() || !cb->isZero())
      return (min ? *ca <= *cb : *ca >= *cb) ? a : b;
    if (!nsz || ca->isNegative() == cb->isNegative())
      return ca->isNegative() == min ? a : b;
  }
  if (ca && ca->isNaN())
    return nanOut ? a : b;
  auto x = fp(a, ty);
  Term nanA = ca ? t.boolean(false) : t.fromSolver(s.mkFPIsNaN(x));
  // Preserve operand priority when both values are NaNs.
  if (cb && cb->isNaN())
    return t.ite(nanA, nanOut ? a : b, nanOut ? b : a);
  auto y = fp(b, ty);
  Term nanB = cb ? t.boolean(false) : t.fromSolver(s.mkFPIsNaN(y));
  Term first = t.fromSolver(min ? s.mkFPLe(x, y) : s.mkFPGe(x, y));
  // Of two zeros, min takes a when a is -0, max when a is +0; under nsz either.
  Term takeA = first;
  if ((!ca || ca->isZero()) && (!cb || cb->isZero())) {
    Term zeros = t.land(ca ? t.boolean(true) : t.fromSolver(s.mkFPIsZero(x)),
                        cb ? t.boolean(true) : t.fromSolver(s.mkFPIsZero(y)));
    if (!t.isFalse(zeros)) {
      Term zeroA = nsz ? fresh(Type::getInt1Ty(ty->getContext()), "nsz")
                       : min ? signBit(a, ty) : t.lnot(signBit(a, ty));
      takeA = t.ite(zeros, zeroA, first);
    }
  }
  return t.ite(nanA, nanOut ? a : b, t.ite(nanB, nanOut ? b : a, t.ite(takeA, a, b)));
}

Term Encoder::bits(const camada::SMTExprRef &f, Type *ty) {
  if (useNative(ty))
    return t.fromSolver(f);
  Term b = t.fromSolver(s.mkIEEEFPToBV(f));
  return ty->isX86_FP80Ty() ? ieee79ToFP80(b) : b;
}

camada::SMTExprRef Encoder::bvFloat(Term x, Type *ty) {
  Term b = toBits(x, ty);
  if (ty->isX86_FP80Ty())
    b = fp80ToIEEE79(b);
  return s.mkBVToIEEEFP(t.solverTerm(b), fpSort(ty, camada::FPEncoding::BV));
}

Term Encoder::fromBVFloat(const camada::SMTExprRef &f, Type *ty) {
  Term b = t.fromSolver(s.mkIEEEFPToBV(f));
  return fromBits(ty->isX86_FP80Ty() ? ieee79ToFP80(b) : b, ty);
}

Term Encoder::toBits(Term root, Type *ty) {
  if (!useNative(ty) || !ieee(ty))
    return root;
  const fltSemantics *sem = ieee(ty);
  Term sign = t.bv(APInt::getSignMask(APFloat::semanticsSizeInBits(*sem)));
  DenseMap<const void *, Term> memo;
  SmallVector<std::pair<Term, bool>, 8> work{{root, false}};
  while (!work.empty()) {
    auto [v, ready] = work.pop_back_val();
    if (memo.contains(v.id()))
      continue;
    // A constant's bits, except a NaN's, which are any NaN's as for every NaN term.
    if (auto it = floatBits.find(v.id());
        it != floatBits.end() && !APFloat(*sem, it->second).isNaN()) {
      memo[v.id()] = t.bv(it->second);
      continue;
    }
    auto sit = ty->isX86_FP80Ty() ? signOps.end() : signOps.find(v.id());
    if (sit != signOps.end()) {
      SignOp op = sit->second;
      if (!ready) {
        work.push_back({v, true});
        if (op.kind == SignOp::Copy && !memo.contains(op.sign.id()))
          work.push_back({op.sign, false});
        if (!memo.contains(op.x.id()))
          work.push_back({op.x, false});
        continue;
      }
      Term x = memo.lookup(op.x.id());
      Term derived = op.kind == SignOp::Abs   ? t.bvand(x, t.bvnot(sign))
                     : op.kind == SignOp::Neg ? t.bvxor(x, sign)
                                              : t.bvor(t.bvand(x, t.bvnot(sign)),
                                                       t.bvand(memo.lookup(op.sign.id()), sign));
      // Only a NaN's bits are free; any other value's are its own.
      Term b = t.ite(t.fromSolver(s.mkFPIsNaN(t.solverTerm(v))), derived,
                     t.fromSolver(s.mkIEEEFPToBV(t.solverTerm(v))));
      bitsFloat.try_emplace({b.id(), sem}, v);
      memo[v.id()] = b;
      continue;
    }
    Term b = ty->isX86_FP80Ty()
                 ? ieee79ToFP80(t.fromSolver(s.mkIEEEFPToBV(t.solverTerm(v))))
                 : t.floatingBits(v);
    bitsFloat.try_emplace({b.id(), sem}, v);
    memo[v.id()] = b;
  }
  return memo.lookup(root.id());
}

Term Encoder::fromBits(Term b, Type *ty) {
  if (!useNative(ty) || !ieee(ty))
    return b;
  const fltSemantics *sem = ieee(ty);
  if (auto it = bitsFloat.find({b.id(), sem}); it != bitsFloat.end())
    return it->second;
  // Recover a choice of native FP symbols when both arms are recorded
  // round trips. Conversion distributes over the choice, including NaNs.
  // Keep computed expressions at bit level to avoid expanding FP circuits.
  Term condition, x, y;
  if (t.choice(b, condition, x, y)) {
    auto lhs = bitsFloat.find({x.id(), sem});
    auto rhs = bitsFloat.find({y.id(), sem});
    if (lhs != bitsFloat.end() && rhs != bitsFloat.end() &&
        t.solverTerm(lhs->second)->getKind() == camada::SMTExprKind::Symbol &&
        t.solverTerm(rhs->second)->getKind() == camada::SMTExprKind::Symbol)
      return t.ite(condition, lhs->second, rhs->second);
  }
  const APInt *c = t.constant(b);
  Term ieeeBits = ty->isX86_FP80Ty() ? fp80ToIEEE79(b) : b;
  if (!c)
    return t.fromSolver(s.mkBVToIEEEFP(t.solverTerm(ieeeBits), fpSort(ty)));
  Term &f = floatTerms[{sem, *c}];
  if (!f) {
    f = t.fromSolver(s.mkBVToIEEEFP(t.solverTerm(ieeeBits), fpSort(ty)));
    floatBits.try_emplace(f.id(), *c);
  }
  return f;
}

std::optional<APFloat> Encoder::constFloat(const Value *v) {
  const fltSemantics *sem = ieee(v->getType());
  if (!sem || isa<UndefValue>(v)) // undef is a fresh symbol per use
    return std::nullopt;
  return constFloat(value(v), v->getType());
}

std::optional<APFloat> Encoder::constFloat(Term e, Type *ty) {
  const fltSemantics *sem = ieee(ty);
  if (!sem) return std::nullopt;
  const APInt *c = nullptr;
  if (!useNative(ty)) {
    c = t.constant(e);
    if (!c && fp80NaNs.contains(e.id()))
      return APFloat::getQNaN(*sem);
  } else if (auto it = floatBits.find(e.id()); it != floatBits.end())
    c = &it->second;
  if (!c)
    return std::nullopt;
  return APFloat(*sem, *c);
}

Term Encoder::floatValue(const APFloat &f, Type *ty) {
  return fromBits(t.bv(f.bitcastToAPInt()), ty);
}

Term Encoder::folded(const APFloat &r, Type *ty) {
  if (!r.isNaN())
    return floatValue(r, ty);
  if (!useNative(ty))
    return Term();
  // The solver's NaN, whose bits are any NaN's: camada gives a term built
  // from constant bits those bits.
  const fltSemantics &sem = *ieee(ty);
  unsigned precision = APFloat::semanticsPrecision(sem);
  Term nan = t.fromSolver(s.mkNaN(false, APFloat::semanticsSizeInBits(sem) - precision,
                                  precision, camada::FPEncoding::Native));
  knownNaN(nan, ty);
  return nan;
}

static bool isNaN(const std::optional<APFloat> &c) { return c && c->isNaN(); }

// Whether x, an x86_fp80 value with its integer bit set, is a NaN.
static Term fp80NaN(Terms &t, const Term &x) {
  return t.land(t.eq(t.extract(x, 78, 64), t.bv(0x7fff, 15)),
                t.lnot(t.eq(t.extract(x, 62, 0), t.bv(0, 63))));
}

// x87's rules, as measured on hardware (#605): an operand that is not
// canonical (exponent nonzero, integer bit clear: a pseudo-NaN,
// pseudo-infinity or unnormal) makes the operation invalid; one NaN operand
// gives that NaN quieted (bit 62 set), sign and payload kept, on either
// side; of two NaNs, a quiet one wins over a signalling one, then the
// larger significand, then the positive one; an invalid operation gives the
// negative default NaN FFFF C000000000000000.
Term Encoder::x87NaN(Term a, Term b) {
  auto invalid = [&](const Term &x) {
    return t.land(t.lnot(t.eq(t.extract(x, 78, 64), t.bv(0, 15))),
                  t.eq(t.extract(x, 63, 63), t.bv(0, 1)));
  };
  Term quiet = t.bv(APInt::getOneBitSet(80, 62));
  Term qa = t.bvor(a, quiet), qb = t.bvor(b, quiet);
  Term sigA = t.extract(qa, 63, 0), sigB = t.extract(qb, 63, 0);
  Term quietA = t.extract(a, 62, 62), quietB = t.extract(b, 62, 62);
  Term takeA = t.ite(t.eq(quietA, quietB),
                     t.ite(t.eq(sigA, sigB), t.eq(t.extract(a, 79, 79), t.bv(0, 1)),
                           t.ugt(sigA, sigB)),
                     t.eq(quietA, t.bv(1, 1)));
  Term def = t.bv(APInt::getHighBitsSet(80, 18));
  Term r = t.ite(t.lor(invalid(a), invalid(b)), def,
                 t.ite(fp80NaN(t, a), t.ite(fp80NaN(t, b), t.ite(takeA, qa, qb), qa),
                       t.ite(fp80NaN(t, b), qb, def)));
  fp80NaNs.insert(r.id()); // every choice is a NaN
  return r;
}

Term Encoder::x87(Term r, Term a, Term b, Type *ty) {
  if (!ty->isX86_FP80Ty())
    return r;
  Term n = t.ite(fp80NaN(t, r), x87NaN(a, b), r);
  // A NaN operand gives a NaN, whether or not its bits are known.
  auto known = [&](const Term &x) {
    const APInt *c = t.constant(x);
    return c ? APFloat(APFloat::x87DoubleExtended(), *c).isNaN() : fp80NaNs.contains(x.id());
  };
  if (known(a) || known(b))
    fp80NaNs.insert(n.id());
  return n;
}

void Encoder::knownNaN(const Term &x, Type *ty) {
  if (ty->isX86_FP80Ty())
    fp80NaNs.insert(x.id());
  else if (useNative(ty))
    floatBits.try_emplace(x.id(), APFloat::getQNaN(*ieee(ty)).bitcastToAPInt());
}

Term Encoder::signBit(const Value *v) { return signBit(value(v), v->getType()); }

Term Encoder::signBit(Term x, Type *ty) {
  Term b = toBits(x, ty);
  unsigned w = b.width();
  return t.eq(t.extract(b, w - 1, w - 1), t.bv(1, 1));
}

camada::SMTExprRef Encoder::rm(camada::RM mode, Type *ty) {
  return s.mkRM(mode, fpEncodingOf(ty));
}

camada::SMTExprRef Encoder::roundingFor(std::optional<RoundingMode> mode, Type *ty) {
  switch (mode.value_or(RoundingMode::Dynamic)) {
  case RoundingMode::TowardZero: return rm(camada::RM::ROUND_TO_ZERO, ty);
  case RoundingMode::TowardNegative: return rm(camada::RM::ROUND_TO_MINUS_INF, ty);
  case RoundingMode::TowardPositive: return rm(camada::RM::ROUND_TO_PLUS_INF, ty);
  case RoundingMode::NearestTiesToAway: return rm(camada::RM::ROUND_TO_AWAY, ty);
  case RoundingMode::Dynamic: break;
  default: return rm(camada::RM::ROUND_TO_EVEN, ty);
  }
  if (!dynamicRounding)
    return rm(camada::RM::ROUND_TO_EVEN, ty);
  // x86 glibc's FE_ values, which models/fenv.c stores; any other value
  // rounds toward zero, as ESBMC's rounding-mode ite does.
  auto is = [&](uint64_t fe) {
    return t.solverTerm(t.eq(dynamicRounding, t.bv(fe, dynamicRounding.width())));
  };
  return s.mkIte(is(0), rm(camada::RM::ROUND_TO_EVEN, ty),
                 s.mkIte(is(0x400), rm(camada::RM::ROUND_TO_MINUS_INF, ty),
                         s.mkIte(is(0x800), rm(camada::RM::ROUND_TO_PLUS_INF, ty),
                                 rm(camada::RM::ROUND_TO_ZERO, ty))));
}

std::optional<RoundingMode> Encoder::knownRounding(std::optional<RoundingMode> mode) {
  RoundingMode m = mode.value_or(RoundingMode::Dynamic);
  if (m != RoundingMode::Dynamic)
    return m;
  if (!dynamicRounding)
    return RoundingMode::NearestTiesToEven;
  const APInt *fe = t.constant(dynamicRounding);
  if (!fe)
    return std::nullopt;
  switch (fe->getZExtValue()) { // as roundingFor's ite
  case 0: return RoundingMode::NearestTiesToEven;
  case 0x400: return RoundingMode::TowardNegative;
  case 0x800: return RoundingMode::TowardPositive;
  default: return RoundingMode::TowardZero;
  }
}

Term Encoder::integral(const Value *v, std::optional<RoundingMode> mode) {
  Type *ty = v->getType();
  Term x = value(v);
  if (auto c = constFloat(v)) {
    if (c->isNaN() && ty->isX86_FP80Ty())
      return x87NaN(x, x);
    if (std::optional<RoundingMode> known = knownRounding(mode)) {
      c->roundToIntegral(*known);
      if (Term r = folded(*c, ty))
        return r;
    }
  }
  // Symmetric rounding commutes with negation, including both signed zeros.
  // Share round(x) with round(-x). As for other native arithmetic, a
  // NaN result has unspecified bits, so this introduces no sign operation
  // to replay on its payload.
  if (useNative(ty) &&
      (mode == RoundingMode::NearestTiesToEven || mode == RoundingMode::NearestTiesToAway ||
       mode == RoundingMode::TowardZero)) {
    if (auto it = signOps.find(x.id()); it != signOps.end() && it->second.kind == SignOp::Neg) {
      auto rounded = s.mkFPToIntegral(t.solverTerm(it->second.x), roundingFor(mode, ty));
      return t.fromSolver(s.mkFPNeg(rounded));
    }
  }
  return x87(bits(s.mkFPToIntegral(fp(v), roundingFor(mode, ty)), ty), x, x, ty);
}

// x86_fp80 bits as the host's long double and back, where that is x87's
// format: the host's sqrtl (fsqrt) and fmal (glibc's) give the target's
// results, NaN bits included.
#if __LDBL_MANT_DIG__ == 64
static long double toHost(const APInt &bits) {
  long double x = 0;
  std::memcpy(&x, bits.getRawData(), 10);
  return x;
}

static APInt fromHost(long double x) {
  uint64_t w[2] = {0, 0};
  std::memcpy(w, &x, 10);
  return APInt(80, w);
}
#endif

Term Encoder::fpSqrt(const Value *v, std::optional<RoundingMode> mode) {
  // APFloat has no square root; the host's is correctly rounded to nearest,
  // for float, double and (on x87) long double, so only that mode folds.
  // x87's NaN, for a NaN or a negative operand, is the same in every mode.
  Type *ty = v->getType();
  auto c = constFloat(v);
  if (c && knownRounding(mode) == RoundingMode::NearestTiesToEven) {
    Term r;
    if (ty->isFloatTy())
      r = folded(APFloat(std::sqrt(c->convertToFloat())), ty);
    else if (ty->isDoubleTy())
      r = folded(APFloat(std::sqrt(c->convertToDouble())), ty);
#if __LDBL_MANT_DIG__ == 64
    // The bits, not c: constFloat gives any NaN for one whose bits are unknown.
    else if (const APInt *bits = ty->isX86_FP80Ty() ? t.constant(value(v)) : nullptr)
      r = fromBits(t.bv(fromHost(sqrtl(toHost(*bits)))), ty);
#endif
    if (r)
      return r;
  }
  Term x = value(v);
  if (c && ty->isX86_FP80Ty() && (c->isNaN() || (c->isNegative() && !c->isZero())))
    return x87NaN(x, x);
  return x87(bits(s.mkFPSqrt(fp(v), roundingFor(mode, ty)), ty), x, x, ty);
}

Term Encoder::fpFMA(const Value *a, const Value *b, const Value *c,
                    std::optional<RoundingMode> mode) {
  Type *ty = a->getType();
  std::optional<RoundingMode> known = knownRounding(mode);
  if (auto x = constFloat(a), y = constFloat(b), z = constFloat(c); x && y && z && known) {
    x->fusedMultiplyAdd(*y, *z, *known);
    if (Term r = folded(*x, ty))
      return r;
  }
#if __LDBL_MANT_DIG__ == 64
  // A NaN result: APFloat's bits are not x87's, so glibc's fmal gives them.
  if (ty->isX86_FP80Ty() && known) {
    const APInt *x = t.constant(value(a)), *y = t.constant(value(b)), *z = t.constant(value(c));
    if (x && y && z) {
      long double r = fmal(toHost(*x), toHost(*y), toHost(*z));
      if (std::isnan(r)) {
        Term n = fromBits(t.bv(fromHost(r)), ty);
        knownNaN(n, ty);
        return n;
      }
    }
  }
#endif
  return bits(s.mkFPFMA(fp(a), fp(b), fp(c), roundingFor(mode, ty)), ty);
}

// An llvm.experimental.constrained intrinsic, as clang emits each
// floating-point operation under -frounding-math: the operation, rounded as
// its rounding argument says, where dynamic means __vereda_rounding's value
// (setRounding). The exception-behaviour argument is ignored: Vereda keeps
// no floating-point exception flags, and no operation here traps.
bool Encoder::constrained(CallBase &c) {
  auto *op = dyn_cast<ConstrainedFPIntrinsic>(&c);
  if (!op)
    return false;
  auto arg = [&](unsigned i) { return c.getArgOperand(i); };
  Type *ty = c.getType();
  Term r;
  switch (op->getIntrinsicID()) {
  case Intrinsic::experimental_constrained_fadd:
    r = binary(Instruction::FAdd, arg(0), arg(1), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_fsub:
    r = binary(Instruction::FSub, arg(0), arg(1), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_fmul:
    r = binary(Instruction::FMul, arg(0), arg(1), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_fdiv:
    r = binary(Instruction::FDiv, arg(0), arg(1), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_frem: // exact, as fmod
    r = binary(Instruction::FRem, arg(0), arg(1));
    break;
  case Intrinsic::experimental_constrained_fma:
  case Intrinsic::experimental_constrained_fmuladd:
    r = fpFMA(arg(0), arg(1), arg(2), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_sqrt:
    r = fpSqrt(arg(0), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_rint:
  case Intrinsic::experimental_constrained_nearbyint:
    r = integral(arg(0), op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_floor:
    r = integral(arg(0), RoundingMode::TowardNegative);
    break;
  case Intrinsic::experimental_constrained_ceil:
    r = integral(arg(0), RoundingMode::TowardPositive);
    break;
  case Intrinsic::experimental_constrained_trunc:
    r = integral(arg(0), RoundingMode::TowardZero);
    break;
  case Intrinsic::experimental_constrained_round:
    r = integral(arg(0), RoundingMode::NearestTiesToAway);
    break;
  case Intrinsic::experimental_constrained_roundeven:
    r = integral(arg(0), RoundingMode::NearestTiesToEven);
    break;
  case Intrinsic::experimental_constrained_fptrunc:
    r = castTo(Instruction::FPTrunc, arg(0), ty, op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_fpext: // exact
    r = castTo(Instruction::FPExt, arg(0), ty);
    break;
  case Intrinsic::experimental_constrained_sitofp:
  case Intrinsic::experimental_constrained_uitofp:
    if (!arg(0)->getType()->isIntegerTy())
      throw Unsupported("intrinsic " + c.getCalledFunction()->getName().str());
    r = castTo(op->getIntrinsicID() == Intrinsic::experimental_constrained_sitofp
                   ? Instruction::SIToFP
                   : Instruction::UIToFP,
               arg(0), ty, op->getRoundingMode());
    break;
  case Intrinsic::experimental_constrained_fptosi: // toward zero, whatever the mode
    r = castTo(Instruction::FPToSI, arg(0), ty);
    break;
  case Intrinsic::experimental_constrained_fptoui:
    r = castTo(Instruction::FPToUI, arg(0), ty);
    break;
  case Intrinsic::experimental_constrained_fcmp:
  case Intrinsic::experimental_constrained_fcmps:
    r = fcmp(cast<ConstrainedFPCmpIntrinsic>(op)->getPredicate(), arg(0), arg(1));
    break;
  default:
    throw Unsupported("intrinsic " + c.getCalledFunction()->getName().str());
  }
  bind(&c, r);
  return true;
}

Term Encoder::fpClass(const Term &x, Type *ty, unsigned mask) {
  if (!ieee(ty))
    throw Unsupported("type " + describe(ty));
  mask &= fcAllFlags;
  // Native FP has one NaN. Normalize its two mask bits before taking
  // a complement so that selecting either still accepts every NaN.
  if (useNative(ty) && (mask & fcNan))
    mask |= fcNan;
  if (std::popcount(mask) > std::popcount(unsigned(fcAllFlags) ^ mask))
    return t.lnot(fpClass(x, ty, fcAllFlags ^ mask));
  if (!mask)
    return t.boolean(false);
  const fltSemantics &sem = *ieee(ty);
  Term r = t.boolean(false);
  // Keep each representation's sign tests lazy. A two-sign mask only
  // needs the class predicate.
  auto signedClasses = [&](auto getNeg, auto getPos) {
    return [&, getNeg, getPos](unsigned negBit, unsigned posBit, auto pred) {
      unsigned bits = mask & (negBit | posBit);
      if (!bits)
        return;
      Term p = pred();
      if (bits != (negBit | posBit))
        p = t.land(bits == negBit ? getNeg() : getPos(), p);
      r = t.lor(r, p);
    };
  };
  if (useNative(ty)) {
    // The theory has one NaN, so either NaN class means any NaN; the sign
    // of a zero is told by structural equality, which -0 and +0 fail.
    camada::SMTExprRef f = t.solverTerm(x);
    Term zero, neg, pos;
    auto getZero = [&]() -> const Term & {
      if (!zero)
        zero = fromBits(t.bv(APFloat::getZero(sem).bitcastToAPInt()), ty);
      return zero;
    };
    auto getNeg = [&]() -> const Term & {
      if (!neg)
        neg = t.fromSolver(s.mkFPLt(f, t.solverTerm(getZero())));
      return neg;
    };
    auto getPos = [&]() -> const Term & {
      if (!pos)
        pos = t.fromSolver(s.mkFPGt(f, t.solverTerm(getZero())));
      return pos;
    };
    auto addSigned = signedClasses(getNeg, getPos);
    if (mask & fcNan)
      r = t.lor(r, t.fromSolver(s.mkFPIsNaN(f)));
    addSigned(fcNegInf, fcPosInf, [&] { return t.fromSolver(s.mkFPIsInfinite(f)); });
    addSigned(fcNegNormal, fcPosNormal, [&] { return t.fromSolver(s.mkFPIsNormal(f)); });
    addSigned(fcNegSubnormal, fcPosSubnormal, [&] { return t.fromSolver(s.mkFPIsSubnormal(f)); });
    if (unsigned zeroBits = mask & fcZero) {
      if (zeroBits == fcZero)
        r = t.lor(r, t.fromSolver(s.mkFPIsZero(f)));
      else if (zeroBits == fcNegZero)
        r = t.lor(r, t.eq(x, fromBits(t.bv(APFloat::getZero(sem, true).bitcastToAPInt()), ty)));
      else
        r = t.lor(r, t.eq(x, getZero()));
    }
    return r;
  }
  Term b = ty->isX86_FP80Ty() ? fp80ToIEEE79(x) : x;
  unsigned w = b.width(), sig = APFloat::semanticsPrecision(sem) - 1;
  Term exp, top, low, noMant, neg, pos;
  auto getExp = [&]() -> const Term & {
    if (!exp)
      exp = t.extract(b, w - 2, sig);
    return exp;
  };
  auto getTop = [&]() -> const Term & {
    if (!top)
      top = t.eq(getExp(), t.bvnot(t.bv(0, w - 1 - sig)));
    return top;
  };
  auto getLow = [&]() -> const Term & {
    if (!low)
      low = t.eq(getExp(), t.bv(0, w - 1 - sig));
    return low;
  };
  // fp80ToIEEE79 has already accounted for the explicit integer bit.
  if (mask == (fcInf | fcNan))
    return getTop();
  if (mask == (fcSubnormal | fcZero))
    return getLow();
  auto getNoMant = [&]() -> const Term & {
    if (!noMant)
      noMant = t.eq(t.extract(b, sig - 1, 0), t.bv(0, sig));
    return noMant;
  };
  auto getNeg = [&]() -> const Term & {
    if (!neg)
      neg = t.eq(t.extract(b, w - 1, w - 1), t.bv(1, 1));
    return neg;
  };
  auto getPos = [&]() -> const Term & {
    if (!pos)
      pos = t.lnot(getNeg());
    return pos;
  };
  auto addSigned = signedClasses(getNeg, getPos);
  if (unsigned nanBits = mask & fcNan) {
    Term nan = t.land(getTop(), t.lnot(getNoMant()));
    if (nanBits == fcNan) {
      r = t.lor(r, nan);
    } else {
      Term quiet = t.eq(t.extract(b, sig - 1, sig - 1), t.bv(1, 1));
      r = t.lor(r, t.land(nan, nanBits == fcQNan ? quiet : t.lnot(quiet)));
    }
  }
  addSigned(fcNegInf, fcPosInf, [&] { return t.land(getTop(), getNoMant()); });
  addSigned(fcNegNormal, fcPosNormal, [&] { return t.lnot(t.lor(getTop(), getLow())); });
  addSigned(fcNegSubnormal, fcPosSubnormal, [&] { return t.land(getLow(), t.lnot(getNoMant())); });
  addSigned(fcNegZero, fcPosZero, [&] { return t.land(getLow(), getNoMant()); });
  return r;
}

// Float facts use a separate key per interpretation: the same bits can be
// viewed as different float formats under fp2bv.
static Encoder::Facts::Key floatKey(Term value, const APFloat &constant) {
  return {reinterpret_cast<uintptr_t>(value.id()),
          reinterpret_cast<uintptr_t>(&constant.getSemantics())};
}

void Encoder::learnFloat(const Term &condition, bool holds, Facts &into,
                         unsigned &splits, unsigned depth) {
  if (floatComparisons.empty()) return;
  auto it = floatComparisons.find(condition.id());
  if (it == floatComparisons.end()) {
    Term a, b;
    if (!splits || depth >= 4 || !t.alternatives(condition, holds, a, b))
      return;
    --splits;
    Facts before = into, left = before, right = before;
    t.truths(a, true, [&](const Term &x, bool h) { learnFloat(x, h, left, splits, depth + 1); });
    t.truths(b, true, [&](const Term &x, bool h) { learnFloat(x, h, right, splits, depth + 1); });
    // Only changed floating facts need joining; the other branch may retain
    // an outer bound, but a fact missing there cannot be inferred here.
    Facts::diffLeft(left, before, [&](auto k, const Fact *l, const Fact *old) {
      const Fact *r = right.find(k);
      if (l && l->floating && r && r->floating)
        if (auto both = join(*l, *r); both && (!old || *both != *old))
          into.set(k, *both);
    });
    return;
  }
  const FloatComparison &c = it->second;
  auto k = floatKey(c.value, c.constant);
  const Fact *old = into.find(k);
  if (!old && !holds && c.predicate == CmpInst::FCMP_OEQ)
    return; // One excluded value alone cannot narrow an interval.
  FloatBounds b = old && old->floating
                      ? *old->floating
                      : FloatBounds{APFloat::getInf(c.constant.getSemantics(), true),
                                    APFloat::getInf(c.constant.getSemantics())};
  auto lower = [&](bool open) {
    auto order = b.lo.compare(c.constant);
    if (order == APFloat::cmpLessThan) b.lo = c.constant, b.loOpen = open;
    else if (order == APFloat::cmpEqual) b.loOpen |= open;
  };
  auto upper = [&](bool open) {
    auto order = b.hi.compare(c.constant);
    if (order == APFloat::cmpGreaterThan) b.hi = c.constant, b.hiOpen = open;
    else if (order == APFloat::cmpEqual) b.hiOpen |= open;
  };
  if (c.predicate == CmpInst::FCMP_UNO) {
    if (holds) b.numeric = false;
    else b.nan = false;
  } else {
    if (holds)
      b.nan = false; // Negating an ordered comparison does not exclude NaN.
    switch (c.predicate) {
    case CmpInst::FCMP_OLT: holds ? upper(true) : lower(false); break;
    case CmpInst::FCMP_OLE: holds ? upper(false) : lower(true); break;
    case CmpInst::FCMP_OGT: holds ? lower(true) : upper(false); break;
    case CmpInst::FCMP_OGE: holds ? lower(false) : upper(true); break;
    case CmpInst::FCMP_OEQ:
      if (holds) {
        lower(false);
        upper(false);
      } else if (b.lo.compare(c.constant) == APFloat::cmpEqual &&
                 b.hi.compare(c.constant) == APFloat::cmpEqual) {
        b.numeric = false;
      }
      break;
    default: llvm_unreachable("float bound predicate");
    }
    auto order = b.lo.compare(b.hi);
    if (order == APFloat::cmpGreaterThan ||
        (order == APFloat::cmpEqual && (b.loOpen || b.hiOpen)))
      b.numeric = false;
  }
  if (old && old->floating && *old->floating == b)
    return;
  into.set(k, {Term(), std::nullopt, std::make_shared<FloatBounds>(std::move(b))});
}

int Encoder::decideFloat(const Term &condition) const {
  auto it = floatComparisons.find(condition.id());
  if (it == floatComparisons.end())
    return -1;
  const FloatComparison &c = it->second;
  const Fact *fact = facts.find(floatKey(c.value, c.constant));
  if (!fact || !fact->floating)
    return -1;
  const FloatBounds &b = *fact->floating;
  if (!b.numeric && !b.nan)
    return -1; // Contradictory assumptions need no arbitrary truth value here.
  if (c.predicate == CmpInst::FCMP_UNO)
    return !b.nan ? 0 : !b.numeric ? 1 : -1;
  bool yes = false, no = !b.numeric;
  if (b.numeric) {
    auto lo = b.lo.compare(c.constant), hi = b.hi.compare(c.constant);
    bool below = hi == APFloat::cmpLessThan || (hi == APFloat::cmpEqual && b.hiOpen);
    bool above = lo == APFloat::cmpGreaterThan || (lo == APFloat::cmpEqual && b.loOpen);
    switch (c.predicate) {
    case CmpInst::FCMP_OLT:
      yes = below;
      no = lo == APFloat::cmpGreaterThan || lo == APFloat::cmpEqual;
      break;
    case CmpInst::FCMP_OLE:
      yes = hi == APFloat::cmpLessThan || hi == APFloat::cmpEqual;
      no = above;
      break;
    case CmpInst::FCMP_OGT:
      yes = above;
      no = hi == APFloat::cmpLessThan || hi == APFloat::cmpEqual;
      break;
    case CmpInst::FCMP_OGE:
      yes = lo == APFloat::cmpGreaterThan || lo == APFloat::cmpEqual;
      no = below;
      break;
    case CmpInst::FCMP_OEQ:
      yes = lo == APFloat::cmpEqual && hi == APFloat::cmpEqual && !b.loOpen && !b.hiOpen;
      no = below || above;
      break;
    default: llvm_unreachable("float bound predicate");
    }
  }
  return no ? 0 : yes && !b.nan ? 1 : -1;
}

Term Encoder::fcmp(CmpInst::Predicate p, const Value *lhs, const Value *rhs) {
  if (p == CmpInst::FCMP_FALSE || p == CmpInst::FCMP_TRUE)
    return t.boolean(p == CmpInst::FCMP_TRUE);
  unsigned splits = 4;
  return fcmp(p, value(lhs), value(rhs), lhs->getType(), splits);
}

Term Encoder::fcmp(CmpInst::Predicate p, Term left, Term right, Type *ty, unsigned &splits, bool arm) {
  auto ca = constFloat(left, ty), cb = constFloat(right, ty);
  if (ca && cb)
    return t.boolean(FCmpInst::compare(*ca, *cb, p));
  if (isNaN(ca) || isNaN(cb)) // a NaN is unordered with anything
    return t.boolean(CmpInst::isUnordered(p));
  // Only small choices are explored, sharing one budget across both operands.
  Term guard, yes, no;
  bool onLeft = t.choice(left, guard, yes, no);
  bool choice = onLeft || t.choice(right, guard, yes, no);
  if (splits && choice && t.within(onLeft ? left : right, 32)) {
    --splits;
    Term a = fcmp(p, onLeft ? yes : left, onLeft ? right : yes, ty, splits, true);
    Term b = fcmp(p, onLeft ? no : left, onLeft ? right : no, ty, splits, true);
    auto under = [&](Term result, Term condition) {
      llvm::SmallVector<std::pair<Term, bool>, 8> literals;
      t.truths(condition, true, [&](const Term &x, bool holds) {
        if (literals.size() < 32) literals.emplace_back(x, holds);
      });
      auto truth = [&](const Term &x) {
        for (auto &[lit, holds] : literals)
          // Backend expression identity also recognizes separately wrapped FP
          // predicates; this is structural equality, never a solver query.
          if (*t.solverTerm(x) == *t.solverTerm(lit)) return int(holds);
        return -1;
      };
      return t.assuming(result, [](const Term &) -> std::optional<Terms::Bounds> {
        return std::nullopt;
      }, 32, truth);
    };
    a = under(a, guard);
    b = under(b, t.lnot(guard));
    // Keep the opaque comparison unless both arms settle; moving a symbolic
    // FP comparison outside the choice can make bit-blasting much slower.
    if (t.constant(a) && t.constant(b)) return t.ite(guard, a, b);
  }
  camada::SMTExprRef a = fp(left, ty), b = fp(right, ty);
  // SMT-LIB's fp.eq, fp.lt, fp.leq, fp.gt and fp.geq all return false on a
  // NaN, so ordered predicates hold directly and unordered ones are their
  // negations; only UNO, ORD, ONE and UEQ need explicit NaN checks.
  auto ordered = [&](CmpInst::Predicate pred) {
    camada::SMTExprRef raw;
    // Normalize only speculative arms for matching an existing strict-order
    // guard. A nonconstant arm is discarded, preserving the original formula.
    switch (pred) {
    case CmpInst::FCMP_OEQ: raw = s.mkFPEqual(a, b); break;
    case CmpInst::FCMP_OLT: raw = s.mkFPLt(a, b); break;
    case CmpInst::FCMP_OLE: raw = s.mkFPLe(a, b); break;
    case CmpInst::FCMP_OGT:
      raw = arm ? s.mkFPLt(b, a) : s.mkFPGt(a, b); break;
    case CmpInst::FCMP_OGE:
      raw = arm ? s.mkFPLe(b, a) : s.mkFPGe(a, b); break;
    default: llvm_unreachable("ordered float comparison");
    }
    Term r = t.fromSolver(raw);
    if ((ca || cb) && !t.constant(r))
      floatComparisons.try_emplace(r.id(), FloatComparison{
          ca ? right : left, ca ? *ca : *cb,
          ca ? CmpInst::getSwappedPredicate(pred) : pred});
    return r;
  };
  auto nan = [&](Term v, const camada::SMTExprRef &f) {
    if (auto constant = constFloat(v, ty))
      return t.boolean(constant->isNaN());
    Term r = t.fromSolver(s.mkFPIsNaN(f));
    if (!t.constant(r))
      floatComparisons.try_emplace(r.id(), FloatComparison{
          v, APFloat::getZero(ty->getFltSemantics()), CmpInst::FCMP_UNO});
    return r;
  };
  // IEEE strict self-order is false even for NaN; the other reflexive
  // predicates either have a fixed result or depend only on NaN.
  if (left == right || a.get() == b.get()) {
    switch (p) {
    case CmpInst::FCMP_OLT:
    case CmpInst::FCMP_OGT: return t.boolean(false);
    case CmpInst::FCMP_ULE:
    case CmpInst::FCMP_UGE: return t.boolean(true);
    case CmpInst::FCMP_ONE: return t.boolean(false);
    case CmpInst::FCMP_UEQ: return t.boolean(true);
    case CmpInst::FCMP_OEQ:
    case CmpInst::FCMP_OLE:
    case CmpInst::FCMP_OGE:
    case CmpInst::FCMP_ORD: return t.lnot(nan(left, a));
    case CmpInst::FCMP_UNE:
    case CmpInst::FCMP_ULT:
    case CmpInst::FCMP_UGT:
    case CmpInst::FCMP_UNO: return nan(left, a);
    default: break;
    }
  }
  switch (p) {
  case CmpInst::FCMP_OEQ: return ordered(CmpInst::FCMP_OEQ);
  case CmpInst::FCMP_OGT: return ordered(CmpInst::FCMP_OGT);
  case CmpInst::FCMP_OGE: return ordered(CmpInst::FCMP_OGE);
  case CmpInst::FCMP_OLT: return ordered(CmpInst::FCMP_OLT);
  case CmpInst::FCMP_OLE: return ordered(CmpInst::FCMP_OLE);
  case CmpInst::FCMP_UNE: return t.lnot(ordered(CmpInst::FCMP_OEQ));
  case CmpInst::FCMP_UGT: return t.lnot(ordered(CmpInst::FCMP_OLE));
  case CmpInst::FCMP_UGE: return t.lnot(ordered(CmpInst::FCMP_OLT));
  case CmpInst::FCMP_ULT: return t.lnot(ordered(CmpInst::FCMP_OGE));
  case CmpInst::FCMP_ULE: return t.lnot(ordered(CmpInst::FCMP_OGT));
  case CmpInst::FCMP_UNO:
  case CmpInst::FCMP_ORD:
  case CmpInst::FCMP_ONE:
  case CmpInst::FCMP_UEQ: {
    Term unordered = t.lor(nan(left, a), nan(right, b));
    if (p == CmpInst::FCMP_UNO)
      return unordered;
    if (p == CmpInst::FCMP_ORD)
      return t.lnot(unordered);
    Term eq = ordered(CmpInst::FCMP_OEQ);
    return p == CmpInst::FCMP_ONE ? t.land(t.lnot(unordered), t.lnot(eq))
                                  : t.lor(unordered, eq);
  }
  default:
    throw Unsupported("predicate " + std::string(CmpInst::getPredicateName(p)));
  }
}

Term Encoder::castTo(unsigned opcode, const Value *op, Type *dst,
                     std::optional<RoundingMode> mode) {
  Type *src = op->getType();
  Term a = value(op);
  switch (opcode) {
  case Instruction::FPToSI:
  case Instruction::FPToUI: { // toward zero, as C converts
    if (!dst->isIntegerTy())
      throw Unsupported("cast " + describe(dst));
    unsigned to = dst->getIntegerBitWidth();
    // In range only: out of it (or NaN, infinite) the encoding gives the
    // solver's value, not APFloat's.
    if (auto c = constFloat(op)) {
      APSInt r(to, opcode == Instruction::FPToUI);
      bool exact;
      if (!(c->convertToInteger(r, APFloat::rmTowardZero, &exact) & APFloat::opInvalidOp))
        return to == 1 ? t.boolean(r[0]) : t.bv(r);
    }
    auto x = fp(op);
    Term r = t.fromSolver(t.floatingPoint(
        opcode == Instruction::FPToSI ? Terms::FPOp::ToSigned : Terms::FPOp::ToUnsigned,
        {x}, opcode == Instruction::FPToSI ? s.mkFPToSBV(x, to) : s.mkFPToUBV(x, to)));
    return to == 1 ? t.eq(r, t.bv(1, 1)) : r;
  }
  case Instruction::SIToFP:
  case Instruction::UIToFP: {
    const auto *sem = ieee(dst);
    bool signedInput = opcode == Instruction::SIToFP;
    if (src->isIntegerTy(1)) {
      if (!sem)
        throw Unsupported("type " + describe(dst));
      return t.ite(a, floatValue(APFloat::getOne(*sem, signedInput), dst),
                   floatValue(APFloat::getZero(*sem), dst));
    }
    if (auto known = knownRounding(mode); sem && known) {
      auto convert = [&](const APInt &c) {
        APFloat r(*sem);
        r.convertFromAPInt(c, signedInput, *known);
        return floatValue(r, dst);
      };
      if (const APInt *c = t.constant(a))
        return convert(*c);
      Term guard, yes, no;
      if (t.choice(a, guard, yes, no) && t.constant(yes) && t.constant(no))
        return t.ite(guard, convert(*t.constant(yes)), convert(*t.constant(no)));
    }
    camada::SMTExprRef x = t.solverTerm(a);
    auto rounding = roundingFor(mode, dst);
    return bits(t.floatingPoint(
        opcode == Instruction::SIToFP ? Terms::FPOp::FromSigned : Terms::FPOp::FromUnsigned,
        {x, rounding}, opcode == Instruction::SIToFP
            ? s.mkSBVToFP(x, fpSort(dst), rounding)
            : s.mkUBVToFP(x, fpSort(dst), rounding)), dst);
  }
  case Instruction::FPExt:
  case Instruction::FPTrunc: {
    // x87 loads a float or double NaN quieted, its payload at the top of the
    // significand; its bits are known only outside the solver's theory.
    if (dst->isX86_FP80Ty() && (src->isFloatTy() || src->isDoubleTy()) && !useNative(src))
      if (const APInt *c = t.constant(a); c && APFloat(*ieee(src), *c).isNaN()) {
        unsigned frac = APFloat::semanticsPrecision(*ieee(src)) - 1;
        APInt r = c->trunc(frac).zext(80).shl(63 - frac);
        r.setBits(62, 79); // quiet bit, integer bit, exponent all ones
        r.setBitVal(79, c->isSignBitSet());
        return t.bv(r);
      }
    auto c = constFloat(op);
    if (std::optional<RoundingMode> known = knownRounding(mode); c && ieee(dst) && known) {
      APFloat v = *c;
      bool loses;
      v.convert(*ieee(dst), *known, &loses);
      if (Term r = folded(v, dst))
        return r;
    }
    Term r;
    if (useNative(src) != useNative(dst))
      // Converting between a native FP format and a BV-encoded one (x86_fp80 /
      // bfloat): do the conversion in camada's BV FP encoding so both sides
      // share one encoding, with the rounding mode in that encoding too.
      r = fromBVFloat(s.mkFPToFP(bvFloat(a, src), fpSort(dst, camada::FPEncoding::BV),
                                 roundingFor(mode, useNative(src) ? dst : src)),
                      dst);
    else {
      auto x = fp(op), rounding = roundingFor(mode, dst);
      r = bits(t.floatingPoint(Terms::FPOp::Convert, {x, rounding},
                              s.mkFPToFP(x, fpSort(dst), rounding)), dst);
    }
    // A NaN that did not fold (a native one widened to x86_fp80) keeps the
    // encoding's bits, but is known to be a NaN.
    if (isNaN(c))
      knownNaN(r, dst);
    return r;
  }
  default:
    break;
  }
  // A bitcast to or from a vector keeps the bits, lane 0 lowest, as memory
  // lays them out on a little-endian target.
  if (opcode == Instruction::BitCast && (src->isVectorTy() || dst->isVectorTy())) {
    unsigned width = packedWidth(src);
    if (!width || width != packedWidth(dst))
      throw Unsupported("cast bitcast from " + describe(op));
    Term bits = src->isVectorTy() ? a : toField(a, src);
    return dst->isVectorTy() ? bits : fromField(bits, dst);
  }

  // A bitcast between a float and an integer, or another float, of the same
  // width keeps the bits.
  if (opcode == Instruction::BitCast && !src->isPointerTy() &&
      (ieee(src) || ieee(dst)) && src->getPrimitiveSizeInBits() == dst->getPrimitiveSizeInBits() &&
      (ieee(src) || src->isIntegerTy()) && (ieee(dst) || dst->isIntegerTy()))
    return fromBits(toBits(a, src), dst);
  switch (opcode) {
  case Instruction::PtrToInt:
  case Instruction::PtrToAddr: // a ptrtoint that does not expose the pointer
    return dst->isIntegerTy(1) ? toBool(resize(mem.integerAddress(a), 1, false))
                               : resize(mem.integerAddress(a), dst->getIntegerBitWidth(), false);
  case Instruction::IntToPtr:
    return mem.fromProgramAddress(resize(a, mem.pointerBits(), false));
  case Instruction::BitCast:
    if (src->isPointerTy() && dst->isPointerTy())
      return a;
    break;
  default:
    break;
  }
  if (!src->isIntegerTy() || !dst->isIntegerTy())
    throw Unsupported("cast " + std::string(Instruction::getOpcodeName(opcode)) + " from " +
                      describe(op));
  unsigned from = src->getIntegerBitWidth(), to = dst->getIntegerBitWidth();
  switch (opcode) {
  case Instruction::ZExt:
    return from == 1 ? fromBool(a, to) : t.zext(a, to - from);
  case Instruction::SExt:
    return from == 1 ? t.ite(a, t.bvnot(t.bv(0, to)), t.bv(0, to))
                     : t.sext(a, to - from);
  case Instruction::Trunc: {
    Term r = t.extract(a, to - 1, 0);
    return to == 1 ? t.eq(r, t.bv(1, 1)) : r;
  }
  default:
    throw Unsupported("cast " + std::string(Instruction::getOpcodeName(opcode)));
  }
}

Term Encoder::toBool(Term bv) {
  return t.lnot(t.eq(bv, t.bv(0, bv.width())));
}

Term Encoder::fromBool(Term b, unsigned width) {
  return t.ite(b, t.bv(1, width), t.bv(0, width));
}

Term Encoder::isTrue(const Value *v) {
  if (ieee(v->getType())) { // nonzero, as C reads a scalar: NaN is true
    if (auto c = constFloat(v))
      return t.boolean(!c->isZero());
    Type *ty = v->getType();
    Term bits = value(v);
    if (useNative(ty))
      return t.lnot(t.fromSolver(s.mkFPIsZero(t.solverTerm(bits))));
    // Both signed zeros have all non-sign bits clear. In x87 the explicit
    // integer bit also distinguishes pseudo-denormals from zero.
    return toBool(t.extract(bits, bits.width() - 2, 0));
  }
  Term t = value(v);
  return v->getType()->isIntegerTy(1) ? t : toBool(t);
}

Term Encoder::binary(unsigned opcode, const Value *lhs, const Value *rhs,
                     std::optional<RoundingMode> mode) {
  if (lhs->getType()->isFloatingPointTy()) {
    Type *ty = lhs->getType();
    auto x = constFloat(lhs), y = constFloat(rhs);
    if (x && y) {
      // Without a known mode only a NaN result folds: it is the same in
      // every mode.
      std::optional<RoundingMode> known = knownRounding(mode);
      RoundingMode m = known.value_or(RoundingMode::NearestTiesToEven);
      switch (opcode) {
      case Instruction::FAdd: x->add(*y, m); break;
      case Instruction::FSub: x->subtract(*y, m); break;
      case Instruction::FMul: x->multiply(*y, m); break;
      case Instruction::FDiv: x->divide(*y, m); break;
      case Instruction::FRem: x->mod(*y); break; // exact, truncating as fmod
      }
      if (known || x->isNaN())
        if (Term r = folded(*x, ty))
          return r;
      if (ty->isX86_FP80Ty() && (known || x->isNaN()))
        return x87NaN(value(lhs), value(rhs));
    } else if (useNative(ty) && (isNaN(x) || isNaN(y))) { // NaN in, NaN out
      return folded(x ? *x : *y, ty);
    }
    camada::SMTExprRef a = fp(lhs), b = fp(rhs), even = rm(camada::RM::ROUND_TO_EVEN, ty);
    Term result;
    switch (opcode) {
    case Instruction::FAdd:
    case Instruction::FSub: result = fpBinary(opcode, value(lhs), value(rhs), ty, mode); break;
    case Instruction::FMul:
    case Instruction::FDiv: {
      auto rounding = roundingFor(mode, ty);
      bool divide = opcode == Instruction::FDiv;
      // Keep unit products as native multiplication. Replacing them with
      // an explicit NaN choice adds a branch to every dependent operation.
      // A normal exact reciprocal changes division to one rounded product.
      if (divide && useNative(ty) && !x && y) {
        APFloat inv(*ieee(ty));
        if (y->getExactInverse(&inv)) {
          b = fp(floatValue(inv, ty), ty);
          divide = false;
        }
      }
      // Zero and unit factors need no significand multiplication. Keep
      // the exact operation for signed zero, infinities and NaNs without
      // introducing a function application and its classification axioms.
      auto simple = [](const std::optional<APFloat> &f) {
        return f && (f->isZero() || f->isExactlyValue(1.0) || f->isExactlyValue(-1.0));
      };
      auto exact = divide ? s.mkFPDiv(a, b, rounding) : s.mkFPMul(a, b, rounding);
      if (!divide && (simple(x) || simple(y)))
        result = bits(exact, ty);
      else
        result = bits(t.floatingPoint(divide ? Terms::FPOp::Div : Terms::FPOp::Mul,
                                      {a, b, rounding}, exact), ty);
      break;
    }
    case Instruction::FRem: {
      // fp.rem is IEEE remainder, whose quotient rounds to nearest; frem is
      // C's fmod, whose quotient truncates. They differ where the remainder
      // is nonzero and its sign is not x's: fmod's is then the remainder
      // moved by |y| towards x's sign, an exact sum as fmod's result is
      // representable.
      // Natively, Bitwuzla's fp.rem and this adjustment are slow on
      // unconstrained operands (#445), so both are computed in camada's
      // bit-vector encoding, as ESBMC does fp.rem.
      bool bv = useNative(ty);
      camada::SMTExprRef x = bv ? bvFloat(value(lhs), ty) : a;
      camada::SMTExprRef y = bv ? bvFloat(value(rhs), ty) : b;
      camada::SMTExprRef e =
          bv ? s.mkRM(camada::RM::ROUND_TO_EVEN, camada::FPEncoding::BV) : even;
      camada::SMTExprRef r = s.mkFPRem(x, y), absY = s.mkFPAbs(y);
      camada::SMTExprRef zero =
          bv ? bvFloat(fromBits(t.bv(0, ty->getPrimitiveSizeInBits()), ty), ty)
             : fp(ConstantFP::getZero(ty));
      camada::SMTExprRef xNeg = s.mkFPLt(x, zero);
      camada::SMTExprRef fix =
          s.mkAnd(s.mkNot(s.mkFPIsZero(r)), s.mkXor(xNeg, s.mkFPLt(r, zero)));
      camada::SMTExprRef signedY = s.mkIte(xNeg, s.mkFPNeg(absY), absY);
      camada::SMTExprRef res = s.mkIte(fix, s.mkFPAdd(r, signedY, e), r);
      result = bv ? fromBVFloat(res, ty) : bits(res, ty);
      break;
    }
    default: throw Unsupported(std::string("instruction ") + Instruction::getOpcodeName(opcode));
    }
    return x87(result, value(lhs), value(rhs), ty);
  }
  bool isBool = lhs->getType()->isIntegerTy(1);
  Term a = value(lhs), b = value(rhs);
  switch (opcode) {
  case Instruction::And: return isBool ? t.land(a, b) : t.bvand(a, b);
  case Instruction::Or:  return isBool ? t.lor(a, b) : t.bvor(a, b);
  case Instruction::Xor: return isBool ? t.lxor(a, b) : t.bvxor(a, b);
  default: break;
  }
  if (isBool) {
    // Addition and subtraction coincide modulo two.
    if (opcode == Instruction::Add || opcode == Instruction::Sub)
      return t.lxor(a, b);
    if (opcode == Instruction::Mul)
      return t.land(a, b);
    a = fromBool(a, 1);
    b = fromBool(b, 1);
  }
  Term r;
  switch (opcode) {
  case Instruction::Add:  r = t.add(a, b); break;
  case Instruction::Sub:  r = t.sub(a, b); break;
  case Instruction::Mul:  r = t.mul(a, b); break;
  case Instruction::UDiv: r = t.udiv(a, b); break;
  case Instruction::SDiv: r = t.sdiv(a, b); break;
  case Instruction::URem: r = t.urem(a, b); break;
  case Instruction::SRem: r = t.srem(a, b); break;
  case Instruction::Shl:  r = t.shl(a, b); break;
  case Instruction::LShr: r = t.lshr(a, b); break;
  case Instruction::AShr: r = t.ashr(a, b); break;
  default: throw Unsupported(std::string("instruction ") + Instruction::getOpcodeName(opcode));
  }
  return isBool ? toBool(r) : r;
}

void Encoder::encode(Instruction &inst) {
  Term r;
  if (isa<BinaryOperator>(inst)) {
    unsigned opcode = inst.getOpcode();
    if (auto *op = dyn_cast<PossiblyDisjointInst>(&inst);
        op && op->isDisjoint() && !inst.getType()->isIntegerTy(1)) {
      const DataLayout &dl = inst.getModule()->getDataLayout();
      KnownBits a = computeKnownBits(inst.getOperand(0), dl);
      KnownBits b = computeKnownBits(inst.getOperand(1), dl);
      // Do not trust the poison-producing flag: independently prove that
      // no bit can be set in both operands. Then OR is exactly addition,
      // exposing base-plus-offset addresses to the ordinary pointer fold.
      if ((a.Zero | b.Zero).isAllOnes())
        opcode = Instruction::Add;
    }
    r = binary(opcode, inst.getOperand(0), inst.getOperand(1));
  } else if (inst.getOpcode() == Instruction::FNeg) { // flips the sign bit, NaN or not
    Term a = value(inst.getOperand(0));
    auto c = constFloat(inst.getOperand(0));
    if (c && !c->isNaN())
      r = floatValue(-*c, inst.getType());
    else if (useNative(inst.getType()) && ieee(inst.getType())) {
      r = t.fromSolver(s.mkFPNeg(t.solverTerm(a)));
      signOps.try_emplace(r.id(), SignOp{SignOp::Neg, a, Term()});
    } else
      r = t.bvxor(a, t.bv(APInt::getSignMask(a.width())));
    if (isNaN(c))
      knownNaN(r, inst.getType());
  } else if (auto *fc = dyn_cast<FCmpInst>(&inst)) {
    r = fcmp(fc->getPredicate(), fc->getOperand(0), fc->getOperand(1));
  } else if (auto *cmp = dyn_cast<ICmpInst>(&inst)) {
    Term a = value(cmp->getOperand(0)), b = value(cmp->getOperand(1));
    // Pointers are equal as Memory::equal says; ordered comparison
    // compares addresses.
    if (cmp->getOperand(0)->getType()->isPointerTy()) {
      if (cmp->isEquality()) {
        r = mem.equal(a, b);
        if (cmp->getPredicate() == CmpInst::ICMP_NE)
          r = t.lnot(r);
        bind(&inst, assuming(r));
        return;
      }
      if (!cmp->isSigned() && mem.offsetsPreserveOrder(a, b)) {
        a = mem.offset(a);
        b = mem.offset(b);
      } else {
        a = mem.address(a);
        b = mem.address(b);
      }
    }
    // A distance of at least c + 1 bytes exceeds the constant c.
    auto exceeds = [&](Term d, Term c) {
      const APInt *k = t.constant(c);
      return k && !k->isMaxValue() && mem.separatedBy(d, t.bv(*k + 1));
    };
    bool isBool = cmp->getOperand(0)->getType()->isIntegerTy(1);
    if (isBool && !cmp->isEquality()) {
      // Signed i1 orders true (-1) before false. Normalize to unsigned
      // less-than or less-than-or-equal by exchanging the operands.
      auto pred = cmp->getPredicate();
      bool greater = pred == CmpInst::ICMP_UGT || pred == CmpInst::ICMP_UGE ||
                     pred == CmpInst::ICMP_SGT || pred == CmpInst::ICMP_SGE;
      if (greater != cmp->isSigned())
        std::swap(a, b);
      r = cmp->isStrictPredicate() ? t.land(t.lnot(a), b) : t.lor(t.lnot(a), b);
    } else switch (cmp->getPredicate()) {
    case CmpInst::ICMP_EQ:  r = t.eq(a, b); break;
    case CmpInst::ICMP_NE:  r = t.lnot(t.eq(a, b)); break;
    case CmpInst::ICMP_UGT:
      r = mem.separatedBy(b, a) ? t.boolean(false)
          : exceeds(a, b)       ? t.boolean(true)
                                : t.ugt(a, b);
      break;
    case CmpInst::ICMP_UGE:
      r = mem.separatedBy(a, b) ? t.boolean(true)
          : exceeds(b, a)       ? t.boolean(false)
                                : t.uge(a, b);
      break;
    case CmpInst::ICMP_ULT:
      r = mem.separatedBy(a, b) ? t.boolean(false)
          : exceeds(b, a)       ? t.boolean(true)
                                : t.ult(a, b);
      break;
    case CmpInst::ICMP_ULE:
      r = mem.separatedBy(b, a) ? t.boolean(true)
          : exceeds(a, b)       ? t.boolean(false)
                                : t.ule(a, b);
      break;
    case CmpInst::ICMP_SGT: r = t.sgt(a, b); break;
    case CmpInst::ICMP_SGE: r = t.sge(a, b); break;
    case CmpInst::ICMP_SLT: r = t.slt(a, b); break;
    case CmpInst::ICMP_SLE: r = t.sle(a, b); break;
    default: throw Unsupported("predicate " + std::string(cmp->getPredicateName(cmp->getPredicate())));
    }
  } else if (auto *sel = dyn_cast<SelectInst>(&inst)) {
    r = t.ite(value(sel->getCondition()), value(sel->getTrueValue()),
                value(sel->getFalseValue()));
  } else if (auto *c = dyn_cast<CastInst>(&inst)) {
    r = castTo(c->getOpcode(), c->getOperand(0), c->getDestTy());
  } else if (auto *g = dyn_cast<GetElementPtrInst>(&inst)) {
    r = gep(*llvm::cast<GEPOperator>(g));
  } else if (isa<FreezeInst>(inst)) {
    r = value(inst.getOperand(0));
  } else if (isa<ExtractElementInst>(inst) || isa<InsertElementInst>(inst)) {
    // Constant indexes only: the scalarizer turns variable ones into selects.
    Value *vec = inst.getOperand(0);
    unsigned w = vectorElementWidth(vec->getType());
    auto *index = dyn_cast<ConstantInt>(inst.getOperand(isa<ExtractElementInst>(inst) ? 1 : 2));
    unsigned n = w ? cast<FixedVectorType>(vec->getType())->getNumElements() : 0;
    if (!w || !index || index->getZExtValue() >= n)
      throw Unsupported("instruction " + describe(&inst));
    unsigned low = w * index->getZExtValue();
    Term v = value(vec);
    Type *elem = cast<FixedVectorType>(vec->getType())->getElementType();
    if (isa<ExtractElementInst>(inst)) {
      r = fromField(t.extract(v, low + w - 1, low), elem);
    } else {
      r = replaceBits(v, low, toField(value(inst.getOperand(1)), elem));
    }
  } else if (isa<ExtractValueInst>(inst) || isa<InsertValueInst>(inst)) {
    // The field's bits within the packed struct, at its indices.
    Value *agg = inst.getOperand(0);
    if (!agg->getType()->isStructTy() || !packedWidth(agg->getType()))
      throw Unsupported("instruction " + describe(&inst));
    auto *ev = dyn_cast<ExtractValueInst>(&inst);
    ArrayRef<unsigned> indices =
        ev ? ev->getIndices() : cast<InsertValueInst>(inst).getIndices();
    Type *field = agg->getType();
    unsigned low = 0;
    for (unsigned i : indices) { // a packed type holds no arrays
      auto *st = cast<StructType>(field);
      for (unsigned j = 0; j < i; ++j)
        low += packedWidth(st->getElementType(j));
      field = st->getElementType(i);
    }
    if (ev)
      r = fromField(t.extract(value(agg), low + packedWidth(field) - 1, low), field);
    else
      r = replaceBits(value(agg), low, toField(value(inst.getOperand(1)), field));
  } else {
    throw Unsupported(std::string("instruction ") + inst.getOpcodeName());
  }
  // Every value as the path sees it: what its branches bound settles
  // comparisons and ites inside it (Terms::assuming).
  bind(&inst, assuming(r));
}

bool Encoder::fpIntrinsic(CallBase &c) {
  Intrinsic::ID id = c.getCalledFunction()->getIntrinsicID();
  auto arg = [&](unsigned i) { return c.getArgOperand(i); };
  Term r;
  switch (id) {
  case Intrinsic::fabs:
  case Intrinsic::copysign: { // operations on the sign, NaN or not
    Term a = value(arg(0));
    if (useNative(arg(0)->getType()) && ieee(arg(0)->getType())) {
      auto c = constFloat(arg(0));
      if (c && !c->isNaN()) {
        r = floatValue(abs(*c), arg(0)->getType());
        if (id == Intrinsic::copysign) { // a constant sign folds the ite
          r = t.ite(signBit(arg(1)), floatValue(-abs(*c), arg(0)->getType()), r);
          signOps.try_emplace(r.id(), SignOp{SignOp::Copy, a, value(arg(1))});
        }
        break;
      }
      r = t.fromSolver(s.mkFPAbs(t.solverTerm(a)));
      signOps.try_emplace(r.id(), SignOp{SignOp::Abs, a, Term()});
      if (id == Intrinsic::copysign) {
        Term neg = t.fromSolver(s.mkFPNeg(t.solverTerm(r)));
        signOps.try_emplace(neg.id(), SignOp{SignOp::Neg, r, Term()});
        r = t.ite(signBit(arg(1)), neg, r);
        signOps.try_emplace(r.id(), SignOp{SignOp::Copy, a, value(arg(1))});
      }
      if (isNaN(c))
        knownNaN(r, arg(0)->getType());
      break;
    }
    Term sign = t.bv(APInt::getSignMask(a.width()));
    r = t.bvand(a, t.bvnot(sign));
    if (id == Intrinsic::copysign)
      r = t.bvor(r, t.bvand(value(arg(1)), sign));
    if (isNaN(constFloat(arg(0))))
      knownNaN(r, arg(0)->getType());
    break;
  }
  case Intrinsic::sqrt: r = fpSqrt(arg(0), RoundingMode::NearestTiesToEven); break;
  case Intrinsic::fma:
  case Intrinsic::fmuladd: // fused: one rounding, which fmuladd allows
    r = fpFMA(arg(0), arg(1), arg(2), RoundingMode::NearestTiesToEven);
    break;
  case Intrinsic::floor: r = integral(arg(0), RoundingMode::TowardNegative); break;
  case Intrinsic::ceil: r = integral(arg(0), RoundingMode::TowardPositive); break;
  case Intrinsic::trunc: r = integral(arg(0), RoundingMode::TowardZero); break;
  case Intrinsic::round: r = integral(arg(0), RoundingMode::NearestTiesToAway); break;
  case Intrinsic::rint: // outside the constrained intrinsics, the default mode
  case Intrinsic::nearbyint:
  case Intrinsic::roundeven: r = integral(arg(0), RoundingMode::NearestTiesToEven); break;
  case Intrinsic::minnum:
  case Intrinsic::maxnum:
    r = fpMinMax(id, value(arg(0)), value(arg(1)), arg(0)->getType(), c.hasNoSignedZeros());
    break;
  case Intrinsic::minimum:
  case Intrinsic::maximum:
  case Intrinsic::minimumnum:
  case Intrinsic::maximumnum:
    r = fpMinMax(id, value(arg(0)), value(arg(1)), arg(0)->getType());
    break;
  case Intrinsic::modf: { // {fraction, integral part}, both with x's sign
    // C17 F.10.3.12: an infinity's fraction is a zero, and a NaN gives NaN
    // twice. x - trunc(x) is exact, but +0 where it is zero, so the sign
    // is x's bit.
    Type *ty = arg(0)->getType();
    Term whole = integral(arg(0), RoundingMode::TowardZero);
    Term frac = t.ite(t.fromSolver(s.mkFPIsInfinite(fp(arg(0)))),
                      floatValue(APFloat::getZero(*ieee(ty)), ty),
                      fpBinary(Instruction::FSub, value(arg(0)), whole, ty));
    Term sign = t.bv(APInt::getSignMask(packedWidth(ty)));
    frac = fromBits(t.bvor(t.bvand(toBits(frac, ty), t.bvnot(sign)),
                           t.bvand(toBits(value(arg(0)), ty), sign)),
                    ty);
    r = t.concat(toField(whole, ty), toField(frac, ty));
    break;
  }
  case Intrinsic::fptosi_sat:
  case Intrinsic::fptoui_sat: { // LangRef: NaN 0, saturating, else toward zero
    if (!c.getType()->isIntegerTy())
      return false;
    bool sign = id == Intrinsic::fptosi_sat;
    unsigned w = c.getType()->getIntegerBitWidth();
    APInt min = sign ? APInt::getSignedMinValue(w) : APInt::getMinValue(w);
    APInt max = sign ? APInt::getSignedMaxValue(w) : APInt::getMaxValue(w);
    // Truncation leaves x below min iff x <= min - 1, above max iff
    // x >= max + 1. Rounding each bound outward keeps the comparison exact
    // (an infinity where the bound overflows the format).
    Type *ty = arg(0)->getType();
    auto bound = [&](const APInt &v, bool below, RoundingMode mode) {
      APInt wide = sign ? v.sext(w + 2) : v.zext(w + 2);
      APFloat f(ty->getFltSemantics());
      f.convertFromAPInt(below ? wide - 1 : wide + 1, true, mode);
      return ConstantFP::get(ty, f);
    };
    auto result = [&](const APInt &v) { return w == 1 ? t.boolean(v[0]) : t.bv(v); };
    r = t.ite(fcmp(CmpInst::FCMP_UNO, arg(0), arg(0)), result(APInt(w, 0)),
              t.ite(fcmp(CmpInst::FCMP_OLE, arg(0), bound(min, true, RoundingMode::TowardNegative)),
                    result(min),
                    t.ite(fcmp(CmpInst::FCMP_OGE, arg(0),
                               bound(max, false, RoundingMode::TowardPositive)),
                          result(max),
                          castTo(sign ? Instruction::FPToSI : Instruction::FPToUI, arg(0),
                                 c.getType()))));
    break;
  }
  case Intrinsic::is_fpclass: {
    // Natively either NaN class is any NaN, as fpClass has it; with fp2bv
    // fpClass reads the constant's bits and folds. An x86_fp80 NaN whose
    // bits are not known folds where the mask has both NaN classes or none.
    unsigned mask = cast<ConstantInt>(arg(1))->getZExtValue(), nanMask = mask & fcNan;
    auto c = constFloat(arg(0));
    if (c && useNative(arg(0)->getType())) {
      r = t.boolean(mask & (c->isNaN() ? fcNan : c->classify()));
      break;
    }
    if (isNaN(c) && !t.constant(value(arg(0))) && (nanMask == 0 || nanMask == fcNan)) {
      r = t.boolean(nanMask);
      break;
    }
    r = fpClass(value(arg(0)), arg(0)->getType(), mask);
    break;
  }
  default:
    return false;
  }
  bind(&c, r);
  return true;
}

bool Encoder::intrinsic(CallBase &c) {
  Function *f = c.getCalledFunction();
  if (fpIntrinsic(c) || constrained(c))
    return true;
  // What InstCombine could not fold, the back end lowers to "unknown", as
  // LowerConstantIntrinsics does: objectsize -1 (0 for its minimum), and
  // is.constant false.
  if (f->getIntrinsicID() == Intrinsic::objectsize) {
    bool min = cast<ConstantInt>(c.getArgOperand(1))->isOne();
    unsigned w = c.getType()->getIntegerBitWidth();
    bind(&c, min ? t.bv(0, w) : t.bvnot(t.bv(0, w)));
    return true;
  }
  if (f->getIntrinsicID() == Intrinsic::is_constant) {
    bind(&c, t.boolean(false));
    return true;
  }
  if (f->getIntrinsicID() == Intrinsic::ctlz || f->getIntrinsicID() == Intrinsic::cttz) {
    if (!c.getType()->isIntegerTy())
      return false;
    unsigned w = c.getType()->getIntegerBitWidth();
    Term a = value(c.getArgOperand(0));
    if (w == 1)
      a = fromBool(a, 1);
    Term r = t.countZeros(a, f->getIntrinsicID() == Intrinsic::ctlz);
    if (w == 1)
      r = toBool(r);
    // An unchecked poison-producing zero remains unconstrained. Avoid
    // allocating a choice when a nonzero input rules it out.
    if (cast<ConstantInt>(c.getArgOperand(1))->isOne()) {
      auto range = t.range(a);
      if (!range || !range->lo) {
        Term zero = assuming(t.eq(a, t.bv(0, w)));
        if (!t.isFalse(zero))
          r = t.ite(zero, fresh(c.getType(), "count_zero"), r);
      }
    }
    bind(&c, r);
    return true;
  }
  if (f->getIntrinsicID() == Intrinsic::ptrmask && c.getType()->isPointerTy()) {
    bind(&c, mem.mask(value(c.getArgOperand(0)),
                      resize(value(c.getArgOperand(1)), mem.pointerBits(), false)));
    return true;
  }
  if (f->getIntrinsicID() == Intrinsic::bswap) { // the low byte goes highest
    Term a = value(c.getArgOperand(0)), r = t.extract(a, 7, 0);
    for (unsigned lo = 8; lo < a.width(); lo += 8)
      r = t.concat(r, t.extract(a, lo + 7, lo));
    bind(&c, r);
    return true;
  }
  if (f->getIntrinsicID() == Intrinsic::ctpop) {
    if (!c.getType()->isIntegerTy())
      return false;
    unsigned w = c.getType()->getIntegerBitWidth();
    Term a = value(c.getArgOperand(0));
    if (w == 1) {
      bind(&c, a);
      return true;
    }
    if (const APInt *v = t.constant(a)) {
      bind(&c, t.bv(APInt(w, v->popcount())));
      return true;
    }
    // Pairwise adder tree: each level widens by 1 bit, so no sum overflows
    // and the final width is 1 + ceil(log2(w)) <= w for all w >= 2.
    SmallVector<Term, 64> cur;
    cur.reserve(w);
    for (unsigned i = 0; i < w; ++i)
      cur.push_back(t.extract(a, i, i));
    while (cur.size() > 1) {
      SmallVector<Term, 32> next;
      next.reserve((cur.size() + 1) / 2);
      for (size_t i = 0; i + 1 < cur.size(); i += 2)
        next.push_back(t.add(t.zext(cur[i], 1), t.zext(cur[i + 1], 1)));
      if (cur.size() % 2 == 1)
        next.push_back(t.zext(cur.back(), 1));
      cur = std::move(next);
    }
    Term r = cur[0];
    if (r.width() < w)
      r = t.zext(r, w - r.width());
    bind(&c, r);
    return true;
  }
  if (f->getIntrinsicID() == Intrinsic::bitreverse) {
    if (!c.getType()->isIntegerTy())
      return false;
    unsigned w = c.getType()->getIntegerBitWidth();
    Term a = value(c.getArgOperand(0));
    if (w == 1) {
      bind(&c, a);
      return true;
    }
    if (const APInt *v = t.constant(a)) {
      bind(&c, t.bv(v->reverseBits()));
      return true;
    }
    Term r = t.extract(a, 0, 0);
    for (unsigned i = 1; i < w; ++i)
      r = t.concat(r, t.extract(a, i, i));
    bind(&c, r);
    return true;
  }
  // Funnel shifts, as LangRef defines them: shift the concatenation a:b by
  // the amount modulo N and keep the high (fshl) or low (fshr) N bits. The
  // 2N-bit shift never reaches 2N, so an amount of 0 gives a or b unshifted.
  if (f->getIntrinsicID() == Intrinsic::fshl || f->getIntrinsicID() == Intrinsic::fshr) {
    Term a = value(c.getArgOperand(0)), b = value(c.getArgOperand(1));
    unsigned n = a.width();
    Term by = t.zext(t.urem(value(c.getArgOperand(2)), t.bv(n, n)), n);
    bind(&c, f->getIntrinsicID() == Intrinsic::fshl
                 ? t.extract(t.shl(t.concat(a, b), by), 2 * n - 1, n)
                 : t.extract(t.lshr(t.concat(a, b), by), n - 1, 0));
    return true;
  }
  // x86's add with carry: {carry out, a + b + carry in}, any nonzero carry
  // in counting as 1, as the back end's add of 0xff to it sets the flag.
  if (f->getIntrinsicID() == Intrinsic::x86_addcarry_32 ||
      f->getIntrinsicID() == Intrinsic::x86_addcarry_64) {
    Term a = value(c.getArgOperand(1)), b = value(c.getArgOperand(2));
    unsigned n = a.width();
    Term in = t.ite(t.eq(value(c.getArgOperand(0)), t.bv(0, 8)), t.bv(0, n + 1), t.bv(1, n + 1));
    Term sum = t.add(t.add(t.zext(a, 1), t.zext(b, 1)), in);
    bind(&c, t.concat(t.extract(sum, n - 1, 0), t.zext(t.extract(sum, n, n), 7)));
    return true;
  }
  Term (Terms::*op)(const Term &, const Term &) = nullptr;
  Term (Terms::*less)(const Term &, const Term &) = &Terms::slt;
  switch (f->getIntrinsicID()) { // InstCombine's min, max and three-way compare
  case Intrinsic::umin:
  case Intrinsic::umax: less = &Terms::ult; [[fallthrough]];
  case Intrinsic::smin:
  case Intrinsic::smax: {
    Term a = value(c.getArgOperand(0)), b = value(c.getArgOperand(1));
    bool min = f->getIntrinsicID() == Intrinsic::umin || f->getIntrinsicID() == Intrinsic::smin;
    bind(&c, t.ite(assuming((t.*less)(a, b)), min ? a : b, min ? b : a));
    return true;
  }
  case Intrinsic::ucmp: less = &Terms::ult; [[fallthrough]];
  case Intrinsic::scmp: { // -1, 0 or 1, in the call's own width
    Term a = value(c.getArgOperand(0)), b = value(c.getArgOperand(1));
    unsigned w = c.getType()->getIntegerBitWidth();
    bind(&c, t.ite(assuming((t.*less)(a, b)), t.bv(-1, w),
                   t.ite(assuming((t.*less)(b, a)), t.bv(1, w), t.bv(0, w))));
    return true;
  }
  case Intrinsic::abs: { // the least value wraps to itself, poison or not, as nsw does
    Term a = value(c.getArgOperand(0)), zero = t.bv(0, a.width());
    bind(&c, t.ite(assuming(t.slt(a, zero)), t.sub(zero, a), a));
    return true;
  }
  case Intrinsic::uadd_sat:
  case Intrinsic::usub_sat:
  case Intrinsic::sadd_sat:
  case Intrinsic::ssub_sat: { // LangRef: clamped to the type's range
    Term a = value(c.getArgOperand(0)), b = value(c.getArgOperand(1));
    unsigned w = a.width();
    Intrinsic::ID id = f->getIntrinsicID();
    bool add = id == Intrinsic::uadd_sat || id == Intrinsic::sadd_sat;
    Term exact = add ? t.add(a, b) : t.sub(a, b);
    if (id == Intrinsic::uadd_sat || id == Intrinsic::usub_sat) {
      bind(&c, t.ite(assuming(add ? t.uaddo(a, b) : t.ult(a, b)),
                     t.bv(add ? APInt::getMaxValue(w) : APInt::getZero(w)), exact));
    } else { // overflow goes past the bound on a's side of zero
      Term past = t.ite(t.slt(a, t.bv(0, w)), t.bv(APInt::getSignedMinValue(w)),
                        t.bv(APInt::getSignedMaxValue(w)));
      bind(&c, t.ite(assuming(add ? t.saddo(a, b) : t.ssubo(a, b)), past, exact));
    }
    return true;
  }
  default: break;
  }
  Term (Terms::*overflow)(const Term &, const Term &) = nullptr;
  switch (f->getIntrinsicID()) {
  case Intrinsic::sadd_with_overflow: op = &Terms::add; overflow = &Terms::saddo; break;
  case Intrinsic::uadd_with_overflow: op = &Terms::add; overflow = &Terms::uaddo; break;
  case Intrinsic::ssub_with_overflow: op = &Terms::sub; overflow = &Terms::ssubo; break;
  case Intrinsic::usub_with_overflow: op = &Terms::sub; overflow = &Terms::usubo; break;
  case Intrinsic::smul_with_overflow: op = &Terms::mul; overflow = &Terms::smulo; break;
  case Intrinsic::umul_with_overflow: op = &Terms::mul; overflow = &Terms::umulo; break;
  default: return false;
  }
  Term a = value(c.getArgOperand(0)), b = value(c.getArgOperand(1));
  // {result, overflow bit}: the overflow bit packs above the result.
  Term flag = (t.*overflow)(a, b);
  // Even before the first branch, operand ranges can rule out overflow.
  // assuming() skips its path walk when there are no facts.
  if (!facts.size() && t.decide(flag, {}) == 0)
    flag = t.boolean(false);
  bind(&c, t.concat(fromBool(assuming(flag), 1), (t.*op)(a, b)));
  return true;
}

} // namespace vereda::encode
