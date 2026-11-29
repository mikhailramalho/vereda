#include "encode/terms.h"

#include <algorithm>
#include <numeric>
#include <llvm/ADT/Hashing.h>

using llvm::APInt;

namespace vereda::encode {

using Ref = Terms::Ref;

static const APInt False(1, 0), True(1, 1);

Terms::Terms(camada::SMTSolver &s) : s(s), bools{Ref(s.mkBool(false)), Ref(s.mkBool(true))} {}

uint32_t Terms::hashKey(const Key &k) {
  return static_cast<uint32_t>(
      llvm::hash_combine(static_cast<uint8_t>(k.op), k.a, k.b, k.c, k.x, k.y));
}

Ref Terms::memoFind(const Key &k) const {
  if (memoBuckets.empty())
    return {};
  uint32_t h = hashKey(k);
  size_t mask = memoBuckets.size() - 1;
  for (size_t i = h & mask;; i = (i + 1) & mask) {
    const MemoBucket &b = memoBuckets[i];
    if (b.idx == MemoBucket::Empty)
      return {};
    if (b.hash == h && matches(entries[b.idx].n, k))
      return entries[b.idx].self;
  }
}

void Terms::memoGrow() {
  size_t newSize = memoBuckets.empty() ? 64 : memoBuckets.size() * 2;
  std::vector<MemoBucket> next(newSize);
  size_t mask = newSize - 1;
  for (const MemoBucket &b : memoBuckets) {
    if (b.idx == MemoBucket::Empty)
      continue;
    size_t i = b.hash & mask;
    while (next[i].idx != MemoBucket::Empty)
      i = (i + 1) & mask;
    next[i] = b;
  }
  memoBuckets.swap(next);
}

void Terms::memoInsert(uint32_t idx, uint32_t h) {
  if ((memoCount + 1) * 3 >= memoBuckets.size() * 2)
    memoGrow();
  size_t mask = memoBuckets.size() - 1;
  size_t i = h & mask;
  while (memoBuckets[i].idx != MemoBucket::Empty)
    i = (i + 1) & mask;
  memoBuckets[i] = {idx, h};
  ++memoCount;
}

const APInt *Terms::constant(const Ref &e) const {
  if (const Term::Constant *c = e.entry())
    return &c->value;
  return isTrue(e) ? &True : isFalse(e) ? &False : nullptr;
}

const Terms::Node *Terms::node(const Ref &e) const {
  if (!e || e.entry())
    return nullptr;
  auto it = nodes.find(e.id());
  return it == nodes.end() ? nullptr : &entries[it->second].n;
}

Ref Terms::bv(const APInt &v) {
  auto [it, fresh] = bvs.try_emplace(v);
  if (fresh)
    it->second = &constants.emplace_back(Term::Constant{v, {}});
  return Ref(it->second);
}

Ref Terms::boolean(bool b) { return bools[b]; }

camada::SMTExprRef Terms::solverTerm(const Ref &e) {
  const Term::Constant *c = e.entry();
  if (!c)
    return e.ref();
  if (!c->term) {
    // Up to 64 bits, camada hands the value to the solver as an integer;
    // a string of digits would be parsed back, twice in Bitwuzla.
    const APInt &v = c->value;
    unsigned w = v.getBitWidth();
    if (w <= 64) {
      c->term = s.mkBVFromDec(static_cast<int64_t>(v.getZExtValue()), w);
    } else {
      std::string bits(w, '0');
      for (unsigned i = 0; i < w; ++i)
        if (v[i])
          bits[w - 1 - i] = '1';
      c->term = s.mkBVFromBin(bits, w);
    }
    if (!walkDone)
      made.try_emplace(c->term.get(), e);
  }
  return c->term;
}

void Terms::releaseWalkTables() {
  decltype(entries)().swap(entries);
  decltype(memoBuckets)().swap(memoBuckets);
  memoCount = 0;
  decltype(nodes)().swap(nodes);
  decltype(symbols)().swap(symbols);
  decltype(firstShapes)().swap(firstShapes);
  decltype(bvs)().swap(bvs);
  decltype(made)().swap(made);
  decltype(implied)().swap(implied);
  decltype(arith)().swap(arith);
  decltype(filled)().swap(filled);
  decltype(constArrays)().swap(constArrays);
  decltype(lambdas)().swap(lambdas);
  decltype(under)().swap(under);
  decltype(constrained)().swap(constrained);
  decltype(reduced)().swap(reduced);
  decltype(selects)().swap(selects);
  decltype(scratch)().swap(scratch);
  decltype(sscratch)().swap(sscratch);
  decltype(bounds)().swap(bounds);
  decltype(ranges)().swap(ranges);
  decltype(sranges)().swap(sranges);
  decltype(zeroBits)().swap(zeroBits);
  decltype(freeOf)().swap(freeOf);
  walkDone = true;
}

Ref Terms::fromSolver(const camada::SMTExprRef &e) const {
  if (!e)
    return {};
  auto it = made.find(e.get());
  return it == made.end() ? Ref(e) : it->second;
}

bool Terms::entails(const Ref &guard, const Ref &lit) {
  static constexpr size_t MaxImplied = 1 << 16;
  if (implied.size() >= MaxImplied)
    implied.clear();
  unsigned budget = 512;
  return entails(guard, lit, 0, budget);
}

bool Terms::entails(const Ref &guard, const Ref &lit, unsigned depth, unsigned &budget) {
  if (guard == lit || isTrue(lit) || isFalse(guard))
    return true;
  const Node *n = node(guard);
  // Deep or wide guards give up, which only loses a fold.
  if (!n || (n->op != Op::And && n->op != Op::Or) || depth > 1000)
    return false;
  if (auto it = implied.find({guard.id(), lit.id()}); it != implied.end())
    return it->second;
  if (!budget)
    return false;
  --budget;
  Ref a = n->a, b = n->b;
  bool r = n->op == Op::And ? entails(a, lit, depth + 1, budget) || entails(b, lit, depth + 1, budget)
                            : entails(a, lit, depth + 1, budget) && entails(b, lit, depth + 1, budget);
  if (r || budget)
    implied[{guard.id(), lit.id()}] = r;
  return r;
}

void Terms::equalities(const Ref &cond, bool holds,
                       llvm::function_ref<void(const Ref &, const Ref &)> f) {
  literals(cond, holds, [&](const Node &n, bool h) {
    if (n.op != Op::Eq || !h || !n.a.isBV())
      return;
    Ref x = n.a, c = n.b;
    if (constant(x))
      std::swap(x, c);
    if (constant(x))
      return;
    f(x, c);
    // Through extensions, while the constant is one they can give.
    for (const Node *e; constant(c) && (e = node(x)) &&
                        (e->op == Op::ZExt || e->op == Op::SExt);) {
      const APInt &v = *constant(c);
      unsigned w = e->a.width();
      if (e->op == Op::ZExt ? !v.isIntN(w) : !v.isSignedIntN(w))
        return;
      x = e->a;
      c = bv(v.trunc(w));
      f(x, c);
    }
  });
}

bool Terms::within(const Ref &e, unsigned cap) const {
  llvm::SmallVector<Ref, 16> work{e};
  llvm::DenseSet<const void *> seen;
  while (!work.empty()) {
    Ref x = work.pop_back_val();
    if (!seen.insert(x.id()).second)
      continue;
    if (seen.size() > cap)
      return false;
    if (const Node *n = node(x))
      for (const Ref &op : {n->a, n->b, n->c})
        if (op)
          work.push_back(op);
  }
  return true;
}

void Terms::literals(const Ref &cond, bool holds,
                     llvm::function_ref<void(const Node &, bool)> f) const {
  // Breadth first, each term with each sign once: a subterm shared by
  // several paths costs one node of the budget, and the sides of an and
  // share the budget instead of the left one using it all.
  llvm::SmallVector<std::pair<Ref, bool>, 16> queue;
  llvm::DenseSet<std::pair<const void *, unsigned>> seen;
  auto push = [&](const Ref &x, bool h) {
    if (seen.insert({x.id(), h}).second)
      queue.emplace_back(x, h);
  };
  push(cond, holds);
  unsigned budget = 64;
  for (size_t i = 0; i < queue.size() && budget; ++i) {
    auto [x, h] = queue[i];
    const Node *n = node(x);
    if (!n)
      continue;
    --budget;
    switch (n->op) {
    case Op::Not: push(n->a, !h); break;
    case Op::And:
    case Op::Or:
      if ((n->op == Op::And) == h) { // both sides hold, or both fail
        push(n->a, h);
        push(n->b, h);
      }
      break;
    case Op::Ite: // a Bool ite with a constant arm: a && b, a || b
      if (constant(n->b) && constant(n->b)->isZero() == h) {
        push(n->a, false);
        push(n->c, h);
      } else if (constant(n->c) && constant(n->c)->isZero() == h) {
        push(n->a, true);
        push(n->b, h);
      }
      break;
    default: f(*n, h); break;
    }
  }
}

Ref Terms::past(const Ref &g, const Ref &p) const {
  const Node *n = node(g);
  return n && n->op == Op::And && n->a == p ? n->b : g;
}

bool Terms::split(const Ref &e, Ref &c, Ref &x, Ref &y) const {
  return choice(e, c, x, y) && constant(x) && constant(y);
}

bool Terms::choice(const Ref &e, Ref &c, Ref &x, Ref &y) const {
  const Node *n = node(e);
  if (!n || n->op != Op::Ite)
    return false;
  c = n->a;
  x = n->b;
  y = n->c;
  return true;
}

bool Terms::stored(const Ref &e, Ref &a, Ref &i, Ref &v) const {
  const Node *n = node(e);
  if (!n || n->op != Op::Store)
    return false;
  a = n->a;
  i = n->b;
  v = n->c;
  return true;
}

Ref Terms::filledWith(const Ref &e) const {
  auto it = filled.find(e.id());
  return it == filled.end() ? Ref() : it->second.second;
}

Ref Terms::make(Node n) {
  Key k{n.op, n.a.id(), n.b.id(), n.c.id(), n.op == Op::Store ? 0 : n.x, n.y};
  uint32_t h = hashKey(k);
  if (!memoBuckets.empty()) {
    size_t mask = memoBuckets.size() - 1;
    for (size_t i = h & mask;; i = (i + 1) & mask) {
      const MemoBucket &b = memoBuckets[i];
      if (b.idx == MemoBucket::Empty)
        break;
      if (b.hash == h && matches(entries[b.idx].n, k))
        return entries[b.idx].self;
    }
  }
  Ref r(build(n));
  // Constant stores cache a parent entry; this metadata is not part of the key.
  if (n.op == Op::Store && constant(n.b)) {
    auto it = nodes.find(n.a.id());
    n.x = it == nodes.end() ? 0 : it->second + 1;
  }
  if (!lambdas.empty() && (n.op == Op::Store || n.op == Op::Ite)) {
    llvm::SmallVector<Ref, 4> kids;
    auto add = [&](const Ref &array) {
      if (lambdas.count(array.id())) {
        if (!llvm::is_contained(kids, array))
          kids.push_back(array);
      } else if (auto it = under.find(array.id()); it != under.end()) {
        for (const Ref &child : it->second)
          if (!llvm::is_contained(kids, child))
            kids.push_back(child);
      }
    };
    if (n.op == Op::Store)
      add(n.a);
    else
      add(n.b), add(n.c);
    if (kids.size() > 2)
      kids = {n.b, n.c};
    if (!kids.empty())
      under.try_emplace(r.id(), kids.begin(), kids.end());
  }
  uint32_t idx = static_cast<uint32_t>(entries.size());
  entries.push_back(Entry{std::move(n), r});
  memoInsert(idx, h);
  nodes.try_emplace(r.id(), idx);
  return r;
}

camada::SMTExprRef Terms::build(const Node &n) {
  camada::SMTExprRef a = solverTerm(n.a), b = solverTerm(n.b), c = solverTerm(n.c);
  switch (n.op) {
  case Op::Add: return s.mkBVAdd(a, b);
  case Op::Sub: return s.mkBVSub(a, b);
  case Op::Mul:
    // A product's constant is last (chain): by -1 is a negation, by a power
    // of two a shift, as the program likely wrote them.
    if (const APInt *k = constant(n.b); k) {
      if (k->isAllOnes())
        return s.mkBVNeg(a);
      if (k->isPowerOf2())
        return s.mkBVShl(a, solverTerm(bv(k->logBase2(), k->getBitWidth())));
    }
    return s.mkBVMul(a, b);
  case Op::UDiv:
    if (const APInt *k = constant(n.b); k && k->isPowerOf2())
      return s.mkBVLshr(a, solverTerm(bv(k->logBase2(), k->getBitWidth())));
    return s.mkBVUDiv(a, b);
  case Op::SDiv: return s.mkBVSDiv(a, b);
  case Op::URem: return s.mkBVURem(a, b);
  case Op::SRem: return s.mkBVSRem(a, b);
  case Op::Shl: return s.mkBVShl(a, b);
  case Op::LShr: return s.mkBVLshr(a, b);
  case Op::AShr: return s.mkBVAshr(a, b);
  case Op::BVAnd: return s.mkBVAnd(a, b);
  case Op::BVOr: return s.mkBVOr(a, b);
  case Op::BVXor: return s.mkBVXor(a, b);
  case Op::BVNot: return s.mkBVNot(a);
  case Op::Concat: return s.mkBVConcat(a, b);
  case Op::Extract: return s.mkBVExtract(n.x, n.y, a);
  case Op::ZExt: return s.mkBVZeroExt(a, n.x);
  case Op::SExt: return s.mkBVSignExt(a, n.x);
  case Op::Eq: return s.mkEqual(a, b);
  case Op::Ult: return s.mkBVUlt(a, b);
  case Op::Ule: return s.mkBVUle(a, b);
  case Op::Slt: return s.mkBVSlt(a, b);
  case Op::Sle: return s.mkBVSle(a, b);
  case Op::And: return s.mkAnd(a, b);
  case Op::Or: return s.mkOr(a, b);
  case Op::Xor: return s.mkXor(a, b);
  case Op::Not: return s.mkNot(a);
  case Op::Ite: return s.mkIte(a, b, c);
  case Op::UAddO: return s.mkBVUAddOverflow(a, b);
  case Op::SAddO: return s.mkBVSAddOverflow(a, b);
  case Op::USubO: return s.mkBVUSubOverflow(a, b);
  case Op::SSubO: return s.mkBVSSubOverflow(a, b);
  case Op::UMulO: return s.mkBVUMulOverflow(a, b);
  case Op::SMulO: return s.mkBVSMulOverflow(a, b);
  case Op::Select: return s.mkArraySelect(a, b);
  case Op::Store: return s.mkArrayStore(a, b, c);
  }
  llvm_unreachable("unknown op");
}

// Binary bitvector operations fold when both sides are constant.
#define FOLD2(fn)                                                                    \
  const APInt *ca = constant(a), *cb = constant(b);                                  \
  if (ca && cb)                                                                      \
    return fn;

Ref Terms::add(const Ref &a, const Ref &b) {
  FOLD2(bv(*ca + *cb))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return add(x, y); }))
    return r;
  if (cb && cb->isZero()) return a;
  if (ca && ca->isZero()) return b;
  return linear({{a, APInt(a.width(), 1)}, {b, APInt(a.width(), 1)}},
                [&] { return make({Op::Add, a, b}); });
}

// Where e comes in the order normal forms sort operands in: symbols, then
// nodes, each as made during the walk, so the same on every run (ids are
// addresses); a term made outside the walk sorts last.
std::pair<unsigned, uint32_t> Terms::rank(const Ref &e) const {
  if (constant(e))
    return {3, 0};
  if (auto it = symbols.find(e.id()); it != symbols.end())
    return {0, it->second};
  if (auto it = nodes.find(e.id()); it != nodes.end())
    return {1, it->second};
  return {2, 0};
}

// Equal terms are one term, the first built (#535). Every commutative
// operation is keyed by its operands up to order and grouping (a sum by its
// linear form); a term whose key was built before is that term, so equal
// arithmetic written in two orders folds, as an equality of them does. One
// whose key is new keeps the shape it was built in, as the program, SCEV or
// the walker wrote it: the solver's time on some formulas swings several
// times over with no more than the order of commutative operands (#536), so
// shapes change only where the normal form drops operands (a cancellation,
// merged constants or coefficients), and there it is written in rank order,
// constant last.
Ref Terms::shaped(std::vector<uint64_t> key, llvm::function_ref<Ref()> build) {
  auto it = firstShapes.find(key);
  if (it != firstShapes.end())
    return it->second;
  Ref r = build();
  firstShapes.try_emplace(std::move(key), r);
  return r;
}

static void appendWords(std::vector<uint64_t> &key, const APInt &v) {
  key.push_back(v.getBitWidth());
  key.insert(key.end(), v.getRawData(), v.getRawData() + v.getNumWords());
}
static uint64_t keyOf(const Ref &e) { return reinterpret_cast<uintptr_t>(e.id()); }

// The factors of a product: constants multiplied into k, the others appended
// to out (a Mul chain up to MaxOperands deep).
void Terms::factors(const Ref &e, APInt &k, llvm::SmallVectorImpl<Ref> &out) {
  llvm::SmallVector<Ref, 8> work{e};
  unsigned expanded = 0;
  while (!work.empty()) {
    Ref x = work.pop_back_val();
    if (const APInt *c = constant(x)) {
      k *= *c;
      continue;
    }
    const Node *n = node(x);
    if (n && n->op == Op::Mul && ++expanded < MaxOperands) {
      work.push_back(n->b);
      work.push_back(n->a);
      continue;
    }
    out.push_back(x);
  }
}

// a op b for Mul, BVAnd, BVOr or BVXor (see shaped): the chain flattened, its
// constants folded, and/or dropping repeats and xor pairs. A constant times
// a sum is keyed as the sum distributed.
Ref Terms::chain(Op op, const Ref &a, const Ref &b) {
  unsigned w = a.width();
  APInt k = op == Op::Mul ? APInt(w, 1) : op == Op::BVAnd ? APInt::getAllOnes(w) : APInt(w, 0);
  const APInt identity = k;
  auto original = [&] { return make({op, a, b}); };
  llvm::SmallVector<Ref, MaxOperands> rest, work{b, a};
  unsigned raw = 0;
  while (!work.empty()) {
    Ref e = work.pop_back_val();
    if (const APInt *c = constant(e)) {
      switch (op) {
      case Op::Mul: k *= *c; break;
      case Op::BVAnd: k &= *c; break;
      case Op::BVOr: k |= *c; break;
      default: k ^= *c; break;
      }
      ++raw;
      continue;
    }
    const Node *n = node(e);
    if (n && n->op == op && rest.size() + work.size() + 2 <= MaxOperands) {
      work.push_back(n->b);
      work.push_back(n->a);
    } else {
      rest.push_back(e);
      ++raw;
    }
  }
  if (((op == Op::Mul || op == Op::BVAnd) && k.isZero()) || (op == Op::BVOr && k.isAllOnes()))
    return bv(k);
  if (op == Op::Mul && rest.size() == 1 && !k.isOne())
    if (const Node *n = node(rest[0]); n && (n->op == Op::Add || n->op == Op::Sub))
      return linear({{rest[0], k}}, [&] { return make({Op::Mul, rest[0], bv(k)}); });
  std::sort(rest.begin(), rest.end(),
            [](const Ref &x, const Ref &y) { return keyOf(x) < keyOf(y); });
  if (op == Op::BVAnd || op == Op::BVOr) {
    rest.erase(std::unique(rest.begin(), rest.end()), rest.end());
  } else if (op == Op::BVXor) {
    llvm::SmallVector<Ref, MaxOperands> odd;
    for (const Ref &e : rest)
      if (!odd.empty() && odd.back() == e)
        odd.pop_back();
      else
        odd.push_back(e);
    rest = std::move(odd);
  }
  if (rest.empty())
    return bv(k);
  std::vector<uint64_t> key{uint64_t(op)};
  appendWords(key, k);
  for (const Ref &e : rest)
    key.push_back(keyOf(e));
  // Products always take the normal form: a solver proves a bitvector
  // product commutative only by bit-blasting it, and products are few, so
  // their order changes little else (#536).
  if (op != Op::Mul && rest.size() + (k != identity) == raw)
    return shaped(std::move(key), original);
  return shaped(std::move(key), [&] {
    std::stable_sort(rest.begin(), rest.end(),
                     [&](const Ref &x, const Ref &y) { return rank(x) < rank(y); });
    Ref r = rest[0];
    for (size_t i = 1; i < rest.size(); ++i)
      r = make({op, r, rest[i]});
    return k != identity ? make({op, r, bv(k)}) : r;
  });
}

// The sum of each term times its coefficient (see shaped), keyed as a linear
// form: Add and Sub chains (up to MaxOperands deep) and products read back
// as terms and coefficients, equal terms merged (x + 2x is 3x, x - x is 0).
// Where that drops operands the result is written with the positive terms
// first, in rank order, then the negative ones subtracted, then the
// constant: (p1 + p2) - n1 - n2 + c, Sub nodes that range, zero-bit and
// overlap reasoning read and the solver gets as they are.
Ref Terms::linear(llvm::SmallVector<std::pair<Ref, APInt>, 2> work,
                  llvm::function_ref<Ref()> original) {
  unsigned w = work[0].first.width();
  APInt k(w, 0);
  struct Part {
    llvm::SmallVector<Ref, 4> factors; // sorted by key; their product is the term
    APInt coef;
  };
  llvm::SmallVector<Part, MaxOperands> parts;
  unsigned raw = 0, symbolic = 0, expanded = 0;
  while (!work.empty()) {
    auto [e, coef] = work.pop_back_val();
    if (const APInt *c = constant(e)) {
      k += coef * *c;
      ++raw;
      continue;
    }
    const Node *n = node(e);
    if (n && (n->op == Op::Add || n->op == Op::Sub) && ++expanded < MaxOperands) {
      work.push_back({n->b, n->op == Op::Sub ? -coef : coef});
      work.push_back({n->a, coef});
      continue;
    }
    APInt m(w, 1);
    llvm::SmallVector<Ref, 4> fs;
    if (n && n->op == Op::Mul)
      factors(e, m, fs);
    else
      fs.push_back(e);
    if (fs.size() == 1 && !m.isOne() && ++expanded < MaxOperands)
      if (const Node *s = node(fs[0]); s && (s->op == Op::Add || s->op == Op::Sub)) {
        work.push_back({fs[0], coef * m});
        continue;
      }
    ++raw;
    if (fs.empty()) {
      k += coef * m;
      continue;
    }
    std::sort(fs.begin(), fs.end(), [](const Ref &x, const Ref &y) { return keyOf(x) < keyOf(y); });
    ++symbolic;
    parts.push_back({std::move(fs), coef * m});
  }
  auto less = [](const Part &x, const Part &y) {
    return std::lexicographical_compare(x.factors.begin(), x.factors.end(), y.factors.begin(),
                                        y.factors.end(), [](const Ref &p, const Ref &q) {
                                          return keyOf(p) < keyOf(q);
                                        });
  };
  std::sort(parts.begin(), parts.end(), less);
  llvm::SmallVector<Part, MaxOperands> merged;
  for (Part &p : parts) {
    if (!merged.empty() && merged.back().factors == p.factors)
      merged.back().coef += p.coef;
    else
      merged.push_back(std::move(p));
  }
  llvm::erase_if(merged, [](const Part &p) { return p.coef.isZero(); });
  if (merged.empty())
    return bv(k);
  std::vector<uint64_t> key{uint64_t(Op::Add)};
  appendWords(key, k);
  for (const Part &p : merged) {
    key.push_back(p.factors.size());
    for (const Ref &f : p.factors)
      key.push_back(keyOf(f));
    appendWords(key, p.coef);
  }
  // The key already combines constants. Keep a compound sum's solver shape
  // unless symbolic summands merge or cancel; reassociation alone can hurt SAT.
  if (merged.size() + !k.isZero() == raw ||
      ((merged.size() > 1 || !k.isZero()) && merged.size() == symbolic))
    return shaped(std::move(key), original);
  return shaped(std::move(key), [&] {
    auto term = [&](const Part &p, const APInt &c) {
      Ref t = p.factors[0];
      for (size_t i = 1; i < p.factors.size(); ++i)
        t = mul(t, p.factors[i]);
      return c.isOne() ? t : mul(t, bv(c));
    };
    std::stable_sort(merged.begin(), merged.end(), [&](const Part &x, const Part &y) {
      return rank(x.factors[0]) < rank(y.factors[0]);
    });
    llvm::SmallVector<Ref, MaxOperands> plus, minus;
    for (const Part &p : merged) {
      if (p.coef.isNegative() && !p.coef.isMinSignedValue())
        minus.push_back(term(p, -p.coef));
      else
        plus.push_back(term(p, p.coef));
    }
    Ref r = plus.empty() ? bv(k) : plus[0];
    for (size_t i = 1; i < plus.size(); ++i)
      r = make({Op::Add, r, plus[i]});
    for (const Ref &m : minus)
      r = make({Op::Sub, r, m});
    if (!plus.empty() && !k.isZero())
      r = make({Op::Add, r, bv(k)});
    return r;
  });
}

// a op b for a commutative op of two operands (see shaped).
Ref Terms::ordered(Op op, const Ref &a, const Ref &b) {
  return shaped({uint64_t(op), std::min(keyOf(a), keyOf(b)), std::max(keyOf(a), keyOf(b))},
                [&] { return make({op, a, b}); });
}

Ref Terms::sub(const Ref &a, const Ref &b) {
  FOLD2(bv(*ca - *cb))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return sub(x, y); }))
    return r;
  if (cb && cb->isZero()) return a;
  if (a == b) return bv(0, a.width());
  return linear({{a, APInt(a.width(), 1)}, {b, APInt::getAllOnes(a.width())}},
                [&] { return make({Op::Sub, a, b}); });
}

bool Terms::isAdd(const Ref &e, Ref &a, Ref &b) const {
  const Node *n = node(e);
  if (!n || n->op != Op::Add)
    return false;
  a = n->a, b = n->b;
  return true;
}

bool Terms::isSub(const Ref &e, Ref &a, Ref &b) const {
  const Node *n = node(e);
  if (!n || n->op != Op::Sub)
    return false;
  a = n->a, b = n->b;
  return true;
}

bool Terms::sumChoice(const Ref &e, Ref &c, Ref &x, Ref &y, unsigned depth) {
  if (choice(e, c, x, y)) return true;
  if (depth >= 8) return false;
  if (const Node *n = node(e); n && n->op == Op::Add) {
    if (sumChoice(n->a, c, x, y, depth + 1)) {
      x = add(x, n->b);
      y = add(y, n->b);
      return true;
    }
    if (sumChoice(n->b, c, x, y, depth + 1)) {
      x = add(n->a, x);
      y = add(n->a, y);
      return true;
    }
  }
  return false;
}

Ref Terms::mul(const Ref &a, const Ref &b) {
  FOLD2(bv(*ca * *cb))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return mul(x, y); }))
    return r;
  if ((ca && ca->isZero()) || (cb && cb->isZero())) return bv(0, a.width());
  if (cb && cb->isOne()) return a;
  if (ca && ca->isOne()) return b;
  return chain(Op::Mul, a, b);
}

// Division by zero is left to the solver, whose semantics differ from APInt's.
Ref Terms::udiv(const Ref &a, const Ref &b) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca && cb && !cb->isZero()) return bv(ca->udiv(*cb));
  if (cb && cb->isOne()) return a;
  // x / c1 / c2 is x / (c1 c2), and 0 when c1 c2 is past every x.
  if (const Node *n = node(a); n && n->op == Op::UDiv && cb && !cb->isZero())
    if (const APInt *c = constant(n->b); c && !c->isZero()) {
      bool overflow;
      APInt k = c->umul_ov(*cb, overflow);
      return overflow ? bv(0, a.width()) : udiv(n->a, bv(k));
    }
  // x * c / c is x when x * c does not wrap.
  if (const Node *n = node(a); n && n->op == Op::Mul && cb && !cb->isZero() && range(a))
    if (const APInt *c = constant(n->b); c && *c == *cb)
      return n->a;
  return make({Op::UDiv, a, b});
}
Ref Terms::sdiv(const Ref &a, const Ref &b) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca && cb && !cb->isZero()) return bv(ca->sdiv(*cb));
  if (cb && cb->isOne()) return a;
  // x / c1 / c2 is x / (c1 c2) for positive divisors whose product fits;
  // not for a negative one, as INT_MIN / -1 wraps.
  if (const Node *n = node(a); n && n->op == Op::SDiv && cb && cb->isStrictlyPositive())
    if (const APInt *c = constant(n->b); c && c->isStrictlyPositive()) {
      bool overflow;
      APInt k = c->smul_ov(*cb, overflow);
      if (!overflow)
        return sdiv(n->a, bv(k));
    }
  return make({Op::SDiv, a, b});
}
Ref Terms::urem(const Ref &a, const Ref &b) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca && cb && !cb->isZero()) return bv(ca->urem(*cb));
  if (const Node *n = node(a); n && n->op == Op::Mul && cb && !cb->isZero() && range(a))
    if (const APInt *c = constant(n->b); c && *c == *cb)
      return bv(0, a.width());
  // x % c1 % c2 is x % c2 when c2 divides c1.
  if (const Node *n = node(a); n && n->op == Op::URem && cb && !cb->isZero())
    if (const APInt *c = constant(n->b); c && !c->isZero() && c->urem(*cb).isZero())
      return urem(n->a, b);
  return make({Op::URem, a, b});
}
Ref Terms::srem(const Ref &a, const Ref &b) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca && cb && !cb->isZero()) return bv(ca->srem(*cb));
  // x % c1 % c2 is x % c2 when c2 divides c1, both positive: each result has
  // x's sign and the same residue.
  if (const Node *n = node(a); n && n->op == Op::SRem && cb && cb->isStrictlyPositive())
    if (const APInt *c = constant(n->b); c && c->isStrictlyPositive() && c->srem(*cb).isZero())
      return srem(n->a, b);
  return make({Op::SRem, a, b});
}

// APInt caps the shift amount at the width, which matches SMT-LIB.
Ref Terms::shl(const Ref &a, const Ref &b) {
  FOLD2(bv(ca->shl(*cb)))
  if (cb && cb->isZero()) return a;
  // x << c is the product x 2^c (the solver gets the shift back, build).
  if (cb) return cb->uge(a.width()) ? bv(0, a.width()) : mul(a, bv(APInt::getOneBitSet(a.width(), cb->getZExtValue())));
  return make({Op::Shl, a, b});
}
Ref Terms::lshr(const Ref &a, const Ref &b) {
  FOLD2(bv(ca->lshr(*cb)))
  if (cb && cb->isZero()) return a;
  // x >> c is the quotient x / 2^c (the solver gets the shift back, build).
  if (cb) return cb->uge(a.width()) ? bv(0, a.width()) : udiv(a, bv(APInt::getOneBitSet(a.width(), cb->getZExtValue())));
  return make({Op::LShr, a, b});
}
Ref Terms::ashr(const Ref &a, const Ref &b) {
  FOLD2(bv(ca->ashr(*cb)))
  if (cb && cb->isZero()) return a;
  return make({Op::AShr, a, b});
}

Ref Terms::bvand(const Ref &a, const Ref &b) {
  FOLD2(bv(*ca & *cb))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return bvand(x, y); }))
    return r;
  if ((ca && ca->isZero()) || (cb && cb->isZero())) return bv(0, a.width());
  if (cb && cb->isAllOnes()) return a;
  if (ca && ca->isAllOnes()) return b;
  if (a == b) return a;
  return chain(Op::BVAnd, a, b);
}
Ref Terms::bvor(const Ref &a, const Ref &b) {
  FOLD2(bv(*ca | *cb))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return bvor(x, y); }))
    return r;
  if (cb && cb->isZero()) return a;
  if (ca && ca->isZero()) return b;
  if (a == b) return a;
  return chain(Op::BVOr, a, b);
}
Ref Terms::bvxor(const Ref &a, const Ref &b) {
  FOLD2(bv(*ca ^ *cb))
  if (cb && cb->isZero()) return a;
  if (ca && ca->isZero()) return b;
  if (a == b) return bv(0, a.width());
  return chain(Op::BVXor, a, b);
}
Ref Terms::bvnot(const Ref &a) {
  if (const APInt *ca = constant(a)) return bv(~*ca);
  if (const Node *n = node(a); n && n->op == Op::BVNot) return n->a;
  return make({Op::BVNot, a});
}

Ref Terms::concat(const Ref &hi, const Ref &lo) {
  const APInt *ch = constant(hi), *cl = constant(lo);
  if (ch && cl) return bv(ch->concat(*cl));
  if (Ref r = lift(hi, lo, [this](const Ref &x, const Ref &y) { return concat(x, y); }))
    return r;
  const Node *nh = node(hi), *nl = node(lo);
  // Bytes merged under the same conditions join back into one word, so a
  // merged global reads as ite(c, v, w), not as four byte-wise ites.
  // The result is remembered: a merged global's ite chain grows by one
  // level per join, and every load would otherwise walk all of it.
  // Past 1000 levels the join stops, which only loses a fold and
  // keeps the recursion off the end of the stack.
  if (nh && nl && nh->op == Op::Ite && nl->op == Op::Ite && nh->a == nl->a &&
      joinDepth < 64 && (joinDepth == 0 || joinBudget > 0)) {
    Key k{Op::Concat, hi.id(), lo.id(), nullptr, 0, 0};
    if (Ref cached = memoFind(k))
      return cached;
    if (joinDepth == 0)
      joinBudget = 64;
    --joinBudget;
    Ref c = nh->a, ha = nh->b, hb = nh->c, la = nl->b, lb = nl->c;
    ++joinDepth;
    Ref r = ite(c, concat(ha, la), concat(hb, lb));
    --joinDepth;
    if (!memoFind(k)) {
      uint32_t idx = static_cast<uint32_t>(entries.size());
      entries.push_back(Entry{Node{Op::Concat, hi, lo}, r});
      memoInsert(idx, hashKey(k));
    }
    return r;
  }
  // y[w-1:k] ++ 0^k is y when y's low k bits are zero: an offset made
  // into an element index and back.
  if (nh && nh->op == Op::Extract && cl && cl->isZero() && nh->y == lo.width() &&
      nh->x + 1 == nh->a.width() && zeros(nh->a) >= nh->y)
    return nh->a;
  // x[h:m+1] ++ x[m:l] is x[h:l]: bytes read back from one stored value.
  if (nh && nl && nh->op == Op::Extract && nl->op == Op::Extract &&
      nh->a == nl->a && nh->y == nl->x + 1)
    return extract(nh->a, nh->x, nl->y);
  return make({Op::Concat, hi, lo});
}

Ref Terms::extract(const Ref &a, unsigned hi, unsigned lo) {
  if (lo == 0 && hi + 1 == a.width()) return a;
  if (const APInt *ca = constant(a)) return bv(ca->extractBits(hi - lo + 1, lo));
  if (hi < zeros(a)) return bv(0, hi - lo + 1);
  if (Ref r = lift(a, [&](const Ref &x) { return extract(x, hi, lo); }))
    return r;
  if (const Node *n = node(a)) {
    switch (n->op) {
    case Op::Ite: {
      // A field that is constant on both sides of a choice of structs, as
      // the pointer of { ptr, i64 } joined where only the i64 is not: the
      // pointer stays a choice of known objects, not one read from memory.
      // Not through a side that is a choice too, which would walk a chain
      // of joins again at every extract.
      const Node *b = node(n->b), *c = node(n->c);
      if ((b && b->op == Op::Ite) || (c && c->op == Op::Ite))
        break;
      Ref x = extract(n->b, hi, lo), y = extract(n->c, hi, lo);
      if (constant(x) && constant(y))
        return ite(n->a, x, y);
      break;
    }
    case Op::Extract:
      return extract(n->a, hi + n->y, lo + n->y);
    case Op::Concat: {
      unsigned w = n->b.width();
      if (hi < w) return extract(n->b, hi, lo);
      if (lo >= w) return extract(n->a, hi - w, lo - w);
      break;
    }
    case Op::ZExt:
    case Op::SExt:
      if (hi < n->a.width()) return extract(n->a, hi, lo);
      break;
    default:
      break;
    }
  }
  return make({Op::Extract, a, {}, {}, hi, lo});
}

Ref Terms::zext(const Ref &a, unsigned n) {
  if (!n) return a;
  if (const APInt *ca = constant(a)) return bv(ca->zext(ca->getBitWidth() + n));
  if (Ref r = lift(a, [&](const Ref &x) { return zext(x, n); }))
    return r;
  return make({Op::ZExt, a, {}, {}, n});
}
Ref Terms::sext(const Ref &a, unsigned n) {
  if (!n) return a;
  if (const APInt *ca = constant(a)) return bv(ca->sext(ca->getBitWidth() + n));
  if (Ref r = lift(a, [&](const Ref &x) { return sext(x, n); }))
    return r;
  return make({Op::SExt, a, {}, {}, n});
}

Ref Terms::eq(const Ref &a, const Ref &b) {
  if (a == b) return boolean(true);
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca && cb) return boolean(*ca == *cb);
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return eq(x, y); }))
    return r;
  if (a.isBool()) {
    if (ca) return ca->isOne() ? b : lnot(b);
    if (cb) return cb->isOne() ? a : lnot(a);
  } else if (ca || cb) {
    // A constant against a concat compares part by part, so a pointer to a
    // known object is never equal to null or to another object's pointer.
    const Ref &c = ca ? a : b, &x = ca ? b : a;
    if (const Node *n = node(x); n && n->op == Op::Concat) {
      unsigned w = n->b.width();
      return land(eq(extract(c, c.width() - 1, w), n->a), eq(extract(c, w - 1, 0), n->b));
    }
  }
  if (!a.isBool())
    if (Ref r = pushed(Op::Eq, a, b))
      return r;
  return ordered(Op::Eq, a, b);
}

Ref Terms::ult(const Ref &a, const Ref &b) {
  FOLD2(boolean(ca->ult(*cb)))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return ult(x, y); }))
    return r;
  if (a == b) return boolean(false);
  // Nothing is below the least value or above the greatest, here and in
  // ule, slt and sle: x >= g with g a global still zero when loaded is true.
  if ((cb && cb->isZero()) || (ca && ca->isAllOnes())) return boolean(false);
  if (int o = order(a, b, false, false); o >= 0) return boolean(o);
  if (Ref r = pushed(Op::Ult, a, b)) return r;
  return make({Op::Ult, a, b});
}
Ref Terms::ule(const Ref &a, const Ref &b) {
  FOLD2(boolean(ca->ule(*cb)))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return ule(x, y); }))
    return r;
  if (a == b) return boolean(true);
  if ((ca && ca->isZero()) || (cb && cb->isAllOnes())) return boolean(true);
  if (int o = order(a, b, true, false); o >= 0) return boolean(o);
  if (Ref r = pushed(Op::Ule, a, b)) return r;
  return make({Op::Ule, a, b});
}
Ref Terms::slt(const Ref &a, const Ref &b) {
  FOLD2(boolean(ca->slt(*cb)))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return slt(x, y); }))
    return r;
  if (a == b) return boolean(false);
  if ((cb && cb->isMinSignedValue()) || (ca && ca->isMaxSignedValue())) return boolean(false);
  if (int o = order(a, b, false, true); o >= 0) return boolean(o);
  if (Ref r = pushed(Op::Slt, a, b)) return r;
  return make({Op::Slt, a, b});
}
Ref Terms::sle(const Ref &a, const Ref &b) {
  FOLD2(boolean(ca->sle(*cb)))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return sle(x, y); }))
    return r;
  if (a == b) return boolean(true);
  if ((ca && ca->isMinSignedValue()) || (cb && cb->isMaxSignedValue())) return boolean(true);
  if (int o = order(a, b, true, true); o >= 0) return boolean(o);
  if (Ref r = pushed(Op::Sle, a, b)) return r;
  return make({Op::Sle, a, b});
}

Ref Terms::lnot(const Ref &a) {
  if (const APInt *ca = constant(a)) return boolean(ca->isZero());
  if (const Node *n = node(a); n && n->op == Op::Not) return n->a;
  return make({Op::Not, a});
}

Ref Terms::land(const Ref &a, const Ref &b) {
  if (isFalse(a) || isFalse(b)) return boolean(false);
  if (isTrue(a)) return b;
  if (isTrue(b) || a == b) return a;
  const Node *na = node(a), *nb = node(b);
  if ((na && na->op == Op::Not && na->a == b) ||
      (nb && nb->op == Op::Not && nb->a == a))
    return boolean(false);
  // A condition the guard already has: g and c is g, and g and not c is
  // false, which prunes the edge while it is walked.
  if (int k = conjunct(a, b))
    return k > 0 ? a : boolean(false);
  return make({Op::And, a, b});
}
Ref Terms::lor(const Ref &a, const Ref &b) {
  if (isTrue(a) || isTrue(b)) return boolean(true);
  if (isFalse(a)) return b;
  if (isFalse(b) || a == b) return a;
  const Node *na = node(a), *nb = node(b);
  if ((na && na->op == Op::Not && na->a == b) ||
      (nb && nb->op == Op::Not && nb->a == a))
    return boolean(true);
  // Branches rejoining, as ESBMC's guard |= with the one-conjunct suffixes
  // it sees in practice: (p and x) or (p and y) is p and (x or y), so an
  // if/else diamond joins back to p, and p or (p and x) is p.
  bool andA = na && na->op == Op::And, andB = nb && nb->op == Op::And;
  if (andB && nb->a == a)
    return a;
  if (andA && na->a == b)
    return b;
  if (andA && andB && na->a == nb->a)
    return land(na->a, lor(na->b, nb->b));
  return make({Op::Or, a, b});
}

// Guards grow as land(parent, condition), a chain down the left side; the
// folds look that far up it, enough for nested branches and constant per
// call.
static constexpr unsigned SpineBound = 64;

int Terms::conjunct(const Ref &g, const Ref &c) const {
  auto find = [this](const void *e) -> const Node * {
    if (!e || (reinterpret_cast<uintptr_t>(e) & 1))
      return nullptr;
    auto it = nodes.find(e);
    return it == nodes.end() ? nullptr : &entries[it->second].n;
  };
  const Node *nc = find(c.id());
  const void *e = g.id();
  for (unsigned i = 0; i < SpineBound; ++i) {
    const Node *n = find(e);
    bool isAnd = n && n->op == Op::And;
    const void *lit = isAnd ? n->b.id() : e; // the bottom is a conjunct too
    if (lit == c.id())
      return 1;
    const Node *nl = find(lit);
    if ((nc && nc->op == Op::Not && nc->a.id() == lit) ||
        (nl && nl->op == Op::Not && nl->a == c))
      return -1;
    if (!isAnd)
      return 0;
    e = n->a.id();
  }
  return 0;
}

Ref Terms::lxor(const Ref &a, const Ref &b) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca) return ca->isOne() ? lnot(b) : b;
  if (cb) return cb->isOne() ? lnot(a) : a;
  if (a == b) return boolean(false);
  return ordered(Op::Xor, a, b);
}

Ref Terms::ite(const Ref &c, const Ref &a, const Ref &b) {
  if (isTrue(c) || a == b) return a;
  if (isFalse(c)) return b;

  if (a.isBool()) {
    if (isTrue(a) && isFalse(b)) return c;
    if (isFalse(a) && isTrue(b)) return lnot(c);
  }
  // An arm that is an ite sharing the other arm merges into one condition,
  // so that a choice of constants (a phi of malloc's result and null) stays
  // one ite that split sees.
  const Node *n = node(a);
  if (n && n->op == Op::Ite && n->c == b) return ite(land(c, n->a), n->b, b);
  n = node(b);
  if (n && n->op == Op::Ite && n->c == a) return ite(land(lnot(c), n->a), n->b, a);
  // Each arm as its side of the condition sees it: given 0 < m, the arm
  // ite(m < 0, 0, m) is m (given).
  if (!a.isBool()) {
    Ref p = given(a, c, true), q = given(b, c, false);
    if (p != a || q != b)
      return ite(c, p, q);
  }
  // A condition and its negation with the arms swapped are one term (shaped).
  const Node *nc = node(c);
  if (nc && nc->op == Op::Not)
    return shaped({uint64_t(Op::Ite), keyOf(nc->a), keyOf(b), keyOf(a)},
                  [&] { return make({Op::Ite, c, a, b}); });
  return shaped({uint64_t(Op::Ite), keyOf(c), keyOf(a), keyOf(b)},
                [&] { return make({Op::Ite, c, a, b}); });
}

Ref Terms::uaddo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->uadd_ov(*cb, o), boolean(o)))
  return ordered(Op::UAddO, a, b);
}
Ref Terms::saddo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->sadd_ov(*cb, o), boolean(o)))
  return ordered(Op::SAddO, a, b);
}
Ref Terms::usubo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->usub_ov(*cb, o), boolean(o)))
  return make({Op::USubO, a, b});
}
Ref Terms::ssubo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->ssub_ov(*cb, o), boolean(o)))
  return make({Op::SSubO, a, b});
}
Ref Terms::umulo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->umul_ov(*cb, o), boolean(o)))
  return ordered(Op::UMulO, a, b);
}
Ref Terms::smulo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->smul_ov(*cb, o), boolean(o)))
  return ordered(Op::SMulO, a, b);
}
#undef FOLD2

Ref Terms::select(const Ref &array, const Ref &index) {
  if (!constant(index))
    return uncached(array, index);
  auto key = std::make_pair(array.id(), index.id());
  if (auto it = selects.find(key); it != selects.end())
    return it->second;
  Ref r = uncached(array, index);
  selects.try_emplace(key, r);
  return r;
}

Ref Terms::uncached(const Ref &array, const Ref &index) {
  Ref arr = array;
  if (!lambdas.empty()) {
    for (auto l = lambdas.find(arr.id()); l != lambdas.end() && l->second.misses &&
                                           l->second.misses(index);
         l = lambdas.find(arr.id()))
      arr = l->second.below;
    if (arr != array)
      return select(arr, index);
  }
  // A read where the last store wrote is the value stored.
  if (const Node *n = node(arr); n && n->op == Op::Store && n->b == index)
    return n->c;
  // A read of a constant array is its value, at any index.
  unsigned steps = 256;
  if (const APInt *ci = constant(index))
    if (Ref v = read(arr, *ci, steps))
      return v;
  if (auto it = filled.find(arr.id()); it != filled.end())
    return it->second.second;
  if (!lambdas.empty() && lambdas.count(arr.id()))
    return reduce(arr, index);
  // A read of a non-nested ite whose arms include a lambda (or two constant
  // arrays) reduces each arm directly instead of constraining the lambda
  // array symbol at every read index.
  if (const Node *n = node(arr); n && n->op == Op::Ite) {
    const Node *nb = node(n->b), *nc = node(n->c);
    bool flat = (!nb || nb->op != Op::Ite) && (!nc || nc->op != Op::Ite);
    if (flat && ((!lambdas.empty() && (lambdas.count(n->b.id()) || lambdas.count(n->c.id()))) ||
                 (filled.count(n->b.id()) && filled.count(n->c.id())))) {
      Ref c = n->a, b = n->b, d = n->c;
      return ite(c, select(b, index), select(d, index));
    }
  }
  bool fresh = !memoFind({Op::Select, arr.id(), index.id(), nullptr, 0, 0});
  Ref r = make({Op::Select, arr, index});
  if (!lambdas.empty() && fresh && under.count(arr.id())) {
    llvm::SmallVector<Ref, 8> work{arr};
    while (!work.empty()) {
      Ref cur = work.pop_back_val();
      if (!constrained.insert({cur.id(), index.id()}).second)
        continue;
      if (lambdas.count(cur.id())) {
        if (!memoFind({Op::Select, cur.id(), index.id(), nullptr, 0, 0}))
          addConstraint(eq(make({Op::Select, cur, index}), reduce(cur, index)));
      } else if (auto u = under.find(cur.id()); u != under.end()) {
        llvm::SmallVector<Ref, 2> kids = u->second;
        for (const Ref &k : kids)
          work.push_back(k);
      }
    }
  }
  return r;
}

Ref Terms::lambda(const camada::SMTSortRef &sort, const std::string &name, Def def,
                  const Ref &below, std::function<bool(const Ref &)> misses) {
  Ref r(s.mkSymbol(name, sort));
  lambdas.emplace(r.id(), Lambda{std::move(def), below, std::move(misses)});
  return r;
}

Ref Terms::reduce(const Ref &l, const Ref &index) {
  if (auto it = reduced.find({l.id(), index.id()}); it != reduced.end())
    return it->second.second;
  Ref r = lambdas.at(l.id()).def(index);
  reduced.try_emplace({l.id(), index.id()}, index, r);
  return r;
}

Ref Terms::substitute(const Ref &e, const Ref &from, const Ref &to) {
  auto &slot = freeOf[from.id()];
  if (!slot)
    slot = std::make_unique<llvm::DenseSet<const void *>>();
  llvm::DenseSet<const void *> &same = *slot;
  llvm::DenseMap<const void *, Ref> done;
  // What x becomes, or null while its operands are pending.
  auto known = [&](const Ref &x) -> Ref {
    if (x == from)
      return to;
    if (!node(x) || same.count(x.id()))
      return x;
    auto it = done.find(x.id());
    return it == done.end() ? Ref() : it->second;
  };
  // Iterative, as a guard can be deeper than the stack.
  llvm::SmallVector<Ref, 32> stack{e};
  while (!stack.empty()) {
    Ref x = stack.back();
    if (known(x)) {
      stack.pop_back();
      continue;
    }
    const Node &n = *node(x);
    Ref kids[3] = {n.a, n.b, n.c}, now[3];
    bool ready = true;
    for (unsigned i = 0; i < 3; ++i)
      if (kids[i] && !(now[i] = known(kids[i]))) {
        stack.push_back(kids[i]);
        ready = false;
      }
    if (!ready)
      continue;
    stack.pop_back();
    if (now[0] == kids[0] && now[1] == kids[1] && now[2] == kids[2])
      same.insert(x.id());
    else
      done.try_emplace(x.id(), rebuild(n, now[0], now[1], now[2]));
  }
  return known(e);
}

Ref Terms::rebuild(const Node &n, const Ref &a, const Ref &b, const Ref &c) {
  switch (n.op) {
  case Op::Add: return add(a, b);
  case Op::Sub: return sub(a, b);
  case Op::Mul: return mul(a, b);
  case Op::UDiv: return udiv(a, b);
  case Op::SDiv: return sdiv(a, b);
  case Op::URem: return urem(a, b);
  case Op::SRem: return srem(a, b);
  case Op::Shl: return shl(a, b);
  case Op::LShr: return lshr(a, b);
  case Op::AShr: return ashr(a, b);
  case Op::BVAnd: return bvand(a, b);
  case Op::BVOr: return bvor(a, b);
  case Op::BVXor: return bvxor(a, b);
  case Op::BVNot: return bvnot(a);
  case Op::Concat: return concat(a, b);
  case Op::Extract: return extract(a, n.x, n.y);
  case Op::ZExt: return zext(a, n.x);
  case Op::SExt: return sext(a, n.x);
  case Op::Eq: return eq(a, b);
  case Op::Ult: return ult(a, b);
  case Op::Ule: return ule(a, b);
  case Op::Slt: return slt(a, b);
  case Op::Sle: return sle(a, b);
  case Op::And: return land(a, b);
  case Op::Or: return lor(a, b);
  case Op::Xor: return lxor(a, b);
  case Op::Not: return lnot(a);
  case Op::Ite: return ite(a, b, c);
  case Op::UAddO: return uaddo(a, b);
  case Op::SAddO: return saddo(a, b);
  case Op::USubO: return usubo(a, b);
  case Op::SSubO: return ssubo(a, b);
  case Op::UMulO: return umulo(a, b);
  case Op::SMulO: return smulo(a, b);
  case Op::Select: return select(a, b);
  case Op::Store: return store(a, b, c);
  }
  llvm_unreachable("operation");
}

Ref Terms::read(Ref &arr, const APInt &i, unsigned &steps) {
  const Node *n = steps ? node(arr) : nullptr;
  for (; steps > 0; --steps) {
    if (n && n->op == Op::Ite) { // a join: both sides must hold the same value
      --steps;
      Ref a = n->b, b = n->c, x = read(a, i, steps), y = x ? read(b, i, steps) : Ref();
      return y && x == y ? x : Ref();
    }
    if (!n || n->op != Op::Store)
      break;
    const APInt *cs = constant(n->b);
    if (!cs)
      break;
    if (*cs == i)
      return n->c;
    arr = n->a;
    n = n->x ? &entries[n->x - 1].n : node(arr);
  }
  auto it = filled.find(arr.id());
  return it != filled.end() ? it->second.second : Ref();
}

bool Terms::arithmetic(const Ref &e) {
  if (!e || e.entry())
    return false;
  // Iterative, as an ite chain can be deeper than the stack. A read from an
  // array is a leaf: what was stored there is the solver's business only
  // when the read needs it.
  auto inner = [this](const void *p) -> const Node * {
    if (!p || (reinterpret_cast<uintptr_t>(p) & 1))
      return nullptr;
    auto it = nodes.find(p);
    if (it == nodes.end())
      return nullptr;
    const Node &n = entries[it->second].n;
    return n.op == Op::Select ? nullptr : &n;
  };
  // A product by -1 or a power of two, and a quotient by a power of two,
  // are a negation or a shift (build), not arithmetic the solver finds hard.
  auto own = [this](const Node &n) {
    const APInt *k = constant(n.b);
    if (n.op == Op::Mul)
      return !(k && (k->isAllOnes() || k->isPowerOf2()));
    if (n.op == Op::UDiv)
      return !(k && k->isPowerOf2());
    return n.op == Op::SDiv || n.op == Op::URem || n.op == Op::SRem;
  };
  auto known = [&](const void *p) { return !inner(p) || arith.count(p); };
  auto value = [&](const void *p) { return inner(p) && arith.lookup(p); };
  llvm::SmallVector<const void *, 32> stack{e.id()};
  while (!stack.empty()) {
    const void *p = stack.back();
    if (known(p)) {
      stack.pop_back();
      continue;
    }
    const Node &n = *inner(p);
    const void *kids[] = {n.a.id(), n.b.id(), n.c.id()};
    bool ready = true;
    if (!own(n))
      for (const void *k : kids)
        if (k && !known(k)) {
          stack.push_back(k);
          ready = false;
        }
    if (!ready)
      continue;
    stack.pop_back();
    bool r = own(n);
    for (const void *k : kids)
      r = r || (k && value(k));
    arith.try_emplace(p, r);
  }
  return value(e.id());
}

// The greatest unsigned and the least and greatest signed value of w bits,
// a w-bit value read as signed, and a signed one as its w bits.
static uint64_t umax(unsigned w) { return ~uint64_t(0) >> (64 - w); }
static int64_t smin(unsigned w) { return int64_t(~uint64_t(0) << (w - 1)); }
static int64_t smax(unsigned w) { return int64_t(umax(w) >> 1); }
static int64_t toSigned(uint64_t u, unsigned w) { return int64_t(u << (64 - w)) >> (64 - w); }
static uint64_t toUnsigned(int64_t v, unsigned w) { return uint64_t(v) & umax(w); }
// Whether lo and hi, lo <= hi, are on one side of the sign bit, where
// the unsigned and the signed order agree.
static bool oneSide(uint64_t lo, uint64_t hi, unsigned w) { return lo >> (w - 1) == hi >> (w - 1); }

std::optional<Terms::Range> Terms::rangeOf(const Ref &e, Known known) {
  if (!e.isBV() || e.width() > 64)
    return std::nullopt;
  if (const APInt *c = constant(e))
    return Range{c->getZExtValue(), c->getZExtValue(), 0};
  std::optional<Range> r;
  if (auto b = bounds.find(e.id()); b != bounds.end())
    r = Range{0, b->second.second - 1, 1};
  else if (node(e))
    r = shapes(e, known);
  std::optional<Bounds> f = known ? known(e) : std::nullopt;
  if (!f)
    return r;
  // Narrowed to [ulo, uhi], keeping its stride; empty only on a path that
  // no execution takes, which says nothing.
  using U = unsigned __int128;
  if (!r)
    return Range{f->ulo, f->uhi, f->ulo != f->uhi};
  U s = r->stride ? r->stride : 1, lo = r->lo, hi = r->hi;
  if (lo < f->ulo)
    lo += (f->ulo - lo + s - 1) / s * s;
  if (hi > f->uhi)
    hi -= (hi - f->uhi + s - 1) / s * s; // below 0, it wraps past r->hi
  if (lo > hi || hi > r->hi)
    return std::nullopt;
  return Range{uint64_t(lo), uint64_t(hi), lo == hi ? 0 : r->stride};
}

// Iterative, as a sum can be deeper than the stack.
std::optional<Terms::Range> Terms::shapes(const Ref &e, Known known) {
  auto &cache = known ? scratch : ranges;
  llvm::SmallVector<Ref, 32> stack{e};
  while (!stack.empty()) {
    Ref x = stack.back();
    if (cache.count(x.id())) {
      stack.pop_back();
      continue;
    }
    const Node *n = node(x);
    bool two = n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul || n->op == Op::Concat;
    bool one = two || n->op == Op::Shl || n->op == Op::LShr || n->op == Op::Extract ||
               n->op == Op::ZExt || n->op == Op::SExt;
    size_t before = stack.size();
    for (const Ref &k : {one ? n->a : Ref(), two ? n->b : Ref()})
      if (k && k.isBV() && k.width() <= 64 && node(k) && !bounds.count(k.id()) &&
          !cache.count(k.id()))
        stack.push_back(k);
    if (stack.size() != before)
      continue;
    stack.pop_back();
    cache.try_emplace(x.id(), shape(*n, x.width(), known));
  }
  return cache.lookup(e.id());
}

std::optional<Terms::Range> Terms::shape(const Node &n, unsigned width, Known known) {
  using U = unsigned __int128;
  U max = (U(1) << width) - 1;
  // lo + stride * i up to hi, with hi moved down onto that lattice, so
  // that every value, hi among them, is lo modulo the stride.
  auto make = [&](U lo, U hi, U stride) -> std::optional<Range> {
    if (hi > max || lo > hi)
      return std::nullopt;
    hi = stride ? lo + (hi - lo) / stride * stride : lo;
    return Range{uint64_t(lo), uint64_t(hi), hi == lo ? 0 : uint64_t(stride)};
  };
  auto get = [&](const Ref &x) { return rangeOf(x, known); };
  // x >> by, exact when the stride is a multiple of 2^by.
  auto right = [&](const Range &v, uint64_t by) {
    uint64_t s = by >= 64 || v.stride % (uint64_t(1) << by) ? 1 : v.stride >> by;
    return by >= 64 ? make(0, 0, 0) : make(v.lo >> by, v.hi >> by, s);
  };
  std::optional<Range> r, a, b;
  switch (n.op) {
  case Op::Add:
  case Op::Sub:
  case Op::Mul:
  case Op::Concat:
    if (!(a = get(n.a)) || !(b = get(n.b)))
      break;
    if (n.op == Op::Add)
      r = make(U(a->lo) + b->lo, U(a->hi) + b->hi, std::gcd(a->stride, b->stride));
    else if (n.op == Op::Sub && a->lo >= b->hi)
      r = make(a->lo - b->hi, a->hi - b->lo, std::gcd(a->stride, b->stride));
    else if (n.op == Op::Mul && (!a->stride || !b->stride)) {
      const Range &x = a->stride ? *a : *b;
      U k = a->stride ? b->lo : a->lo;
      r = make(x.lo * k, x.hi * k, x.stride * k);
    } else if (n.op == Op::Concat) {
      unsigned low = n.b.width();
      r = make((U(a->lo) << low) + b->lo, (U(a->hi) << low) + b->hi,
               std::gcd(uint64_t(U(a->stride) << low), b->stride));
    }
    break;
  case Op::Shl:
    if (const APInt *c = constant(n.b); c && (a = get(n.a))) {
      uint64_t by = c->getLimitedValue(width);
      r = by >= width ? make(0, 0, 0)
                      : make(U(a->lo) << by, U(a->hi) << by, U(a->stride) << by);
    }
    break;
  case Op::UDiv:
    // Constant logical shifts use UDiv internally, but retain their ranges.
    if (const APInt *c = constant(n.b); c && c->isPowerOf2() && (a = get(n.a)))
      r = right(*a, c->logBase2());
    break;
  case Op::LShr:
    if (const APInt *c = constant(n.b); c && (a = get(n.a)))
      r = right(*a, c->getLimitedValue(64));
    break;
  case Op::Extract:
    if ((a = get(n.a)))
      r = right(*a, n.y);
    break;
  case Op::ZExt: // any value of the operand's width, if nothing narrower
    r = (a = get(n.a)) ? a : make(0, umax(n.a.width()), 1);
    break;
  case Op::SExt: // below the sign bit, as zext
    if ((a = get(n.a)) && !(a->hi >> (n.a.width() - 1)))
      r = a;
    break;
  default:
    break;
  }
  return r;
}

// The least and greatest of a op b (+, - or *) over signed intervals a and
// b, when no value wraps past w bits.
static std::optional<std::pair<int64_t, int64_t>>
signedOp(char op, std::pair<int64_t, int64_t> a, std::pair<int64_t, int64_t> b, unsigned w) {
  using S = __int128;
  S lo, hi;
  if (op == '+') {
    lo = S(a.first) + b.first, hi = S(a.second) + b.second;
  } else if (op == '-') {
    lo = S(a.first) - b.second, hi = S(a.second) - b.first;
  } else {
    S c[] = {S(a.first) * b.first, S(a.first) * b.second, S(a.second) * b.first,
             S(a.second) * b.second};
    lo = *std::min_element(c, c + 4), hi = *std::max_element(c, c + 4);
  }
  if (lo < smin(w) || hi > smax(w))
    return std::nullopt;
  return std::make_pair(int64_t(lo), int64_t(hi));
}

std::optional<std::pair<int64_t, int64_t>> Terms::srange(const Ref &e, Known known) {
  if (!e.isBV() || e.width() > 64)
    return std::nullopt;
  auto &cache = known ? sscratch : sranges;
  // Iterative, as a sum can be deeper than the stack: each term after the
  // operands its sign extension or signed arithmetic reads.
  llvm::SmallVector<Ref, 32> stack{e};
  while (!stack.empty()) {
    Ref x = stack.back();
    if (cache.count(x.id())) {
      stack.pop_back();
      continue;
    }
    const Node *n = node(x);
    bool arith = n && (n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul);
    bool ext = n && n->op == Op::SExt;
    size_t before = stack.size();
    for (const Ref &k : {arith || ext ? n->a : Ref(), arith ? n->b : Ref()})
      if (k && k.isBV() && k.width() <= 64 && !cache.count(k.id()))
        stack.push_back(k);
    if (stack.size() != before)
      continue;
    stack.pop_back();
    unsigned w = x.width();
    int64_t lo = smin(w), hi = smax(w);
    auto meet = [&](int64_t l, int64_t h) {
      lo = std::max(lo, l);
      hi = std::min(hi, h);
    };
    if (std::optional<Range> r = rangeOf(x, known); r && oneSide(r->lo, r->hi, w))
      meet(toSigned(r->lo, w), toSigned(r->hi, w));
    if (std::optional<Bounds> f = known ? known(x) : std::nullopt)
      meet(f->slo, f->shi);
    if (ext)
      if (auto a = cache.lookup(n->a.id()))
        meet(a->first, a->second);
    // Signed arithmetic that cannot wrap.
    if (arith)
      if (auto a = cache.lookup(n->a.id()))
        if (auto b = cache.lookup(n->b.id()))
          if (auto r = signedOp(n->op == Op::Add ? '+' : n->op == Op::Sub ? '-' : '*', *a, *b, w))
            meet(r->first, r->second);
    std::optional<std::pair<int64_t, int64_t>> r;
    if (lo <= hi)
      r = std::make_pair(lo, hi);
    cache.try_emplace(x.id(), r);
  }
  return cache.lookup(e.id());
}

int Terms::order(const Ref &a, const Ref &b, bool orEqual, bool sign, Known known) {
  auto settle = [orEqual](auto xlo, auto xhi, auto ylo, auto yhi) {
    if (orEqual ? xhi <= ylo : xhi < ylo)
      return 1;
    if (orEqual ? xlo > yhi : xlo >= yhi)
      return 0;
    return -1;
  };
  if (sign) {
    auto x = srange(a, known), y = x ? srange(b, known) : std::nullopt;
    return x && y ? settle(x->first, x->second, y->first, y->second) : -1;
  }
  std::optional<Range> x = rangeOf(a, known), y = x ? rangeOf(b, known) : std::nullopt;
  return x && y ? settle(x->lo, x->hi, y->lo, y->hi) : -1;
}

int Terms::decide(const Ref &cmp, Known known) {
  clearScratch();
  return decided(cmp, known);
}

int Terms::decided(const Ref &cmp, Known known) {
  const Node *n = node(cmp);
  if (!n)
    return -1;
  switch (n->op) {
  case Op::Not: {
    int d = decided(n->a, known);
    return d < 0 ? d : !d;
  }
  case Op::Ult:
  case Op::Ule:
  case Op::Slt:
  case Op::Sle:
    return order(n->a, n->b, n->op == Op::Ule || n->op == Op::Sle,
                 n->op == Op::Slt || n->op == Op::Sle, known);
  case Op::Eq: { // unequal when the ranges, or the signed ones, are apart
    // A constant the path excludes from the other side.
    for (auto [x, c] : {std::pair(n->a, n->b), std::pair(n->b, n->a)})
      if (const APInt *v = constant(c); v && v->getBitWidth() <= 64 && known)
        if (std::optional<Bounds> f = known(x);
            f && llvm::is_contained(f->excluded, v->getZExtValue()))
          return 0;
    std::optional<Range> x = rangeOf(n->a, known), y = rangeOf(n->b, known);
    if (x && y && (x->hi < y->lo || y->hi < x->lo))
      return 0;
    if (x && y && x->lo == x->hi && y->lo == y->hi) // one value each, the same
      return 1;
    auto sx = srange(n->a, known), sy = srange(n->b, known);
    if (sx && sy && (sx->second < sy->first || sy->second < sx->first))
      return 0;
    return -1;
  }
  case Op::UAddO:
  case Op::USubO:
  case Op::UMulO: { // no overflow when the result's extremes fit
    using U = unsigned __int128;
    std::optional<Range> x = rangeOf(n->a, known), y = x ? rangeOf(n->b, known) : std::nullopt;
    if (!x || !y)
      return -1;
    if (n->op == Op::USubO)
      return x->lo >= y->hi ? 0 : -1;
    U hi = n->op == Op::UAddO ? U(x->hi) + y->hi : U(x->hi) * y->hi;
    return hi <= umax(n->a.width()) ? 0 : -1;
  }
  case Op::SAddO:
  case Op::SSubO:
  case Op::SMulO: {
    auto x = srange(n->a, known), y = x ? srange(n->b, known) : std::nullopt;
    char op = n->op == Op::SAddO ? '+' : n->op == Op::SSubO ? '-' : '*';
    return x && y && signedOp(op, *x, *y, n->a.width()) ? 0 : -1;
  }
  default:
    return -1;
  }
}

void Terms::narrow(const Ref &cond, bool holds, Known known,
                   llvm::function_ref<void(const Ref &, const Bounds &)> set) {
  // e's bounds under known as they are now.
  auto now = [&](const Ref &e) {
    unsigned w = e.width();
    Bounds b{0, umax(w), smin(w), smax(w)};
    clearScratch(); // set may have moved a bound since the last query
    if (std::optional<Range> r = rangeOf(e, known))
      b.ulo = r->lo, b.uhi = r->hi;
    if (auto s = srange(e, known))
      b.slo = s->first, b.shi = s->second;
    if (std::optional<Bounds> f = known(e))
      b.excluded = f->excluded;
    return b;
  };
  // Gives e the bounds b, when they are tighter than was and hold some
  // value, and an extension's operand the part of them it can take.
  std::function<void(const Ref &, const Bounds &, Bounds)> update =
      [&](const Ref &e, const Bounds &was, Bounds b) {
    unsigned w = e.width();
    auto excluded = [&](uint64_t v) { return llvm::is_contained(b.excluded, v); };
    // Each order bounds the other on one side of the sign bit; twice
    // carries a bound across both ways. An end on an excluded value moves
    // past it, and past the next if that is excluded too.
    for (int i = 0; i < 2; ++i) {
      if (b.ulo > b.uhi || b.slo > b.shi)
        return;
      if (oneSide(b.ulo, b.uhi, w))
        b.slo = std::max(b.slo, toSigned(b.ulo, w)), b.shi = std::min(b.shi, toSigned(b.uhi, w));
      if ((b.slo < 0) == (b.shi < 0))
        b.ulo = std::max(b.ulo, toUnsigned(b.slo, w)), b.uhi = std::min(b.uhi, toUnsigned(b.shi, w));
      while (b.ulo < b.uhi && excluded(b.ulo))
        ++b.ulo;
      while (b.ulo < b.uhi && excluded(b.uhi))
        --b.uhi;
      while (b.slo < b.shi && excluded(toUnsigned(b.slo, w)))
        ++b.slo;
      while (b.slo < b.shi && excluded(toUnsigned(b.shi, w)))
        --b.shi;
    }
    // Only values strictly inside the bounds stay excluded, at most MaxExcluded.
    llvm::erase_if(b.excluded, [&](uint64_t v) {
      return v <= b.ulo || b.uhi <= v || toSigned(v, w) <= b.slo || b.shi <= toSigned(v, w);
    });
    if (b.excluded.size() > MaxExcluded)
      b.excluded.resize(MaxExcluded);
    if (b.ulo > b.uhi || b.slo > b.shi || b == was || constant(e))
      return;
    set(e, b);
    // zext(x) <= 9 is x <= 9, and sext(x) >= -3 is x >= -3 as signed numbers;
    // zext(x) != 5 is x != 5, and sext(x) != -3 is x != -3.
    const Node *x = node(e);
    if (!x || (x->op != Op::ZExt && x->op != Op::SExt))
      return;
    Ref a = x->a;
    unsigned aw = a.width();
    Bounds ba = now(a), na = ba;
    if (x->op == Op::ZExt)
      na.ulo = std::max(ba.ulo, b.ulo), na.uhi = std::min(ba.uhi, b.uhi);
    else
      na.slo = std::max(ba.slo, b.slo), na.shi = std::min(ba.shi, b.shi);
    for (uint64_t v : b.excluded) {
      int64_t s = toSigned(v, w);
      bool fits = x->op == Op::ZExt ? v <= umax(aw) : smin(aw) <= s && s <= smax(aw);
      uint64_t va = x->op == Op::ZExt ? v : toUnsigned(s, aw);
      if (fits && na.ulo < va && va < na.uhi && na.slo < toSigned(va, aw) &&
          toSigned(va, aw) < na.shi && !llvm::is_contained(na.excluded, va) &&
          na.excluded.size() < MaxExcluded)
        na.excluded.push_back(va);
    }
    update(a, ba, na);
  };
  literals(cond, holds, [&](const Node &n, bool h) {
    bool sign = n.op == Op::Slt || n.op == Op::Sle;
    if ((!sign && n.op != Op::Ult && n.op != Op::Ule && n.op != Op::Eq) || !n.a.isBV() ||
        n.a.width() > 64)
      return;
    unsigned w = n.a.width();
    if (n.op == Op::Eq) {
      Bounds ba = now(n.a), bb = now(n.b);
      if (h) { // a = b: each is within the other's bounds
        Bounds both{std::max(ba.ulo, bb.ulo), std::min(ba.uhi, bb.uhi),
                    std::max(ba.slo, bb.slo), std::min(ba.shi, bb.shi)};
        update(n.a, ba, both);
        update(n.b, bb, both);
        return;
      }
      // x != c excludes c; update moves an end that is c off it, and keeps
      // c only when it is inside the bounds.
      auto off = [&](const Ref &x, const Bounds &b, const Bounds &c) {
        if (c.ulo != c.uhi || c.slo != c.shi)
          return;
        Bounds nb = b;
        if (!llvm::is_contained(nb.excluded, c.ulo))
          nb.excluded.push_back(c.ulo);
        update(x, b, nb);
      };
      off(n.a, ba, bb);
      off(n.b, bb, ba);
      return;
    }
    // x < y, or x <= y; when the literal fails, its sides swap: !(a < b) is
    // b <= a.
    bool strict = (n.op == Op::Ult || n.op == Op::Slt) == h;
    const Ref &x = h ? n.a : n.b, &y = h ? n.b : n.a;
    Bounds bx = now(x), by = now(y), nx = bx, ny = by;
    // x <= max(y) - strict and y >= min(x) + strict; past the type's
    // limits, no execution takes the path.
    if (sign) {
      if (strict && (by.shi == smin(w) || bx.slo == smax(w)))
        return;
      nx.shi = std::min(bx.shi, by.shi - strict);
      ny.slo = std::max(by.slo, bx.slo + strict);
    } else {
      if (strict && (by.uhi == 0 || bx.ulo == umax(w)))
        return;
      nx.uhi = std::min(bx.uhi, by.uhi - strict);
      ny.ulo = std::max(by.ulo, bx.ulo + strict);
    }
    update(x, bx, nx);
    update(y, by, ny);
  });
}

Ref Terms::assumed(const Ref &x, Known known, llvm::DenseMap<const void *, Ref> &memo,
                   unsigned &budget) {
  const Node *n = node(x);
  if (!n || !budget)
    return x;
  if (auto it = memo.find(x.id()); it != memo.end())
    return it->second;
  --budget;
  // Operands in order, so that what the budget reaches does not depend on
  // the compiler.
  auto go = [&](const Ref &e) { return assumed(e, known, memo, budget); };
  auto go2 = [&](const Ref &e, const Ref &f) {
    Ref first = go(e);
    return std::make_pair(first, go(f));
  };
  Ref a = n->a, b = n->b, c = n->c, r = x;
  unsigned hi = n->x, lo = n->y;
  switch (n->op) {
  case Op::Eq:
  case Op::Ult:
  case Op::Ule:
  case Op::Slt:
  case Op::Sle:
  case Op::UAddO:
  case Op::SAddO:
  case Op::USubO:
  case Op::SSubO:
  case Op::UMulO:
  case Op::SMulO:
    if (int d = decided(x, known); d >= 0) {
      r = boolean(d);
    } else {
      auto [p, q] = go2(a, b);
      if (p != a || q != b)
        r = rebuild(*n, p, q, c);
    }
    break;
  case Op::Not: r = lnot(go(a)); break;
  case Op::And: {
    auto [p, q] = go2(a, b);
    r = land(p, q);
    break;
  }
  case Op::Or: {
    auto [p, q] = go2(a, b);
    r = lor(p, q);
    break;
  }
  case Op::Ite: {
    Ref d = go(a);
    if (isTrue(d) || isFalse(d)) {
      r = go(isTrue(d) ? b : c);
    } else {
      auto [p, q] = go2(b, c);
      r = ite(d, p, q);
    }
    break;
  }
  case Op::Concat: {
    auto [p, q] = go2(a, b);
    r = concat(p, q);
    break;
  }
  case Op::Extract: r = extract(go(a), hi, lo); break;
  case Op::ZExt: r = zext(go(a), hi); break;
  case Op::SExt: r = sext(go(a), hi); break;
  case Op::Select: { // past the stores at indices b never equals
    Ref arr = a, i, v, at;
    while (budget && stored(arr, at, i, v)) {
      --budget;
      Ref same = eq(b, i);
      int d = isTrue(same) ? 1 : isFalse(same) ? 0 : decided(same, known);
      if (d == 1) {
        r = v;
        break;
      }
      if (d < 0)
        break;
      arr = at;
    }
    if (r == x && arr != a)
      r = select(arr, b);
    break;
  }
  case Op::Store: break;
  default: { // arithmetic: its operands rebuilt, so that an ite inside folds
    auto [p, q] = b ? go2(a, b) : std::make_pair(go(a), b);
    if (p != a || q != b)
      r = rebuild(*n, p, q, c);
    break;
  }
  }
  memo[x.id()] = r;
  return r;
}

Ref Terms::assuming(const Ref &e, Known known, unsigned budget) {
  llvm::DenseMap<const void *, Ref> memo;
  clearScratch(); // known stays as it is through the walk
  bool outer = inAssuming;
  inAssuming = true;
  Ref r = assumed(e, known, memo, budget);
  inAssuming = outer;
  return r;
}

Ref Terms::given(const Ref &e, const Ref &cond, bool holds) {
  if (inAssuming || constant(e) || !e.isBV())
    return e;
  llvm::SmallDenseMap<const void *, Bounds, 4> got;
  auto none = [](const Ref &) -> std::optional<Bounds> { return std::nullopt; };
  inAssuming = true; // narrow's range queries, too
  narrow(cond, holds, none, [&](const Ref &x, const Bounds &b) { got[x.id()] = b; });
  inAssuming = false;
  if (got.empty())
    return e;
  auto known = [&](const Ref &x) -> std::optional<Bounds> {
    auto it = got.find(x.id());
    return it == got.end() ? std::nullopt : std::optional<Bounds>(it->second);
  };
  return assuming(e, known, 64);
}

Ref Terms::pushed(Op op, const Ref &a, const Ref &b) {
  if (inAssuming)
    return {};
  const Node *na = node(a), *nb = node(b);
  bool left = na && na->op == Op::Ite && !(constant(na->b) && constant(na->c));
  bool right = nb && nb->op == Op::Ite && !(constant(nb->b) && constant(nb->c));
  if (left == right) // neither, or both: which condition is not clear
    return {};
  const Node &n = left ? *na : *nb;
  const Ref &s = left ? b : a;
  Ref yes = given(s, n.a, true), no = given(s, n.a, false);
  if (yes == s && no == s)
    return {};
  Node cmp{op};
  auto build = [&](const Ref &side, const Ref &arm) {
    return left ? rebuild(cmp, arm, side, Ref()) : rebuild(cmp, side, arm, Ref());
  };
  return ite(n.a, build(yes, n.b), build(no, n.c));
}

unsigned Terms::zeros(const Ref &e) {
  // The answer for x when it needs no walk: a constant's, 0 for anything
  // but a sum or product, or the one kept.
  auto get = [&](const Ref &x) -> std::optional<unsigned> {
    if (const APInt *c = constant(x))
      return c->countr_zero();
    const Node *n = node(x);
    if (!n || (n->op != Op::Add && n->op != Op::Sub && n->op != Op::Mul))
      return 0;
    if (auto it = zeroBits.find(x.id()); it != zeroBits.end())
      return it->second;
    return std::nullopt;
  };
  // Iterative, as a sum can be deeper than the stack: each term after its
  // operands.
  llvm::SmallVector<Ref, 32> stack{e};
  while (!stack.empty()) {
    Ref x = stack.back();
    if (get(x)) {
      stack.pop_back();
      continue;
    }
    const Node *n = node(x);
    std::optional<unsigned> a = get(n->a), b = get(n->b);
    if (!a)
      stack.push_back(n->a);
    if (!b)
      stack.push_back(n->b);
    if (!a || !b)
      continue;
    stack.pop_back();
    zeroBits[x.id()] = n->op == Op::Mul ? std::min(*a + *b, x.width()) : std::min(*a, *b);
  }
  return *get(e);
}

Ref Terms::store(const Ref &array, const Ref &index, const Ref &value) {
  // Storing a constant array's own value changes nothing. A flush stores each
  // byte's provenance, which for a zero-filled object's own arrays is the
  // value they already hold, so that array stays constant.
  if (auto it = filled.find(array.id()); it != filled.end() && it->second.second == value)
    return array;
  return make({Op::Store, array, index, value});
}

Ref Terms::constArray(const camada::SMTSortRef &index, const Ref &value) {
  auto key = std::make_pair(static_cast<const void *>(index.get()), value.id());
  if (auto it = constArrays.find(key); it != constArrays.end())
    return it->second;
  Ref r(s.mkArrayConst(index, solverTerm(value)));
  filled.try_emplace(r.id(), r, value);
  constArrays.try_emplace(key, r);
  return r;
}

} // namespace vereda::encode
