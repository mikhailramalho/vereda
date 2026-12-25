#include "encode/terms.h"

#include <algorithm>
#include <numeric>
#include <map>
#include <mutex>
#include <limits>
#include <tuple>
#include <llvm/ADT/Hashing.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/Support/SaveAndRestore.h>
#include <llvm/ADT/SmallPtrSet.h>

using llvm::APInt;

namespace vereda::encode {

using Ref = Terms::Ref;

static const APInt False(1, 0), True(1, 1);

namespace {
struct LayoutBackend {
  Terms::LayoutValidator validate;
  std::vector<Terms *> terms;
};
struct LayoutRegistry {
  std::mutex mutex;
  std::map<camada::SMTSolver *, LayoutBackend> backends;
};
LayoutRegistry &layoutRegistry() {
  static LayoutRegistry registry;
  return registry;
}
}

Terms::Terms(camada::SMTSolver &s)
    : s(s), nodeCache(NodeCacheSize), bools{Ref(s.mkBool(false)), Ref(s.mkBool(true))},
      entailPairCache(EntailPairCacheSize) {
  auto &registry = layoutRegistry();
  std::lock_guard lock(registry.mutex);
  if (auto it = registry.backends.find(&s); it != registry.backends.end())
    it->second.terms.push_back(this);
}

Terms::~Terms() {
  auto &registry = layoutRegistry();
  std::lock_guard lock(registry.mutex);
  if (auto it = registry.backends.find(&s); it != registry.backends.end())
    std::erase(it->second.terms, this);
}

void Terms::setLayoutValidator(camada::SMTSolver &s, LayoutValidator validate) {
  auto &registry = layoutRegistry();
  std::lock_guard lock(registry.mutex);
  if (!validate)
    registry.backends.erase(&s);
  else
    registry.backends[&s].validate = std::move(validate);
}

// A direct solver pop (or a scope owned by another builder) may discard
// assertions without passing through this builder's ConstraintMark. Only
// the owner has an exact undo log position for the scope.
static thread_local Terms *rollingBack;
static thread_local const Terms *dumping;

bool Terms::dumpingLayout() const { return dumping == this; }

std::string Terms::dumpExact(Ref bad, bool inductionStep) {
  // Build the query before constraining abstract operations. A dump needs
  // exact layout constraints, but must not consume the deferred order or
  // record any of these temporary assertions in the solver renewal log.
  auto query = solverTerm(bad);
  llvm::SaveAndRestore<const Terms *> scope(dumping, this);
  s.push();
  llvm::scope_exit pop([&] { s.pop(); });
  for (Ref row : pendingLayout)
    s.addConstraint(solverTerm(row));
  for (const auto &pair : pendingSeparations)
    if (!pair.asserted)
      s.addConstraint(solverTerm(separationConstraint(pair)));
  if (chainOrderRelease)
    chainOrderRelease();
  if (inductionStep)
    constrainDivisions();
  constrainFloatingPoint();
  s.addConstraint(query);
  std::string formula;
  s.dump(formula);
  return formula;
}

void Terms::poppedLayoutScope(camada::SMTSolver &s) {
  // A dump cannot have refined any builder sharing this solver.
  if (dumping && &dumping->s == &s)
    return;
  auto &registry = layoutRegistry();
  std::lock_guard lock(registry.mutex);
  auto it = registry.backends.find(&s);
  if (it == registry.backends.end()) return;
  for (Terms *t : it->second.terms) {
    if (t == rollingBack || t->assertedSeparations.empty()) continue;
    for (size_t i : t->assertedSeparations)
      t->pendingSeparations[i].asserted = false;
    // Preserve log positions of any enclosing marked scope.
    t->eagerSeparations = false;
  }
}

bool Terms::refineSolverLayouts(camada::SMTSolver &s) {
  LayoutBackend backend;
  {
    auto &registry = layoutRegistry();
    std::lock_guard lock(registry.mutex);
    auto it = registry.backends.find(&s);
    if (it == registry.backends.end()) return false;
    backend.validate = it->second.validate;
    for (Terms *t : it->second.terms)
      if (!t->pendingSeparations.empty() && !t->eagerSeparations)
        backend.terms.push_back(t);
  }
  // A refinement invalidates this model. Recheck before visiting another
  // term builder sharing the backend.
  for (Terms *t : backend.terms)
    if (backend.validate(*t)) return true;
  return false;
}

bool Terms::deferSeparation(Ref guard, Ref begin, Ref end, Ref otherBegin, Ref otherEnd) {
  if (isFalse(guard)) return true;
  if (eagerSeparations) return false;
  {
    auto &registry = layoutRegistry();
    std::lock_guard lock(registry.mutex);
    if (!registry.backends.contains(&s)) return false;
  }
  pendingSeparations.push_back({guard, begin, end, otherBegin, otherEnd});
  ++epoch;
  return true;
}

Terms::Ref Terms::separationConstraint(const Separation &p) {
  return implies(p.guard, lor(ult(p.end, p.otherBegin), ult(p.otherEnd, p.begin)));
}

void Terms::assertSeparation(size_t index) {
  auto pair = pendingSeparations[index];
  if (pair.asserted) return;
  addConstraint(separationConstraint(pair));
  pendingSeparations[index].asserted = true;
  assertedSeparations.push_back(index);
}

void Terms::flushSeparations() {
  if (eagerSeparations) return;
  eagerSeparations = true;
  if (!pendingSeparations.empty()) publishLayout();
  for (size_t i = 0; i < pendingSeparations.size(); ++i)
    assertSeparation(i);
}

static uint64_t mixTermKey(uint64_t x) {
  x ^= x >> 30;
  x *= 0xbf58476d1ce4e5b9ULL;
  x ^= x >> 27;
  x *= 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

uint32_t Terms::hashKey(const Key &k) {
  uint64_t h = static_cast<uint64_t>(k.op) ^ (static_cast<uint64_t>(k.x) << 8) ^
               (static_cast<uint64_t>(k.y) << 36);
  h = mixTermKey(h ^ reinterpret_cast<uintptr_t>(k.a));
  if (k.b)
    h = mixTermKey(h ^ reinterpret_cast<uintptr_t>(k.b));
  if (k.c)
    h = mixTermKey(h ^ reinterpret_cast<uintptr_t>(k.c));
  return static_cast<uint32_t>(h);
}

Ref Terms::memoFind(const Key &k, uint32_t h) const {
  if (memoBuckets.empty())
    return {};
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

bool Terms::isLiteral(const Ref &value) const {
  if (!value)
    return false;
  if (constant(value))
    return true;
  if (value.deferred() || value.join())
    return false;
  auto kind = value.ref()->getKind();
  return kind == camada::SMTExprKind::BoolConst || kind == camada::SMTExprKind::BVConst ||
         kind == camada::SMTExprKind::FPConst || kind == camada::SMTExprKind::IntConst ||
         kind == camada::SMTExprKind::RealConst || kind == camada::SMTExprKind::RMConst;
}

size_t Terms::chargeGrowth(const Ref &value, llvm::DenseSet<uint64_t> &seen,
                           size_t limit, bool countUse, bool symbolsCharged) const {
  if (!limit)
    return 0;
  llvm::SmallVector<Ref, 16> work{value};
  size_t cost = 0;
  while (!work.empty()) {
    Ref next = work.pop_back_val();
    if (!next || isLiteral(next))
      continue;
    // Use walk-local ordinals. Memo nodes, native solver wrappers and local
    // deferred slices all stay alive in their arenas for this entire walk.
    auto entry = nodes.find(next.id());
    auto symbol = symbols.find(next.id());
    std::optional<uint64_t> identity;
    if (entry != nodes.end())
      identity = uint64_t(entry->second.idx) << 2;
    else if (symbol != symbols.end())
      identity = (uint64_t(symbol->second.order) << 2) | 1;
    else {
      auto [it, inserted] = growthOrdinals.try_emplace(next.id(), growthOrdinals.size());
      identity = (it->second << 2) | 2;
    }
    if (!seen.insert(*identity).second) {
      // A retained scalar observation still costs one reference when its
      // dependencies were already charged by an earlier instruction.
      if (!cost && countUse)
        ++cost;
      continue;
    }
    if (symbolsCharged && symbol != symbols.end())
      continue;
    if (++cost >= limit)
      return cost;
    if (const Node *n = node(next)) {
      work.push_back(n->a);
      work.push_back(n->b);
      work.push_back(n->c);
    }
  }
  return cost;
}

const APInt *Terms::constant(const Ref &e) const {
  if (const Term::Constant *c = e.entry())
    return &c->value;
  return isTrue(e) ? &True : isFalse(e) ? &False : nullptr;
}

const Terms::Node *Terms::nodeSlow(const void *id) const {
  auto it = nodes.find(id);
  const Node *res = it == nodes.end() ? nullptr : &entries[it->second.idx].n;
  if (!nodeCache.empty()) {
    uintptr_t h = reinterpret_cast<uintptr_t>(id);
    nodeCache[((h >> 4) ^ (h >> 16)) & (NodeCacheSize - 1)] = {id, res};
  }
  return res;
}

unsigned Terms::ConstantInfo::getHashValue(const APInt &v) {
  if (v.getBitWidth() > 64)
    return llvm::DenseMapInfo<APInt>::getHashValue(v);
  return static_cast<unsigned>(mixTermKey(v.getZExtValue() ^
                                         (uint64_t(v.getBitWidth()) << 56)));
}

Ref Terms::bv(const APInt &v) {
  // A byte value is common both as a byte and zero-extended to a wider
  // word. Allocate a page only for widths the program actually uses.
  unsigned width = v.getBitWidth();
  if (width <= 64 && v.getZExtValue() <= 255) {
    auto &page = byteValues[width];
    if (!page)
      page = std::make_unique<const Term::Constant *[]>(256);
    auto &entry = page[v.getZExtValue()];
    if (!entry)
      entry = &constants.emplace_back(Term::Constant{v, {}});
    return Ref(entry);
  }
  auto it = bvs.find_as(v);
  if (it != bvs.end())
    return Ref(*it);
  const auto *entry = &constants.emplace_back(Term::Constant{v, {}});
  bvs.insert(entry);
  return Ref(entry);
}

Ref Terms::boolean(bool b) { return bools[b]; }

Ref Terms::floatingBits(Ref fp) {
  // Preserve direct bitcasts and constant payloads. Camada already knows
  // their exact bits and can return them without an extra solver assertion.
  auto kind = fp.ref()->getKind();
  if (kind == camada::SMTExprKind::BVToIEEEFP || kind == camada::SMTExprKind::FPConst)
    return fromSolver(s.mkIEEEFPToBV(fp.ref()));
  auto [it, fresh] = floating.try_emplace(fp.id());
  if (fresh) {
    auto &source = nativeBits.emplace_back(Term::NativeBits{fp.ref(), {}});
    it->second = Ref(&deferred.emplace_back(Term::Deferred{&source, fp.width(), 0, {}}));
  }
  return it->second;
}

// Long guard chains must not recurse on the C++ stack.
camada::SMTExprRef Terms::materialize(const Term::Join *root) {
  llvm::SmallVector<const Term::Join *, 32> pending{root};
  while (!pending.empty()) {
    auto *j = pending.back();
    if (auto *a = j->lhs.join(); a && !a->term) {
      pending.push_back(a);
      continue;
    }
    if (auto *b = j->rhs.join(); b && !b->term) {
      pending.push_back(b);
      continue;
    }
    auto a = solverTerm(j->lhs);
    auto b = solverTerm(j->rhs);
    j->term = j->conjunction ? s.mkAnd(a, b) : s.mkOr(a, b);
    pending.pop_back();
  }
  return root->term;
}

camada::SMTExprRef Terms::solverTerm(const Ref &e) {
  if (auto *j = e.join())
    return j->term ? j->term : materialize(j);
  if (auto *d = e.deferred()) {
    if (!d->term) {
      auto &bits = d->source->bits;
      if (!bits)
        bits = s.mkIEEEFPToBV(d->source->fp);
      d->term = d->width == bits->getWidth() ? bits :
                s.mkBVExtract(d->low + d->width - 1, d->low, bits);
    }
    return d->term;
  }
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

void Terms::addDefinition(Ref c) {
  if (isTrue(c))
    return;
  observeLayout(c);
  definitions.push_back(solverTerm(c));
  s.addConstraint(definitions.back());
  ++epoch;
}

void Terms::pinSelect(const Ref &array, const Ref &index, const Ref &value) {
  if (!constant(index))
    return;
  auto key = std::make_pair(array.id(), index.id());
  if (pinnedSelects.try_emplace(key, value).second) {
    givenEpoch += 2;
    pinnedSelectOrder.push_back(key);
    selects.erase(key);
  }
}

Terms::ConstraintMark Terms::markConstraints() {
  // Publish the prefix before pushing. No deferred placement can cross
  // the scope boundary, even if the suffix first observes its address.
  publishLayout();
  s.push();
  return {constraints.size(), definitions.size(), pinnedSelectOrder.size(), generation,
          pendingSeparations.size(), assertedSeparations.size(), eagerSeparations};
}

void Terms::rollbackConstraints(ConstraintMark mark) {
  givenEpoch += 2;
  if (constraints.size() != mark.constraints)
    ++epoch;
  constraints.resize(mark.constraints);
  while (assertedSeparations.size() > mark.asserted) {
    pendingSeparations[assertedSeparations.back()].asserted = false;
    assertedSeparations.pop_back();
  }
  pendingSeparations.resize(mark.separations);
  eagerSeparations = mark.eagerSeparations;
  while (pinnedSelectOrder.size() > mark.pinnedSelects) {
    auto key = pinnedSelectOrder.back();
    pinnedSelectOrder.pop_back();
    pinnedSelects.erase(key);
    selects.erase(key);
  }
  if (generation == mark.generation) {
    llvm::SaveAndRestore<Terms *> owner(rollingBack, this);
    s.pop();
    for (size_t i = mark.definitions; i < definitions.size(); ++i)
      s.addConstraint(definitions[i]);
  } else {
    // Renewal has already dropped the scope and replayed its assertions.
    renew();
  }
}

void Terms::addLayout(Ref constraint) {
  if (dumpingLayout()) {
    if (!isTrue(constraint))
      s.addConstraint(solverTerm(constraint));
    return;
  }
  if (!layoutDelayed)
    return addConstraint(constraint);
  if (!isTrue(constraint)) {
    pendingLayout.push_back(constraint);
    // Ordinary BMC checkpoints cannot roll back pending placements.
    ++epoch;
  }
}

void Terms::publishLayout() {
  if (!layoutDelayed)
    return;
  layoutDelayed = false;
  for (Ref row : pendingLayout)
    addConstraint(row);
  pendingLayout.clear();
  baseFree.clear();
  layoutBases.clear();
}

void Terms::observeLayout(Ref root) {
  if (!layoutDelayed || !root)
    return;
  llvm::SmallVector<Ref, 16> work{root};
  while (!work.empty()) {
    Ref x = work.pop_back_val();
    if (constant(x) || !baseFree.insert(x.id()).second)
      continue;
    if (layoutBases.contains(x.id()))
      return publishLayout();
    if (symbols.contains(x.id()))
      continue;
    if (auto it = filled.find(x.id()); it != filled.end() && it->second.first == x) {
      work.push_back(it->second.second);
      continue;
    }
    const Node *n = node(x);
    if (!n) // Opaque backend operation: its operands may include an address.
      return publishLayout();
    for (Ref child : {n->a, n->b, n->c})
      if (child)
        work.push_back(child);
  }
}

void Terms::releaseWalkTables() {
  decltype(givenCache)().swap(givenCache);
  decltype(literalCache)().swap(literalCache);
  decltype(noBounds)().swap(noBounds);
  decltype(givenBounds)().swap(givenBounds);
  decltype(boundValues)().swap(boundValues);
  lastSelection.reset();
  indexedEntries = 0;
  decltype(readEntries)().swap(readEntries);
  decltype(entries)().swap(entries);
  decltype(memoBuckets)().swap(memoBuckets);
  memoCount = 0;
  decltype(nodes)().swap(nodes);
  decltype(nodeCache)().swap(nodeCache);
  decltype(symbols)().swap(symbols);
  decltype(floating)().swap(floating);
  decltype(bvs)().swap(bvs);
  for (auto &page : byteValues)
    page.reset();
  decltype(made)().swap(made);
  for (auto &r : recentEntail)
    r = {};
  recentEntailCursor = 0;
  for (auto &slot : entailCache) {
    slot.guard = nullptr;
    decltype(slot.entailed)().swap(slot.entailed);
    slot.exact = false;
    slot.stamp = 0;
  }
  decltype(evictedEntail)().swap(evictedEntail);
  evictedBytes = 0;
  decltype(entailPairCache)().swap(entailPairCache);
  decltype(arith)().swap(arith);
  decltype(strides)().swap(strides);
  if (!layoutDelayed) {
    decltype(layoutBases)().swap(layoutBases);
    decltype(baseFree)().swap(baseFree);
  }
  decltype(filled)().swap(filled);
  decltype(constArrays)().swap(constArrays);
  decltype(lambdas)().swap(lambdas);
  decltype(preservedArrays)().swap(preservedArrays);
  decltype(writtenArrays)().swap(writtenArrays);
  decltype(sharedWrite)().swap(sharedWrite);
  decltype(inWrite)().swap(inWrite);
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
  freeOfEntries = 0;
  decltype(polynomialVariables)().swap(polynomialVariables);
  walkDone = true;
}

Ref Terms::fromSolver(const camada::SMTExprRef &e) const {
  if (!e)
    return {};
  auto it = made.find(e.get());
  return it == made.end() ? Ref(e) : it->second;
}

void Terms::buildEntailSet(const Ref &root, llvm::DenseSet<const void *> &out,
                           bool &exact) const {
  out.clear();
  exact = true;
  llvm::DenseMap<const void *, llvm::DenseSet<const void *>> memo;
  unsigned andBudget = 512;
  unsigned orBudget = 128;

  auto populateAnd = [&](const Ref &g, llvm::DenseSet<const void *> &dst,
                         auto &collectRef) -> void {
    llvm::SmallVector<Ref, 16> work{g};
    llvm::SmallVector<Ref, 4> ors;
    while (!work.empty()) {
      Ref x = work.pop_back_val();
      const void *xid = x.id();
      if (dst.contains(xid))
        continue;
      if (auto mit = memo.find(xid); mit != memo.end()) {
        if (dst.empty() && mit->second.size() > 8) {
          dst = mit->second;
        } else {
          for (const void *p : mit->second)
            dst.insert(p);
        }
        continue;
      }
      bool reused = false;
      for (const auto &slot : entailCache) {
        if (slot.guard == xid && slot.exact) {
          if (dst.empty() && slot.entailed.size() > 8) {
            dst = slot.entailed;
          } else {
            for (const void *p : slot.entailed)
              dst.insert(p);
          }
          reused = true;
          break;
        }
      }
      if (reused)
        continue;
      dst.insert(xid);
      const Node *n = node(x);
      if (!n)
        continue;
      if (n->op == Op::And) {
        if (andBudget) {
          --andBudget;
          work.push_back(n->b);
          work.push_back(n->a);
        } else {
          exact = false;
        }
      } else if (n->op == Op::Or) {
        ors.push_back(x);
      }
    }
    for (const Ref &o : ors) {
      collectRef(o, collectRef);
      for (const void *p : memo[o.id()])
        dst.insert(p);
    }
  };

  auto collect = [&](const Ref &g, auto &self) -> void {
    const void *gid = g.id();
    if (memo.count(gid))
      return;
    for (const auto &slot : entailCache) {
      if (slot.guard == gid && slot.exact) {
        memo.try_emplace(gid, slot.entailed);
        return;
      }
    }
    const Node *gn = node(g);
    if (!gn || (gn->op != Op::And && gn->op != Op::Or)) {
      llvm::DenseSet<const void *> s;
      s.insert(gid);
      memo.try_emplace(gid, std::move(s));
      return;
    }
    if (gn->op == Op::Or) {
      if (!orBudget) {
        exact = false;
        llvm::DenseSet<const void *> s;
        s.insert(gid);
        memo.try_emplace(gid, std::move(s));
        return;
      }
      --orBudget;
      Ref a = gn->a, b = gn->b;
      self(a, self);
      self(b, self);
      const auto &sa = memo[a.id()];
      const auto &sb = memo[b.id()];
      const auto &small = sa.size() <= sb.size() ? sa : sb;
      const auto &large = sa.size() <= sb.size() ? sb : sa;
      llvm::DenseSet<const void *> res;
      res.reserve(small.size() + 1);
      res.insert(gid);
      for (const void *p : small)
        if (large.contains(p))
          res.insert(p);
      memo.try_emplace(gid, std::move(res));
      return;
    }
    llvm::DenseSet<const void *> res;
    populateAnd(g, res, self);
    memo.try_emplace(gid, std::move(res));
  };

  const Node *rn = node(root);
  if (rn && rn->op == Op::And) {
    populateAnd(root, out, collect);
  } else {
    collect(root, collect);
    out = std::move(memo[root.id()]);
  }
}

bool Terms::entailsCached(const Ref &guard, const Ref &lit, unsigned depth,
                          unsigned &budget) const {
  if (guard == lit || isTrue(lit) || isFalse(guard))
    return true;
  const void *gid = guard.id();
  const void *lid = lit.id();
  EntailPairEntry *ce = nullptr;
  if (!entailPairCache.empty()) {
    uintptr_t h = (reinterpret_cast<uintptr_t>(gid) >> 4) ^
                  ((reinterpret_cast<uintptr_t>(lid) >> 4) * 2654435761ULL) ^
                  (reinterpret_cast<uintptr_t>(gid) >> 18);
    ce = &entailPairCache[h & (EntailPairCacheSize - 1)];
    if (ce->guard == gid && ce->lit == lid)
      return ce->result;
  }
  const Node *n = node(guard);
  if (!n || (n->op != Op::And && n->op != Op::Or) || depth > 1000) {
    if (ce)
      *ce = {gid, lid, false};
    return false;
  }
  if (!budget)
    return false;
  --budget;
  Ref a = n->a, b = n->b;
  bool ans = false;
  if (n->op == Op::And) {
    ans = a == lit || b == lit ||
          entailsCached(a, lit, depth + 1, budget) ||
          entailsCached(b, lit, depth + 1, budget);
  } else {
    ans = entailsCached(a, lit, depth + 1, budget) &&
          entailsCached(b, lit, depth + 1, budget);
  }
  if (ce && (ans || budget > 0))
    *ce = {gid, lid, ans};
  return ans;
}

const Terms::EntailCache *Terms::promoteEntail(const Ref &guard) {
  const void *gid = guard.id();
  EntailCache *victim = &entailCache[0];
  for (int i = 1; i < EntailCacheSlots; ++i)
    if (entailCache[i].stamp < victim->stamp)
      victim = &entailCache[i];
  // Consult evicted summaries only at promotion. The hot probe and the
  // recursive collector still visit just the fixed set of recent guards.
  EntailCache incoming;
  if (auto it = evictedEntail.find(gid); it != evictedEntail.end()) {
    incoming = std::move(it->second);
    evictedBytes -= incoming.entailed.getMemorySize();
    evictedEntail.erase(it);
  }
  if (victim->guard) {
    // Bound the extra storage by the pair cache's footprint. One guard
    // can retain far more literals than another.
    evictedBytes += victim->entailed.getMemorySize();
    evictedEntail.try_emplace(victim->guard, std::move(*victim));
    if (evictedBytes + evictedEntail.getMemorySize() >
        entailPairCache.size() * sizeof(EntailPairEntry)) {
      decltype(evictedEntail)().swap(evictedEntail);
      evictedBytes = 0;
    }
  }
  *victim = std::move(incoming);
  if (!victim->guard) {
    buildEntailSet(guard, victim->entailed, victim->exact);
    victim->guard = gid;
  }
  victim->stamp = ++entailStamp;
  return victim;
}

bool Terms::entails(const Ref &guard, const Ref &lit) {
  if (guard == lit || isTrue(lit) || isFalse(guard))
    return true;
  const void *gid = guard.id();
  const void *lid = lit.id();
  // A term is made after its operands, so a node made after guard is not in
  // its and/or structure: guard does not entail it.
  if (auto l = nodes.find(lid); l != nodes.end())
    if (auto g = nodes.find(gid); g != nodes.end() && g->second.idx < l->second.idx)
      return false;
  for (auto &slot : entailCache) {
    if (slot.guard == gid) {
      slot.stamp = ++entailStamp;
      if (slot.entailed.contains(lid))
        return true;
      if (slot.exact)
        return false;
      unsigned budget = 128;
      return entailsCached(guard, lit, 0, budget);
    }
  }
  const Node *n = node(guard);
  if (!n || (n->op != Op::And && n->op != Op::Or))
    return false;
  if (n->op == Op::And) {
    // Fast peel of up to 8 outer And layers against the 8-slot cache: resolves
    // And(cached, leaf) in O(1) without rebuilding or copying a DenseSet.
    auto findCached = [&](const void *id) -> const EntailCache * {
      for (const auto &slot : entailCache)
        if (slot.guard == id && slot.exact)
          return &slot;
      return nullptr;
    };
    Ref cur = guard;
    const Node *cn = n;
    for (int step = 0; step < 8 && cn && cn->op == Op::And; ++step) {
      if (cn->a == lit || cn->b == lit)
        return true;
      if (const EntailCache *as = findCached(cn->a.id())) {
        if (as->entailed.contains(lid))
          return true;
        const Node *bn = node(cn->b);
        if (!bn || (bn->op != Op::And && bn->op != Op::Or))
          return false;
        if (const EntailCache *bs = findCached(cn->b.id()))
          return bs->entailed.contains(lid);
        cur = cn->b;
        cn = bn;
        continue;
      }
      if (const EntailCache *bs = findCached(cn->b.id())) {
        if (bs->entailed.contains(lid))
          return true;
        const Node *an = node(cn->a);
        if (!an || (an->op != Op::And && an->op != Op::Or))
          return false;
        cur = cn->a;
        cn = an;
        continue;
      }
      const Node *bn = node(cn->b);
      if (!bn || (bn->op != Op::And && bn->op != Op::Or)) {
        cur = cn->a;
        cn = node(cur);
        continue;
      }
      const Node *an = node(cn->a);
      if (!an || (an->op != Op::And && an->op != Op::Or)) {
        cur = cn->b;
        cn = bn;
        continue;
      }
      break;
    }
    if (!cn || (cn->op != Op::And && cn->op != Op::Or))
      return false;
  }
  bool promote = false;
  for (auto &r : recentEntail) {
    if (r.guard == gid) {
      if (++r.hits >= 4) {
        promote = true;
        r = {};
      }
      goto checked_recent;
    }
  }
  recentEntail[recentEntailCursor++ & 3] = {gid, 1};
checked_recent:
  if (promote) {
    const auto *victim = promoteEntail(guard);
    if (victim->entailed.contains(lid))
      return true;
    if (victim->exact)
      return false;
    unsigned budget = 128;
    return entailsCached(guard, lit, 0, budget);
  }
  unsigned budget = 128;
  return entailsCached(guard, lit, 0, budget);
}

bool Terms::entailsFast(const Ref &guard, const Ref &lit) const {
  if (guard == lit || isTrue(lit) || isFalse(guard))
    return true;
  Ref work[16];
  unsigned top = 0;
  work[top++] = guard;
  for (unsigned steps = 0; top && steps < 16; ++steps) {
    Ref cur = work[--top];
    const Node *n = node(cur);
    if (!n || n->op != Op::And)
      continue;
    if (n->a == lit || n->b == lit)
      return true;
    if (top + 2 <= 16) {
      work[top++] = n->b;
      work[top++] = n->a;
    }
  }
  return false;
}

bool Terms::entailsNot(const Ref &guard, const Ref &lit) {
  if (isFalse(lit) || isFalse(guard))
    return true;
  if (isTrue(lit))
    return false;
  if (const Node *n = node(lit); n && n->op == Op::Not)
    return entails(guard, n->a);
  Ref neg = memoFind({Op::Not, lit.id(), nullptr, nullptr, 0, 0});
  return neg ? entails(guard, neg) : false;
}

void Terms::equalities(const Ref &cond, bool holds,
                       llvm::function_ref<void(const Ref &, const Ref &)> f) {
  literals(cond, holds, [&](const Ref &lit, bool h) {
    const Node *p = node(lit);
    if (!p) return;
    const Node &n = *p;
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

void Terms::truths(const Ref &cond, bool holds,
                   llvm::function_ref<void(const Ref &, bool)> f) const {
  f(cond, holds);
  literals(cond, holds, [&](const Ref &lit, bool h) {
    if (lit != cond)
      f(lit, h);
  });
}

bool Terms::alternatives(const Ref &cond, bool holds, Ref &a, Ref &b) {
  const Node *n = node(cond);
  if (!n || !((n->op == Op::Or && holds) || (n->op == Op::And && !holds) ||
              (n->op == Op::Ite && n->b.isBool())) || !within(cond, 32))
    return false;
  if (n->op == Op::Or) {
    a = n->a; b = n->b;
  } else if (n->op == Op::And) {
    a = lnot(n->a); b = lnot(n->b);
  } else {
    Ref yes = holds ? n->b : lnot(n->b), no = holds ? n->c : lnot(n->c);
    if (isFalse(yes) || isFalse(no)) return false;
    if (isTrue(yes)) {
      a = n->a; b = no;
    } else if (isTrue(no)) {
      a = lnot(n->a); b = yes;
    } else {
      a = land(n->a, yes); b = land(lnot(n->a), no);
    }
  }
  return true;
}

bool Terms::siblingsWithAlternatives(llvm::ArrayRef<Ref> claims) const {
  // A single query can factor shared guards across simple conjunctions.
  // Consider splitting only when that query would also include a claim
  // that already combines alternative paths.
  if (llvm::none_of(claims, [&](Ref claim) {
        const Node *n = node(claim);
        return n && n->op == Op::Or;
      }))
    return false;
  llvm::DenseMap<const void *, const void *> owner;
  for (Ref claim : claims) {
    const Node *n = node(claim);
    if (!n || n->op != Op::And)
      continue;
    // The solver groups identical claims. Repetitions of one group
    // provide no sibling query that could reuse the common conjunct.
    for (Ref conjunct : {n->a, n->b}) {
      auto [it, inserted] = owner.try_emplace(conjunct.id(), claim.id());
      if (!inserted && it->second != claim.id())
        return true;
    }
  }
  return false;
}

bool Terms::oppositeBranches(llvm::ArrayRef<Ref> guards) const {
  // Guards grow as land(parent, condition). A join retains a leading
  // literal only when both incoming guards imply it. Share the traversal
  // across claims and visit the guard DAG in postorder without recursion.
  llvm::DenseMap<const void *, Ref> leading;
  llvm::SmallVector<Ref, 16> work;
  Ref first;
  bool opposite = false;
  for (Ref guard : guards) {
    work.push_back(guard);
    while (!work.empty()) {
      Ref e = work.back();
      const Node *n = node(e);
      Ref lit = e;
      if (n && (n->op == Op::And || n->op == Op::Or)) {
        if (!leading.count(n->a.id())) {
          work.push_back(n->a);
          continue;
        }
        lit = leading.lookup(n->a.id());
        if (n->op == Op::Or) {
          if (!leading.count(n->b.id())) {
            work.push_back(n->b);
            continue;
          }
          if (lit != leading.lookup(n->b.id()))
            return false;
        }
      }
      leading.try_emplace(e.id(), lit);
      work.pop_back();
    }
    Ref lit = leading.lookup(guard.id());
    if (!first)
      first = lit;
    else if (lit != first) {
      if (!negates(first, lit, node(lit)))
        return false;
      opposite = true;
    }
  }
  return opposite;
}

Ref Terms::joinedFailure(const Ref &e, llvm::SmallVectorImpl<Ref> &paths) const {
  const Node *n = node(e);
  if (!n || n->op != Op::And)
    return {};
  const Node *join = node(n->a), *test = node(n->b);
  if (!join || join->op != Op::Or || !test || test->op != Op::Not)
    return {};
  const Node *success = node(test->a);
  if (!success || success->op != Op::Or)
    return {};
  paths.push_back(n->a);
  for (unsigned i = 0; i < paths.size();) {
    const Node *part = node(paths[i]);
    if (!part || part->op != Op::Or) {
      ++i;
      continue;
    }
    if (paths.size() == 16)
      return {};
    paths[i] = part->a;
    paths.push_back(part->b);
  }
  return paths.size() >= 4 ? n->b : Ref();
}

bool Terms::symbolicJoin(const Ref &claim) const {
  const Node *n = node(claim);
  if (!n || n->op != Op::And) return false;
  const Node *join = node(n->a);
  if (!join || join->op != Op::Or) return false;

  // At successive joins the same symbolic exit values occur in larger
  // choices. Follow the postcondition's data, skipping the selecting guards.
  // Constant-only choices do not need symbolic arithmetic on their arms.
  auto symbolic = [&](const Ref &e) {
    const Node *part = node(e);
    return !constant(e) && (!part || part->op != Op::Ite);
  };
  constexpr unsigned limit = 32;
  llvm::SmallVector<Ref, limit> work{n->b};
  auto enqueue = [&](Ref e) {
    if (e && work.size() < limit) work.push_back(e);
  };
  for (unsigned i = 0; i < work.size(); ++i) {
    const Node *x = node(work[i]);
    if (!x) continue;
    if (x->op == Op::Ite) {
      if (work[i].isBV() && (symbolic(x->b) || symbolic(x->c)))
        return true;
    } else {
      // Two changing sides can make the learned relation expensive to
      // retain. Look for a fixed bound on the merged value instead.
      if (work[i].isBool() && x->a.isBV() && x->b &&
          !constant(x->a) && !constant(x->b))
        continue;
      enqueue(x->a);
    }
    enqueue(x->b);
    enqueue(x->c);
  }
  return false;
}

bool Terms::within(const Ref &e, unsigned cap, Budget budget) const {
  llvm::SmallVector<Ref, 16> work{e};
  llvm::SmallPtrSet<const void *, 32> seen;
  while (!work.empty()) {
    Ref x = work.pop_back_val();
    if (!seen.insert(x.id()).second)
      continue;
    if (seen.size() > cap)
      return false;
    if (const Node *n = node(x)) {
      auto symbol = [](const Ref &v) {
        return v && !v.entry() && !v.deferred() && v.isBV() &&
               v.ref()->getKind() == camada::SMTExprKind::Symbol;
      };
      if (n->op == Op::Select &&
          (budget == Budget::NoReads ||
           (budget == Budget::NoDataReads && !(x.isBool() && constant(n->b)))))
        return false;
      if (budget == Budget::ComparisonLeaves && n->op == Op::Eq &&
          ((constant(n->a) && symbol(n->b)) || (constant(n->b) && symbol(n->a))))
        continue;
      for (const Ref &op : {n->a, n->b, n->c})
        if (op)
          work.push_back(op);
    }
  }
  return true;
}

void Terms::literals(const Ref &cond, bool holds,
                     llvm::function_ref<void(const Ref &, bool)> f) const {
  auto key = std::make_pair(cond.id(), unsigned(holds));
  auto it = literalCache.find(key);
  if (it == literalCache.end()) {
    if (literalCache.size() >= MaxLiteralLists)
      literalCache.clear();
    it = literalCache.try_emplace(key).first;
    collectLiterals(cond, holds, it->second);
  }
  auto list = it->second; // f may ask for others, which may clear the cache
  for (auto &[x, h] : list)
    f(x, h);
}

void Terms::collectLiterals(const Ref &cond, bool holds,
                            llvm::SmallVectorImpl<std::pair<Ref, bool>> &out) const {
  auto f = [&](const Ref &x, bool h) { out.emplace_back(x, h); };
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
  unsigned budget = 128;
  for (size_t i = 0; i < queue.size() && budget; ++i) {
    auto [x, h] = queue[i];
    const Node *n = node(x);
    --budget;
    if (!n) {
      f(x, h);
      continue;
    }
    switch (n->op) {
    case Op::Not: push(n->a, !h); break;
    case Op::And:
    case Op::Or:
      if ((n->op == Op::And) == h) { // both sides hold, or both fail
        push(n->a, h);
        push(n->b, h);
      } else
        f(x, h);
      break;
    case Op::Ite: // a Bool ite with a constant arm: a && b, a || b
      if (constant(n->b) && constant(n->b)->isZero() == h) {
        push(n->a, false);
        push(n->c, h);
      } else if (constant(n->c) && constant(n->c)->isZero() == h) {
        push(n->a, true);
        push(n->b, h);
      } else
        f(x, h);
      break;
    default: f(x, h); break;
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

bool Terms::projectedChoice(const Ref &e, Ref &c, Ref &x, Ref &y) {
  if (choice(e, c, x, y))
    return true;
  const Node *n = node(e);
  if (!n || n->op != Op::Extract || !choice(n->a, c, x, y))
    return false;
  unsigned hi = n->x, lo = n->y;
  x = extract(x, hi, lo);
  y = extract(y, hi, lo);
  return true;
}

bool Terms::selected(const Ref &e, Ref &a, Ref &i) const {
  const Node *n = node(e);
  if (!n || n->op != Op::Select)
    return false;
  a = n->a;
  i = n->b;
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
  if (Ref existing = memoFind(k, h))
    return existing;
  return makeNew(std::move(n), h);
}

Ref Terms::makeNew(Node n, uint32_t h) {
  n.products = -1; // A rebuild may have replaced an operand.
  Ref r;
  if (auto *d = n.a.deferred(); n.op == Op::Extract && d)
    r = Ref(&deferred.emplace_back(Term::Deferred{
        d->source, n.x - n.y + 1, d->low + n.y, {}}));
  else if (deferBooleanJoins && (n.op == Op::And || n.op == Op::Or))
    r = Ref(&joins.emplace_back(Term::Join{n.a, n.b, n.op == Op::And, {}}));
  else
    r = Ref(build(n));
  // Constant stores cache a parent entry; this metadata is not part of the key.
  if (n.op == Op::Store && constant(n.b)) {
    auto it = nodes.find(n.a.id());
    n.x = it == nodes.end() ? 0 : it->second.idx + 1;
  }
  if (!lambdas.empty() && (n.op == Op::Store || (n.op == Op::Ite && !r.isBV() && !r.isBool()))) {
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
    if (!kids.empty() && !sharedWrite.empty()) {
      Ref common = sharedWrite.lookup(kids.front().id());
      if (common && (kids.size() == 1 || sharedWrite.lookup(kids.back().id()) == common))
        sharedWrite.try_emplace(r.id(), common);
    }
    if (!kids.empty())
      under.try_emplace(r.id(), kids.begin(), kids.end());
  }
  uint32_t idx = static_cast<uint32_t>(entries.size());
  entries.push_back(Entry{std::move(n), r});
  memoInsert(idx, h);
  if (nodes.try_emplace(r.id(), Slot{idx}).second && !nodeCache.empty()) {
    uintptr_t nh = reinterpret_cast<uintptr_t>(r.id());
    nodeCache[((nh >> 4) ^ (nh >> 16)) & (NodeCacheSize - 1)] = {r.id(), &entries[idx].n};
  }
  return r;
}

Ref Terms::makeComm(Op op, const Ref &a, const Ref &b) {
  if (Ref existing = memoFind({op, b.id(), a.id(), nullptr, 0, 0}))
    return existing;
  return make({op, a, b});
}

camada::SMTExprRef Terms::exactDivision(Op op, camada::SMTExprRef a,
                                        camada::SMTExprRef b) {
  switch (op) {
  case Op::UDiv: return s.mkBVUDiv(a, b);
  case Op::SDiv: return s.mkBVSDiv(a, b);
  case Op::URem: return s.mkBVURem(a, b);
  case Op::SRem: return s.mkBVSRem(a, b);
  default: llvm_unreachable("expected integer division or remainder");
  }
}

camada::SMTExprRef Terms::floatingPoint(FPOp op,
    const std::vector<camada::SMTExprRef> &args, const camada::SMTExprRef &exact) {
  floatOperations = true;
  if (!fpAbstraction)
    return exact;
  std::vector<camada::SMTSortRef> domain;
  for (const auto &a : args)
    domain.push_back(a->Sort);
  auto it = llvm::find_if(fpFunctions, [&](const FPFunction &f) {
    return f.op == op && f.domain == domain && f.range == exact->Sort;
  });
  if (it == fpFunctions.end()) {
    auto function = s.mkSymbol("step.fp." + std::to_string(fpFunctions.size()),
                               s.mkFunctionSort(domain, exact->Sort));
    fpFunctions.push_back({op, domain, exact->Sort, function});
    it = std::prev(fpFunctions.end());
  }
  auto result = s.mkApply(it->function, args);
  fpDefinitions.emplace_back(result, exact);
  // Keep the initial abstraction cheap. A possible violation can require
  // the converse, since even an ordered self-comparison fails on a NaN.
  if (result->isFPSort()) {
    bool floatInput = false;
    for (const auto &a : args)
      if (a->isFPSort()) {
        floatInput = true;
        addDefinition(fromSolver(s.mkImplies(s.mkFPIsNaN(a), s.mkFPIsNaN(result))));
      }
    if (!floatInput)
      addDefinition(fromSolver(s.mkNot(s.mkFPIsNaN(result))));
  }
  // Preserve the exact NaN predicate independently of the rounded result.
  // Conversion between formats preserves NaN, and integer inputs cannot
  // produce one. Multiplication and division also have invalid operand pairs.
  if (op == FPOp::Div || op == FPOp::Mul || op == FPOp::Convert) {
    auto nan = s.mkFPIsNaN(args[0]);
    if (op != FPOp::Convert) {
      const auto &x = args[0], &y = args[1];
      auto zero = s.mkFPIsZero(y), inf = s.mkFPIsInfinite(y);
      if (op == FPOp::Mul)
        std::swap(zero, inf);
      auto invalid = s.mkOr(s.mkAnd(s.mkFPIsZero(x), zero),
                            s.mkAnd(s.mkFPIsInfinite(x), inf));
      nan = s.mkOr(invalid, s.mkOr(nan, s.mkFPIsNaN(y)));
    }
    pendingNaNs.push_back(s.mkEqual(s.mkFPIsNaN(result), nan));
  }
  return result;
}

bool Terms::refineFloatingPointNaNs() {
  if (pendingNaNs.empty())
    return false;
  for (const auto &condition : pendingNaNs)
    addDefinition(fromSolver(condition));
  pendingNaNs.clear();
  return true;
}

void Terms::constrainFloatingPoint() {
  for (const auto &[result, exact] : fpDefinitions)
    s.addConstraint(s.mkEqual(result, exact));
}

void Terms::constrainDivisions() {
  for (const auto &d : divisions)
    s.addConstraint(s.mkEqual(d.result, exactDivision(d.op, d.a, d.b)));
}

camada::SMTExprRef Terms::build(const Node &n) {
  camada::SMTExprRef a = solverTerm(n.a), b = solverTerm(n.b), c = solverTerm(n.c);
  if (divisionAbstraction && (n.op == Op::UDiv || n.op == Op::SDiv ||
                             n.op == Op::URem || n.op == Op::SRem) &&
      !(constant(n.b) && constant(n.b)->isPowerOf2())) {
    // One function per operation and width; two operations sharing one would
    // equate their results, which no longer over-approximates them.
    static_assert(unsigned(Op::SDiv) == unsigned(Op::UDiv) + 1 &&
                  unsigned(Op::URem) == unsigned(Op::UDiv) + 2 &&
                  unsigned(Op::SRem) == unsigned(Op::UDiv) + 3);
    unsigned key = n.a.width() * 4 + (unsigned(n.op) - unsigned(Op::UDiv));
    auto &function = divisionFunctions[key];
    if (!function) {
      auto sort = s.mkBVSort(n.a.width());
      function = s.mkSymbol("step.division." + std::to_string(key),
                           s.mkFunctionSort({sort, sort}, sort));
    }
    auto result = s.mkApply(function, {a, b});
    divisions.push_back({n.op, a, b, result});
    if (n.op == Op::UDiv || n.op == Op::SDiv)
      if (const APInt *divisor = constant(n.b); divisor && !divisor->isZero()) {
        auto dividend = a, quotient = result;
        APInt magnitude = *divisor;
        if (n.op == Op::SDiv) {
          // Truncation toward zero divides the unsigned magnitudes. Apply
          // the expected sign to the proposed quotient to recover its magnitude.
          // Modular negation also represents |INT_MIN| as an unsigned value.
          auto zero = solverTerm(bv(0, n.a.width()));
          auto negative = s.mkBVSlt(a, zero);
          magnitude = divisor->abs();
          dividend = s.mkIte(negative, s.mkBVNeg(a), a);
          auto negate = divisor->isNegative() ? s.mkNot(negative) : negative;
          quotient = s.mkIte(negate, s.mkBVNeg(result), result);
        }
        auto d = solverTerm(bv(magnitude));
        auto maximum = solverTerm(bv(APInt::getMaxValue(n.a.width()).udiv(magnitude)));
        auto product = s.mkBVMul(quotient, d);
        // Neither the product nor the subtraction can wrap under these
        // bounds. The residual is the unique remainder in [0, d).
        addDefinition(fromSolver(s.mkBVUle(quotient, maximum)));
        addDefinition(fromSolver(s.mkBVUle(product, dividend)));
        addDefinition(fromSolver(s.mkBVUlt(s.mkBVSub(dividend, product), d)));
      }
    return result;
  }
  if (productAbstraction && (n.op == Op::Mul || n.op == Op::UMulO || n.op == Op::SMulO) &&
      !constant(n.a) && !constant(n.b)) {
    // One function per operation and width, as for divisions. Equal operands
    // still give equal results; the operands of one node have one order.
    unsigned key = n.a.width() * 3 + (n.op == Op::Mul ? 0 : n.op == Op::UMulO ? 1 : 2);
    auto &function = productFunctions[key];
    if (!function) {
      auto sort = s.mkBVSort(n.a.width());
      function = s.mkSymbol("step.product." + std::to_string(key),
                           s.mkFunctionSort({sort, sort}, n.op == Op::Mul ? sort : s.mkBoolSort()));
    }
    return s.mkApply(function, {a, b});
  }
  switch (n.op) {
  case Op::Add: return s.mkBVAdd(a, b);
  case Op::Sub: return s.mkBVSub(a, b);
  case Op::Mul: return s.mkBVMul(a, b);
  case Op::UDiv:
  case Op::SDiv:
  case Op::URem:
  case Op::SRem: return exactDivision(n.op, a, b);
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

Ref Terms::add(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    const APInt *ca = constant(a), *cb = constant(b);
    if (ca && cb) return bv(*ca + *cb);
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return add(x, y); }))
      return r;
    if (cb && cb->isZero()) return a;
    if (ca && ca->isZero()) return b;
    // Fold local constant chains (x +/- c1) + c2 without reordering x (#704).
    if (ca || cb) {
      const Ref &x = ca ? b : a;
      const APInt &c2 = ca ? *ca : *cb;
      if (const Node *n = node(x); n && (n->op == Op::Add || n->op == Op::Sub)) {
        if (const APInt *c1 = constant(n->b)) {
          a = n->a;
          b = bv(n->op == Op::Add ? *c1 + c2 : c2 - *c1);
          continue;
        }
        if (const APInt *c1 = constant(n->a)) {
          if (n->op == Op::Add) {
            a = n->b;
            b = bv(*c1 + c2);
            continue;
          }
          return sub(bv(*c1 + c2), n->b);
        }
      }
      // Adding a constant cannot merge symbolic summands in an already-normalised sum.
      return ca ? makeComm(Op::Add, b, a) : makeComm(Op::Add, a, b);
    }
    // An already-interned Add was normalised when built (or built directly via
    // make(), in which case returning it skips a fold but remains sound).
    Key k{Op::Add, a.id(), b.id(), nullptr, 0, 0};
    uint32_t h = hashKey(k);
    if (Ref existing = memoFind(k, h))
      return existing;
    if (Ref existing = memoFind({Op::Add, b.id(), a.id(), nullptr, 0, 0}))
      return existing;
    auto isLinear = [&](const Ref &e) {
      const Node *n = node(e);
      return n && (n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul ||
                   (n->op == Op::Shl && constant(n->b)));
    };
    // Preserve the original operand order. Both orders missed above.
    if (a != b && !isLinear(a) && !isLinear(b))
      return makeNew({Op::Add, a, b}, h);
    size_t before = entries.size();
    return linear({{a, APInt(a.width(), 1)}, {b, APInt(a.width(), 1)}}, [&] {
      return entries.size() == before ? makeNew({Op::Add, a, b}, h) : makeComm(Op::Add, a, b);
    });
  }
}

// Where e comes in the order rebuilt linear sums sort summands in: symbols,
// then nodes, each as made during the walk, so the same on every run (ids are
// addresses); a term made outside the walk sorts last.
std::pair<unsigned, uint32_t> Terms::rank(const Ref &e) const {
  if (constant(e))
    return {3, 0};
  if (auto it = symbols.find(e.id()); it != symbols.end())
    return {0, it->second.order};
  if (auto it = nodes.find(e.id()); it != nodes.end())
    return {1, it->second.idx};
  return {2, 0};
}

static uint64_t keyOf(const Ref &e) { return reinterpret_cast<uintptr_t>(e.id()); }

// The factors of a product or constant left-shift: constants multiply into k,
// and the remaining factors are appended to out (up to MaxLinearOperands deep).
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
    if (n && n->op == Op::Mul && ++expanded < MaxLinearOperands) {
      work.push_back(n->b);
      work.push_back(n->a);
      continue;
    }
    if (n && n->op == Op::Shl && ++expanded < MaxLinearOperands) {
      if (const APInt *c = constant(n->b)) {
        if (c->uge(k.getBitWidth()))
          k = APInt(k.getBitWidth(), 0);
        else
          k <<= c->getZExtValue();
        work.push_back(n->a);
        continue;
      }
    }
    out.push_back(x);
  }
}

// The sum of each term times its coefficient (see shaped), keyed as a linear
// form: Add and Sub chains (up to MaxLinearOperands deep), products, and
// constant left-shifts read back as terms and coefficients, equal terms merged
// (x + 2x is 3x, x - x is 0). After cancellation or coefficient merging, a
// smaller sum is written as (p1 + p2) - n1 - n2 + c, with terms in rank order.
Ref Terms::linear(llvm::SmallVector<std::pair<Ref, APInt>, 2> work,
                  llvm::function_ref<Ref()> original) {
  unsigned w = work[0].first.width();
  APInt k(w, 0);
  struct Part {
    llvm::SmallVector<Ref, 4> factors; // sorted by key; their product is the term
    APInt coef;
  };
  auto rankLess = [&](const Ref &x, const Ref &y) {
    auto rx = rank(x), ry = rank(y);
    return rx != ry ? rx < ry : keyOf(x) < keyOf(y);
  };
  llvm::SmallVector<Part, MaxLinearOperands> parts;
  unsigned symbolic = 0, expanded = 0;
  while (!work.empty()) {
    auto [e, coef] = work.pop_back_val();
    if (const APInt *c = constant(e)) {
      k += coef * *c;
      continue;
    }
    const Node *n = node(e);
    if (n && (n->op == Op::Add || n->op == Op::Sub) && ++expanded < MaxLinearOperands) {
      work.push_back({n->b, n->op == Op::Sub ? -coef : coef});
      work.push_back({n->a, coef});
      continue;
    }
    APInt m(w, 1);
    llvm::SmallVector<Ref, 4> fs;
    if (n && (n->op == Op::Mul || (n->op == Op::Shl && constant(n->b))))
      factors(e, m, fs);
    else
      fs.push_back(e);
    if (fs.size() == 1 && !m.isOne() && ++expanded < MaxLinearOperands)
      if (const Node *s = node(fs[0]); s && (s->op == Op::Add || s->op == Op::Sub)) {
        work.push_back({fs[0], coef * m});
        continue;
      }
    if (fs.empty()) {
      k += coef * m;
      continue;
    }
    std::sort(fs.begin(), fs.end(), rankLess);
    ++symbolic;
    parts.push_back({std::move(fs), coef * m});
  }
  if (parts.empty())
    return bv(k);
  if (parts.size() <= 1)
    return original();
  auto less = [&](const Part &x, const Part &y) {
    return std::lexicographical_compare(x.factors.begin(), x.factors.end(), y.factors.begin(),
                                        y.factors.end(), rankLess);
  };
  std::sort(parts.begin(), parts.end(), less);
  bool anyMerge = false;
  for (size_t i = 1; i < parts.size(); ++i)
    if (parts[i - 1].factors == parts[i].factors) {
      anyMerge = true;
      break;
    }
  // Rebuild only when symbolic summands merge or cancel; reassociating
  // sums when no symbolic summand merges can hurt SAT on pointer/offset chains.
  if (!anyMerge)
    return original();
  // Rebuilding a sum of distinct terms can separate a shared incoming
  // value from its arithmetic. Keep the sum intact if a factor is an ite.
  if (llvm::any_of(parts, [&](const Part &p) {
        return llvm::any_of(p.factors, [&](const Ref &f) {
          const Node *n = node(f);
          return n && n->op == Op::Ite;
        });
      }) && parts.front().factors != parts.back().factors)
    return original();
  llvm::SmallVector<Part, MaxLinearOperands> merged;
  for (Part &p : parts) {
    if (!merged.empty() && merged.back().factors == p.factors)
      merged.back().coef += p.coef;
    else
      merged.push_back(std::move(p));
  }
  llvm::erase_if(merged, [](const Part &p) { return p.coef.isZero(); });
  if (merged.empty())
    return bv(k);
  auto term = [&](const Part &p, const APInt &c) {
    Ref t = p.factors[0];
    for (size_t i = 1; i < p.factors.size(); ++i)
      t = mul(t, p.factors[i]);
    if (c.isOne())
      return t;
    if (c.isPowerOf2())
      return shl(t, bv(c.logBase2(), c.getBitWidth()));
    return mul(t, bv(c));
  };
  llvm::SmallVector<Ref, MaxLinearOperands> plus, minus;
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
}

bool Terms::cancelAddend(const Node &x, const Node &y, Ref &lhs, Ref &rhs) {
  if (x.a == y.a || x.a == y.b) {
    lhs = x.b;
    rhs = x.a == y.a ? y.b : y.a;
    return true;
  }
  if (x.b == y.a || x.b == y.b) {
    lhs = x.a;
    rhs = x.b == y.a ? y.b : y.a;
    return true;
  }
  return false;
}

// An increment applied to both operands leaves their difference unchanged
// modulo 2^width. Walk the two choices together and discard a guard only if
// both arms reduce to the same ordered pair. Never build terms speculatively.
bool Terms::cancelConditional(Ref &lhs, Ref &rhs) const {
  using Pair = std::pair<Ref, Ref>;
  using Key = std::pair<const void *, const void *>;
  // A conditional increment shares its previous value between the two arms.
  // Cache those joins locally and bound the entire walk, including addends.
  llvm::SmallDenseMap<Key, Pair, 8> seen;
  unsigned budget = 128;
  auto reduce = [&](auto &self, Pair p) -> Pair {
    if (!budget) return p;
    --budget;
    const Node *x = node(p.first), *y = node(p.second);
    if (!x || !y || x->op != y->op) return p;
    if (x->op == Op::Add && cancelAddend(*x, *y, p.first, p.second))
      return self(self, p);
    if (x->op != Op::Ite) return p;
    bool swap = x->a != y->a;
    if (swap && !negates(x->a, y->a, node(y->a))) return p;
    Key key{p.first.id(), p.second.id()};
    if (auto it = seen.find(key); it != seen.end())
      return it->second;
    Pair t = self(self, {x->b, swap ? y->c : y->b});
    Pair f = self(self, {x->c, swap ? y->b : y->c});
    if (t == f) p = t;
    seen.try_emplace(key, p);
    return p;
  };
  Pair result = reduce(reduce, {lhs, rhs});
  if (result.first == lhs && result.second == rhs) return false;
  std::tie(lhs, rhs) = result;
  return true;
}

Ref Terms::sub(const Ref &a, const Ref &b) {
  bool triedChoices = false;
  Ref lhs = a, rhs = b;
  for (;;) {
    const APInt *ca = constant(lhs), *cb = constant(rhs);
    if (ca && cb) return bv(*ca - *cb);
    if (Ref r = lift(lhs, rhs, [this](const Ref &x, const Ref &y) { return sub(x, y); }))
      return r;
    if (cb && cb->isZero()) return lhs;
    if (lhs == rhs) return bv(0, lhs.width());
    // Fold local constant chains (x +/- c1) - c2 without reordering x (#704).
    if (cb) {
      if (const Node *n = node(lhs); n && (n->op == Op::Add || n->op == Op::Sub)) {
        if (const APInt *c1 = constant(n->b)) {
          if (n->op == Op::Add)
            return add(n->a, bv(*c1 - *cb));
          lhs = n->a;
          rhs = bv(*c1 + *cb);
          continue;
        }
        if (const APInt *c1 = constant(n->a)) {
          if (n->op == Op::Add)
            return add(n->b, bv(*c1 - *cb));
          lhs = bv(*c1 - *cb);
          rhs = n->b;
          continue;
        }
      }
    }
    // Cancel c - (c - y) to y verbatim; avoid reshaping c2 - (y +/- c1) into
    // (c2 -/+ c1) - y, which breaks sharing of y +/- c1 across byte-offset
    // subtractions (#726, survey 2026-12-02-bitwuzla-term-sharing-sensitivity).
    if (ca)
      if (const Node *n = node(rhs); n && n->op == Op::Sub && n->a == lhs)
        return n->b;
    if (!ca && !cb) {
      const Node *x = node(lhs), *y = node(rhs);
      if (x && x->op == Op::Sub && x->a == rhs) {
        lhs = bv(0, lhs.width());
        rhs = x->b;
        continue;
      }
      if (y && y->op == Op::Sub && y->a == lhs)
        return y->b;
      if (y && y->op == Op::Add) {
        if (y->a == lhs) {
          lhs = bv(0, lhs.width());
          rhs = y->b;
          continue;
        }
        if (y->b == lhs) {
          lhs = bv(0, lhs.width());
          rhs = y->a;
          continue;
        }
      }
      if (x && y && x->op == Op::Sub && y->op == Op::Sub && x->a == y->a) {
        lhs = y->b;
        rhs = x->b;
        continue;
      }
      if (x && y && x->op == Op::Add && y->op == Op::Add && cancelAddend(*x, *y, lhs, rhs))
        continue;
      if (!triedChoices && x && y && x->op == Op::Ite && y->op == Op::Ite) {
        triedChoices = true;
        if (cancelConditional(lhs, rhs))
          continue;
      }
    }
    unsigned budget = 32;
    if (Ref r = cancel(lhs, rhs, budget)) return r;
    // Subtracting a constant cannot merge symbolic summands in an already-normalised sum.
    if (ca || cb)
      return make({Op::Sub, lhs, rhs});
    if (Ref existing = memoFind({Op::Sub, lhs.id(), rhs.id(), nullptr, 0, 0}))
      return existing;
    auto isLinear = [&](const Ref &e) {
      const Node *n = node(e);
      return n && (n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul ||
                   (n->op == Op::Shl && constant(n->b)));
    };
    if (!isLinear(lhs) && !isLinear(rhs))
      return make({Op::Sub, lhs, rhs});
    return linear({{lhs, APInt(lhs.width(), 1)}, {rhs, APInt::getAllOnes(lhs.width())}},
                  [&] { return make({Op::Sub, lhs, rhs}); });
  }
}

Ref Terms::cancel(const Ref &sum, const Ref &part, unsigned &budget) {
  if (sum == part) return bv(0, sum.width());
  if (!budget) return {};
  --budget;
  if (const Node *n = node(sum); n && n->op == Op::Add) {
    if (Ref r = cancel(n->a, part, budget)) return add(r, n->b);
    if (Ref r = cancel(n->b, part, budget)) return add(n->a, r);
  }
  // Subtract the common part from both arms: the residual must equal
  // sum - part for either condition, including bitvector wraparound.
  if (Ref c, x, y; choice(sum, c, x, y))
    if (Ref rx = cancel(x, part, budget))
      if (Ref ry = cancel(y, part, budget))
        return ite(c, rx, ry);
  return {};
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

unsigned Terms::unsignedBits(const Ref &root) {
  Ref e = root;
  for (;;) {
    if (const APInt *c = constant(e))
      return c->getActiveBits();
    const Node *n = node(e);
    if (n && n->op == Op::ZExt) {
      e = n->a;
      continue;
    }
    if (n && n->op == Op::Concat)
      if (const APInt *hi = constant(n->a)) {
        if (!hi->isZero())
          return n->b.width() + hi->getActiveBits();
        e = n->b;
        continue;
      }
    // Peel structural zero high bits before populating the range cache.
    if (auto r = range(e))
      return std::bit_width(r->hi);
    return e.width();
  }
}

// Arithmetic in Z/(2^w). A monomial is a sorted multiset of atom identities.
// The existing degree and term limits bound only the optional rewrite.
struct Terms::Polynomials {
  using Monomial = llvm::SmallVector<uintptr_t, 2>;
  using Polynomial = std::map<Monomial, APInt>;
  static constexpr size_t MaxDegree = 64, MaxTerms = 64;

  Terms &t;
  unsigned w;
  // The pointwise array rewrite reconstructs a univariate expression.
  // Guarded comparison proofs may use any number of distinct atoms.
  Ref guard, variable;
  llvm::DenseMap<const void *, Polynomial> done;

  Polynomials(Terms &t, unsigned w, Ref guard = {}) : t(t), w(w), guard(guard) {}

  static void accumulate(Polynomial &p, const Monomial &m, const APInt &c) {
    auto [it, fresh] = p.try_emplace(m, c);
    if (!fresh)
      it->second += c;
    if (it->second.isZero())
      p.erase(it);
  }

  static Monomial times(const Monomial &x, const Monomial &y) {
    Monomial result;
    std::merge(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(result));
    return result;
  }

  // Only the Boolean indicators of choices are idempotent. Even when
  // an ordinary bit-vector occurs twice, its square must stay intact.
  llvm::SmallDenseSet<uintptr_t, 4> indicators;

  std::optional<Polynomial> combine(const Polynomial &a, const Polynomial &b, Op op) {
    Polynomial result;
    if (op == Op::Mul) {
      for (const auto &[i, x] : a)
        for (const auto &[j, y] : b) {
          if (i.size() + j.size() > MaxDegree)
            return std::nullopt;
          Monomial m = times(i, j);
          if (!indicators.empty()) {
            size_t kept = 0;
            for (uintptr_t atom : m)
              if (!kept || atom != m[kept - 1] || !indicators.contains(atom))
                m[kept++] = atom;
            m.resize(kept);
          }
          accumulate(result, m, x * y);
          if (result.size() > MaxTerms)
            return std::nullopt;
        }
    } else {
      result = a;
      for (const auto &[j, y] : b) {
        accumulate(result, j, op == Op::Add ? y : -y);
        if (result.size() > MaxTerms)
          return std::nullopt;
      }
    }
    return result;
  }

  // Candidate facts from one incoming arm are usable only when the
  // whole guard implies them. Never combine assumptions across arms.
  void facts(llvm::function_ref<void(Ref, bool)> visit) {
    Ref path = guard;
    while (const Node *n = t.node(path)) {
      if (n->op != Op::Or)
        break;
      path = n->a;
    }
    t.literals(path, true, [&](Ref lit, bool holds) {
      if (path == guard || t.entails(guard, holds ? lit : t.lnot(lit)))
        visit(lit, holds);
    });
  }

  // Lift an addition across a sign extension only if the path rules out
  // signed wrap at the narrower width. Otherwise keep the extension atomic.
  Ref lifted(Ref x) {
    const Node *n = t.node(x);
    if (!guard || !n || n->op != Op::SExt)
      return {};
    const Node *inner = t.node(n->a);
    if (!inner || inner->op != Op::Add || !t.constant(inner->b))
      return {};
    Ref a = inner->a, b = inner->b;
    Ref overflow = t.saddo(a, b);
    bool safe = false;
    facts([&](Ref fact, bool holds) {
      auto *n = t.node(fact);
      if (!safe && n && (n->a == a || n->b == a))
        safe = t.isFalse(t.given(overflow, fact, holds));
    });
    if (!safe)
      return {};
    Ref wide = t.add(t.sext(a, w - a.width()), t.sext(b, w - b.width()));
    return wide == x ? Ref{} : wide;
  }

  enum class Walk { Product, Collect, Frame, Pointwise };

  // Shared postorder for the ring normalizer, array projection and product
  // test. A frame projection selects the written arm and records its guard.
  // An unconditional scalar normalization treats choices as opaque atoms.
  template <class Seen, class Visit>
  bool walk(Ref a, Ref b, Walk kind, Seen seen, Visit visit) {
    llvm::SmallVector<Ref, 16> work{a};
    if (b)
      work.push_back(b);
    while (!work.empty()) {
      Ref x = work.back();
      if (seen(x)) {
        work.pop_back();
        continue;
      }
      const Node *n = t.node(x);
      std::optional<Node> scale;
      Ref left, right;
      if (n && (kind == Walk::Product || kind == Walk::Frame ||
                !t.polynomialVariables.count(x.id()))) {
        if (n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul) {
          left = n->a;
          right = n->b;
        } else if (n->op == Op::BVNot &&
                   (kind == Walk::Product || (kind == Walk::Collect && guard))) {
          // In the original width, ~x is exactly -1 - x.
          left = n->a;
          if (kind == Walk::Collect) {
            right = left;
            left = t.bv(APInt::getAllOnes(w));
            n = &scale.emplace(Op::Sub, left, right);
          }
        } else if (n->op == Op::Ite && (kind != Walk::Collect || guard)) {
          left = n->b;
          if (kind != Walk::Frame)
            right = n->c;
        } else if (n->op == Op::Shl && kind != Walk::Pointwise) {
          // A constant left shift is multiplication modulo the original width.
          // Keep the pointwise frame combiner from distributing it over choices.
          if (const APInt *amount = t.constant(n->b); amount && amount->ult(w)) {
            left = n->a;
            if (kind != Walk::Product) {
              right = t.bv(APInt::getOneBitSet(w, amount->getZExtValue()));
              n = &scale.emplace(Op::Mul, left, right);
            }
          }
        } else if (kind == Walk::Collect && guard && n->op == Op::SExt)
          left = lifted(x);
      }
      if (left && !seen(left)) {
        work.push_back(left);
        continue;
      }
      if (right && !seen(right)) {
        work.push_back(right);
        continue;
      }
      if (!visit(x, n, left, right))
        return false;
      work.pop_back();
    }
    return true;
  }

  // Look through arbitrary sums, choices and constant scales. Cache both
  // answers independently of path facts and of the marked array variables.
  // Symbolic is a product of two non-constant factors. Any also counts
  // constant scales, the products polynomialCondition looks for.
  enum Products : int8_t { Symbolic = 1, Any = 2 };
  int8_t products(Ref root) {
    auto known = [&](Ref x) {
      const Node *n = t.node(x);
      return !n || n->products >= 0;
    };
    auto below = [&](Ref x) -> int8_t {
      const Node *n = t.node(x);
      return n ? n->products : 0;
    };
    walk(root, {}, Walk::Product, known, [&](Ref, const Node *n, Ref a, Ref b) {
      n->products = below(a) | below(b);
      if (n->op == Op::Mul && !t.constant(a) && !t.constant(b))
        n->products |= Symbolic | Any;
      else if (n->op == Op::Mul || (n->op == Op::Shl && a))
        n->products |= Any;
      return true;
    });
    return below(root);
  }

  std::optional<Polynomial> collect(Ref a, Ref b, Op op) {
    auto emit = [&](Ref x, const Node *n, Ref left, Ref right) {
      if (!x.isBV() || x.width() != w)
        return false;
      if (const APInt *c = t.constant(x)) {
        accumulate(done[x.id()], {}, *c);
      } else if (right) {
        const auto &p = done.find(left.id())->second;
        const auto &q = done.find(right.id())->second;
        auto r = combine(p, q, n->op == Op::Ite ? Op::Sub : n->op);
        if (r && n->op == Op::Ite) {
          // ite(c, p, q) = q + c * (p - q), with c interpreted as 0 or 1.
          indicators.insert(uintptr_t(n->a.id()));
          Polynomial c{{{uintptr_t(n->a.id())}, APInt(w, 1)}};
          r = combine(c, *r, Op::Mul);
          if (r)
            r = combine(q, *r, Op::Add);
        }
        if (!r)
          return false;
        done.try_emplace(x.id(), std::move(*r));
      } else if (left) {
        auto p = done.lookup(left.id());
        done.try_emplace(x.id(), std::move(p));
      } else {
        if (!guard && variable && variable != x)
          return false;
        variable = x;
        done[x.id()].emplace(Monomial{uintptr_t(x.id())}, APInt(w, 1));
      }
      return true;
    };
    if (!walk(a, b, Walk::Collect, [&](Ref x) { return done.count(x.id()); }, emit))
      return std::nullopt;
    return combine(done.find(a.id())->second, done.find(b.id())->second, op);
  }

  struct Equation {
    Ref left, right;
    unsigned bits;
  };

  // Compare the low bits of two values. Extensions are injective and a
  // low slice of x ^ y is zero exactly when the retained bits agree.
  static Equation equation(Terms &t, Ref left, Ref right) {
    unsigned bits = left.width();
    auto zero = [&](Ref x) {
      const APInt *c = t.constant(x);
      return c && c->isZero();
    };
    for (;;) {
      if (zero(left))
        std::swap(left, right);
      const Node *a = t.node(left), *b = t.node(right);
      if (!a)
        break;
      if (a->op == Op::BVXor && zero(right)) {
        left = a->a;
        right = a->b;
        continue;
      }
      if (a->op != Op::ZExt && a->op != Op::SExt && !(a->op == Op::Extract && !a->y))
        break;
      if (zero(right))
        right = t.bv(0, a->a.width());
      else if (b && b->op == a->op && b->y == a->y && b->a.width() == a->a.width())
        right = b->a;
      else
        break;
      left = a->a;
      bits = std::min(bits, left.width());
    }
    return {left, right, bits};
  }

  std::optional<Polynomial> residual(const Equation &eq) {
    if (eq.left.width() != w)
      return std::nullopt;
    auto p = collect(eq.left, eq.right, Op::Sub);
    // x == y modulo 2^k iff 2^(w-k) * (x-y) == 0 modulo 2^w.
    if (p && eq.bits < w) {
      for (auto &[m, c] : *p)
        c <<= w - eq.bits;
      std::erase_if(*p, [](const auto &entry) { return entry.second.isZero(); });
    }
    return p;
  }

  // Only multiply a known zero by a monomial. The reverse implication
  // would cancel a possibly zero or even factor and is invalid modulo 2^w.
  static bool multiple(const Polynomial &goal, const Polynomial &premise) {
    if (goal.size() != premise.size() || premise.empty())
      return false;
    auto least = [](const Polynomial &p) -> const Monomial & {
      return llvm::min_element(p, [](const auto &x, const auto &y) {
        return x.first.size() < y.first.size();
      })->first;
    };
    const auto &m = least(goal), &n = least(premise);
    if (m.size() < n.size())
      return false;
    Monomial factor;
    std::set_difference(m.begin(), m.end(), n.begin(), n.end(), std::back_inserter(factor));
    bool same = true, opposite = true;
    for (const auto &[k, c] : premise) {
      auto it = goal.find(times(k, factor));
      if (it == goal.end())
        return false;
      same &= it->second == c;
      opposite &= it->second == -c;
    }
    return same || opposite;
  }
};

bool Terms::polynomialEquality(Ref guard, Ref left, Ref right) {
  if (!guard || !left.isBV() || !right.isBV() || left.width() != right.width())
    return false;
  auto eq = Polynomials::equation(*this, left, right);
  Polynomials polys(*this, eq.left.width(), guard);
  if (!((polys.products(eq.left) | polys.products(eq.right)) & Polynomials::Symbolic))
    return false;
  auto goal = polys.residual(eq);
  if (!goal)
    return false;
  if (goal->empty())
    return true;
  // The induction solver can treat products as uninterpreted. A
  // consequence of a known equality supplies the missing ring law.
  if (!productAbstraction)
    return false;
  bool proved = false;
  polys.facts([&](Ref lit, bool holds) {
    const Node *n = node(lit);
    if (proved || !holds || !n || n->op != Op::Eq || !n->a.isBV())
      return;
    auto premise = polys.residual(Polynomials::equation(*this, n->a, n->b));
    if (premise && Polynomials::multiple(*goal, *premise))
      proved = true;
  });
  return proved;
}

Ref Terms::polynomialBinary(Ref a, Ref b, Op op) {
  unsigned w = a.width();
  Polynomials polys(*this, w);
  auto p = polys.collect(a, b, op);
  if (!p)
    return {};
  Ref result = bv(0, w);
  for (const auto &[monomial, c] : *p) {
    Ref power = bv(1, w), factor = polys.variable;
    for (size_t n = monomial.size(); n; n >>= 1) {
      if (n & 1)
        power = mul(power, factor);
      if (n > 1)
        factor = mul(factor, factor);
    }
    result = add(result, mul(power, bv(c)));
  }
  return result;
}

Ref Terms::polynomialCondition(Ref left, Ref right) {
  if (left == right || !left.isBV() || !right.isBV() || left.width() != right.width())
    return {};
  cancelConditional(left, right);
  unsigned w = left.width();
  Polynomials polys(*this, w);
  // The projection below visits a subset of these nodes. Without a
  // product it could only build terms that nothing uses.
  if (!(polys.products(left) | polys.products(right)))
    return {};
  Ref guard = boolean(true);
  llvm::DenseSet<const void *> products;
  llvm::DenseMap<const void *, Ref> done;
  auto project = [&](Ref x, const Node *n, Ref a, Ref b) {
    Ref result = x;
    if (b) {
      Ref lhs = done.lookup(a.id()), rhs = done.lookup(b.id());
      result = make({n->op, lhs, rhs});
      if (n->op == Op::Mul || products.contains(lhs.id()) || products.contains(rhs.id()))
        products.insert(result.id());
    } else if (a) {
      guard = land(guard, n->a);
      result = done.lookup(a.id());
    } else if (n && (n->op == Op::ZExt || n->op == Op::SExt)) {
      const Node *part = node(n->a);
      if (part && part->op == Op::Extract && !part->y && part->a.width() == w)
        result = part->a;
      else if (part && (part->op == Op::Add || part->op == Op::Sub)) {
        Ref lhs = zext(part->a, n->x), rhs = zext(part->b, n->x);
        result = part->op == Op::Add ? add(lhs, rhs) : sub(lhs, rhs);
      } else
        result = zext(n->a, n->x);
      guard = land(guard, eq(result, x));
    }
    done.try_emplace(x.id(), result);
    return true;
  };
  polys.walk(left, right, Polynomials::Walk::Frame, [&](Ref x) { return done.count(x.id()); },
             project);
  if (products.empty())
    return {};
  Ref lhs = done.lookup(left.id()), rhs = done.lookup(right.id());
  Ref diff = polynomialBinary(lhs, rhs, Op::Sub);
  if (diff && constant(diff) && constant(diff)->isZero())
    return guard;
  // A symbolic seed need not be a polynomial in the counter. If the
  // polynomial parts differ by a constant, prove the residual equality
  // separately in the same bit-vector ring.
  auto *a = node(lhs), *b = node(rhs);
  if (!a || !b || a->op != Op::Add || b->op != Op::Add)
    return {};
  Node x = *a, y = *b;
  for (Node *sum : {&x, &y}) {
    if (!products.contains(sum->a.id()))
      std::swap(sum->a, sum->b);
    if (!products.contains(sum->a.id()) || products.contains(sum->b.id()))
      return {};
  }
  if (Ref delta = polynomialBinary(x.a, y.a, Op::Sub); delta && constant(delta))
    return land(guard, eq(add(x.b, delta), y.b));
  return {};
}

// A composed byte load can have a frame choice around its polynomial.
// Normalize independently on each arm, retaining every frame condition and
// every unsupported value. Equal choices are paired rather than multiplied.
Ref Terms::pointwisePolynomial(Ref value) {
  llvm::DenseMap<const void *, Ref> done;
  std::function<Ref(Op, Ref, Ref)> combine = [&](Op op, Ref a, Ref b) -> Ref {
    const Node *na = node(a), *nb = node(b);
    bool ca = na && na->op == Op::Ite, cb = nb && nb->op == Op::Ite;
    if (ca) {
      Node x = *na;
      if (cb && x.a == nb->a) {
        Node y = *nb;
        return ite(x.a, combine(op, x.b, y.b), combine(op, x.c, y.c));
      }
      return ite(x.a, combine(op, x.b, b), combine(op, x.c, b));
    }
    if (cb) {
      Node y = *nb;
      return ite(y.a, combine(op, a, y.b), combine(op, a, y.c));
    }
    if (Ref r = polynomialBinary(a, b, op))
      return r;
    return op == Op::Add ? add(a, b) : op == Op::Sub ? sub(a, b) : mul(a, b);
  };
  Polynomials polys(*this, value.width());
  auto normalize = [&](Ref x, const Node *n, Ref a, Ref b) {
    Ref result = x;
    if (b) {
      Ref lhs = done.lookup(a.id()), rhs = done.lookup(b.id());
      result = n->op == Op::Ite ? ite(n->a, lhs, rhs) : combine(n->op, lhs, rhs);
    }
    done.try_emplace(x.id(), result);
    return true;
  };
  polys.walk(value, {}, Polynomials::Walk::Pointwise,
             [&](Ref x) { return done.count(x.id()); }, normalize);
  return done.lookup(value.id());
}

Terms::Width Terms::effectiveWidth(Ref x) {
  unsigned bits = unsignedBits(x);
  if (bits < x.width())
    return {bits, false};
  if (auto r = srange(x, {})) {
    bool sign = r->first < 0;
    int64_t magnitude = std::max(sign ? ~r->first : r->first, r->second);
    return {unsigned(std::bit_width(uint64_t(magnitude))) + sign, sign};
  }
  if (const Node *n = node(x); n && n->op == Op::SExt)
    bits = n->a.width();
  return {bits, true};
}

Ref Terms::mul(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(*ca * *cb))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return mul(x, y); }))
      return r;
    if ((ca && ca->isZero()) || (cb && cb->isZero())) return bv(0, a.width());
    if (cb && cb->isOne()) return a;
    if (ca && ca->isOne()) return b;
    // Reassociation can turn matching monomials in a loop update into a
    // product of sums. Expose one bilinear layer before the induction step
    // replaces nonlinear products by unknown functions. Reuse the usual
    // builders for cancellation, without recursively distributing products.
    if (expandProducts && !ca && !cb) {
      auto sum = [this](Ref x) {
        const Node *n = node(x);
        return n && (n->op == Op::Add || n->op == Op::Sub) ? n : nullptr;
      };
      const Node *left = sum(a), *right = sum(b);
      if (left || right) {
        llvm::SaveAndRestore<bool> noExpansion(expandProducts, false);
        auto combine = [this](Op op, Ref x, Ref y) {
          return op == Op::Add ? add(x, y) : sub(x, y);
        };
        auto times = [&](Ref x) {
          if (!right)
            return mul(x, b);
          Node n = *right;
          return combine(n.op, mul(x, n.a), mul(x, n.b));
        };
        if (!left)
          return times(a);
        Node n = *left;
        return combine(n.op, times(n.a), times(n.b));
      }
    }
    // Match a negated operand as a factor of -1 before regrouping.
    if (ca || cb) {
      const Node *n = node(ca ? b : a);
      if (n && n->op == Op::Sub && constant(n->a) && constant(n->a)->isZero()) {
        a = n->b;
        b = bv(-(ca ? *ca : *cb));
        continue;
      }
    }
    // Multiplication by 2^k + 1 places a second copy k bits above
    // the first. If they cannot overlap, concatenate their surviving
    // bits directly, including any truncation of the upper copy.
    if (const APInt *factor = ca ? ca : cb;
        factor && (*factor)[0] && factor->popcount() == 2) {
      unsigned k = factor->getActiveBits() - 1;
      const Ref &x = ca ? b : a;
      if (unsignedBits(x) <= k)
        return concat(extract(x, x.width() - k - 1, 0), extract(x, k - 1, 0));
    }
    // A product needs the sum of its operands' unsigned widths. Keep the
    // constant regrouping shapes used by division and remainder folds.
    // A prefix select can expose more leading zeros than the store's
    // counter. Keep their products in the same uninterpreted function.
    if (!ca && !cb && !preserveProductWidth) {
      // For signed m-bit x and unsigned n-bit y, |x*y| is at most
      // 2^(m-1) * (2^n-1), so m+n bits also suffice for mixed products.
      Width x = effectiveWidth(a), y = effectiveWidth(b);
      uint64_t k = std::max<uint64_t>(1, uint64_t(x.bits) + y.bits);
      if (k < a.width()) {
        Ref product = mul(extract(a, k - 1, 0), extract(b, k - 1, 0));
        return x.hasSign || y.hasSign ? sext(product, a.width() - k)
                                      : zext(product, a.width() - k);
      }
    }
    // In modular arithmetic (x - y) * z = -((y - x) * z), even at
    // signed minima. Reuse a multiplier already built in either order.
    if (!ca && !cb) {
      auto opposite = [this](const Ref &diff, const Ref &factor) -> Ref {
        const Node *n = node(diff);
        if (!n || n->op != Op::Sub)
          return {};
        Ref rev = memoFind({Op::Sub, n->b.id(), n->a.id(), nullptr, 0, 0});
        if (!rev)
          return {};
        if (Ref r = memoFind({Op::Mul, rev.id(), factor.id(), nullptr, 0, 0}))
          return r;
        return memoFind({Op::Mul, factor.id(), rev.id(), nullptr, 0, 0});
      };
      Ref product = opposite(a, b);
      if (!product)
        product = opposite(b, a);
      if (product)
        return sub(bv(0, a.width()), product);
    }
    if (regroup(Op::Mul, a, b, [](const APInt &x, const APInt &y) { return x * y; }))
      continue;
    if (cb && cb->isAllOnes()) return sub(bv(0, a.width()), a);
    if (ca && ca->isAllOnes()) return sub(bv(0, a.width()), b);
    return ca ? makeComm(Op::Mul, b, a) : makeComm(Op::Mul, a, b);
  }
}

bool Terms::regroup(Op op, Ref &a, Ref &b,
                    llvm::function_ref<APInt(const APInt &, const APInt &)> combine) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (!ca == !cb)
    return false;
  const APInt &c2 = ca ? *ca : *cb;
  const Node *n = node(ca ? b : a);
  if (!n || n->op != op)
    return false;
  const APInt *c1 = constant(n->b);
  Ref x = n->a;
  if (!c1) {
    c1 = constant(n->a);
    x = n->b;
  }
  if (!c1)
    return false;
  b = bv(combine(*c1, c2));
  a = x;
  return true;
}

// x / 1 is x, and (x / c1) / c2 is x / (c1 * c2), or 0 where c1 * c2 wraps
// since x is then below it (#708), looped.
Ref Terms::udiv(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    const APInt *ca = constant(a), *cb = constant(b);
    if (ca && cb && !cb->isZero()) return bv(ca->udiv(*cb));
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return udiv(x, y); }))
      return r;
    if (cb && cb->isOne()) return a;
    if (ca && ca->isZero())
      return ite(eq(b, a), bv(APInt::getAllOnes(a.width())), a);
    // x * c / c is x when x * c does not wrap.
    if (const Node *n = node(a); n && n->op == Op::Mul && cb && !cb->isZero() && range(a))
      if (const APInt *c = constant(n->b); c && *c == *cb)
        return n->a;
    const Node *n = node(a);
    const APInt *c1 = n && n->op == Op::UDiv ? constant(n->b) : nullptr;
    if (!cb || cb->isZero() || !c1 || c1->isZero()) {
      if (!cb) {
        unsigned k = std::max(1u, std::max(unsignedBits(a), unsignedBits(b)));
        if (k < a.width()) {
          Ref result = zext(udiv(extract(a, k - 1, 0), extract(b, k - 1, 0)), a.width() - k);
          // SMT division by zero is all ones at the original width.
          auto divisor = range(b);
          return divisor && divisor->lo ? result
              : ite(eq(b, bv(0, b.width())), bv(APInt::getAllOnes(a.width())), result);
        }
      }
      // x / 2^k is x >> k (#708).
      if (cb && cb->isPowerOf2())
        return lshr(a, bv(cb->logBase2(), a.width()));
      if (cb && !cb->isZero()) {
        unsigned k = std::max(1u, unsignedBits(a));
        if (cb->getActiveBits() > k)
          return bv(0, a.width());
        if (k < a.width())
          return zext(udiv(extract(a, k - 1, 0), bv(cb->trunc(k))), a.width() - k);
      }
      return make({Op::UDiv, a, b});
    }
    bool wraps = false;
    APInt product = c1->umul_ov(*cb, wraps);
    if (wraps)
      return bv(0, a.width());
    b = bv(product);
    a = n->a;
  }
}

// A narrowed quotient needs one spare dividend sign bit for MIN / -1
// if the divisor is symbolic. Signed remainder always fits. Division by
// zero returns either -1 or 1, so retain at least two bits.
Ref Terms::narrowSignedDivision(Ref a, Ref b, bool remainder) {
  auto signedBits = [this](Ref x) {
    Width width = effectiveWidth(x);
    return width.bits + !width.hasSign;
  };
  unsigned bits = signedBits(a);
  if (bits >= a.width())
    return {};
  if (const APInt *c = constant(b)) {
    if (c->isZero() || c->isAllOnes())
      return {};
    bits = std::max(bits, c->getSignificantBits());
  } else {
    bits = std::max(bits + !remainder, signedBits(b));
  }
  bits = std::max(bits, 2u);
  if (bits >= a.width())
    return {};
  Ref x = extract(a, bits - 1, 0), y = extract(b, bits - 1, 0);
  return sext(remainder ? srem(x, y) : sdiv(x, y), a.width() - bits);
}

// x / 1 is x, and (x / c1) / c2 is x / (c1 * c2) for positive c1 and c2
// whose product does not overflow: C17 6.5.5p6 truncates toward zero, which
// composes (#708), looped.
Ref Terms::sdiv(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    const APInt *ca = constant(a), *cb = constant(b);
    if (ca && cb && !cb->isZero()) return bv(ca->sdiv(*cb));
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return sdiv(x, y); }))
      return r;
    if (cb && cb->isOne()) return a;
    if (cb && cb->isAllOnes()) return sub(bv(0, a.width()), a);
    // SMT division of zero by zero yields all ones, as in udiv.
    if (ca && ca->isZero())
      return ite(eq(b, a), bv(APInt::getAllOnes(a.width())), a);
    if (unsignedBits(a) < a.width() && unsignedBits(b) < b.width())
      return udiv(a, b);
    const Node *n = node(a);
    const APInt *c1 = n && n->op == Op::SDiv ? constant(n->b) : nullptr;
    if (cb && cb->isStrictlyPositive() && c1 && c1->isStrictlyPositive()) {
      bool overflows = false;
      APInt product = c1->smul_ov(*cb, overflows);
      if (!overflows) {
        b = bv(product);
        a = n->a;
        continue;
      }
    }
    Ref narrow = narrowSignedDivision(a, b, false);
    return narrow ? narrow : make({Op::SDiv, a, b});
  }
}
// x % 1 is 0, and (x % c1) % c2 is x % c2 where c2 divides c1 (#708),
// looped.
Ref Terms::urem(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    const APInt *ca = constant(a), *cb = constant(b);
    if (ca && cb && !cb->isZero()) return bv(ca->urem(*cb));
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return urem(x, y); }))
      return r;
    if (ca && ca->isZero()) return a;
    if (cb && cb->isOne()) return bv(0, a.width());
    if (const Node *n = node(a); n && n->op == Op::Mul && cb && !cb->isZero() && range(a))
      if (const APInt *c = constant(n->b); c && *c == *cb)
        return bv(0, a.width());
    const Node *n = node(a);
    const APInt *c1 = n && n->op == Op::URem ? constant(n->b) : nullptr;
    if (!cb || cb->isZero() || !c1 || c1->isZero() || !c1->urem(*cb).isZero()) {
      if (!cb) {
        unsigned k = std::max(1u, std::max(unsignedBits(a), unsignedBits(b)));
        if (k < a.width())
          // Remainder by zero returns a, which already fits in k bits.
          return zext(urem(extract(a, k - 1, 0), extract(b, k - 1, 0)), a.width() - k);
      }
      // x % 2^k is the low k bits of x, zero-extended (#708).
      if (cb && cb->isPowerOf2()) {
        unsigned k = cb->logBase2();
        return zext(extract(a, k - 1, 0), a.width() - k);
      }
      if (cb && !cb->isZero()) {
        unsigned k = std::max(1u, unsignedBits(a));
        if (cb->getActiveBits() > k)
          return a;
        if (k < a.width())
          return zext(urem(extract(a, k - 1, 0), bv(cb->trunc(k))), a.width() - k);
      }
      return make({Op::URem, a, b});
    }
    a = n->a;
  }
}
// x % 1 is 0, and (x % c1) % c2 is x % c2 for positive c1 and c2 where c2
// divides c1: both remainders take x's sign (#708), looped.
Ref Terms::srem(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    const APInt *ca = constant(a), *cb = constant(b);
    if (ca && cb && !cb->isZero()) return bv(ca->srem(*cb));
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return srem(x, y); }))
      return r;
    if (cb && cb->isOne()) return bv(0, a.width());
    if (cb && cb->isAllOnes()) return bv(0, a.width());
    // SMT remainder by zero returns the dividend.
    if (ca && ca->isZero()) return a;
    if (unsignedBits(a) < a.width() && unsignedBits(b) < b.width())
      return urem(a, b);
    const Node *n = node(a);
    const APInt *c1 = n && n->op == Op::SRem ? constant(n->b) : nullptr;
    if (!cb || !cb->isStrictlyPositive() || !c1 || !c1->isStrictlyPositive() ||
        !c1->urem(*cb).isZero()) {
      Ref narrow = narrowSignedDivision(a, b, true);
      return narrow ? narrow : make({Op::SRem, a, b});
    }
    a = n->a;
  }
}

// APInt caps the shift amount at the width, which matches SMT-LIB.
// A shift by the width or more is 0 (SMT-LIB), and (x << c1) << c2 is
// x << (c1 + c2) for amounts below the width (#708), looped.
Ref Terms::shl(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(ca->shl(*cb)))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return shl(x, y); }))
      return r;
    if (ca && ca->isZero()) return a;
    if (cb && cb->isZero()) return a;
    if (!cb) return make({Op::Shl, a, b});
    unsigned w = a.width();
    if (cb->uge(w)) return bv(0, w);
    const Node *n = node(a);
    // Both right shifts retain exactly the same bits after the matching
    // left shift discards their fill.
    if (n && (n->op == Op::LShr || n->op == Op::AShr) && n->b == b) {
      unsigned k = cb->getZExtValue();
      return concat(extract(n->a, w - 1, k), bv(0, k));
    }
    const APInt *c1 = n && n->op == Op::Shl ? constant(n->b) : nullptr;
    if (!c1 || c1->uge(w)) return make({Op::Shl, a, b});
    b = bv(*c1 + *cb);
    a = n->a;
  }
}
// A logical right shift by the width or more is 0 (SMT-LIB), and
// (x >> c1) >> c2 is x >> (c1 + c2) for amounts below the width (#708), looped.
// Both forms discard the top shift bits modulo the operand width.
Ref Terms::leftScale(const Node &n, unsigned &shift) {
  if (n.op == Op::Shl) {
    if (const APInt *c = constant(n.b); c && c->ult(n.a.width())) {
      shift = c->getZExtValue();
      return n.a;
    }
  } else if (n.op == Op::Mul) {
    const APInt *c = constant(n.b);
    Ref base = c ? n.a : n.b;
    if (!c)
      c = constant(n.a);
    if (c && c->isPowerOf2()) {
      shift = c->logBase2();
      return base;
    }
  }
  return {};
}

Ref Terms::lshr(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(ca->lshr(*cb)))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return lshr(x, y); }))
      return r;
    if (ca && ca->isZero()) return a;
    if (cb && cb->isZero()) return a;
    if (!cb) return make({Op::LShr, a, b});
    unsigned w = a.width();
    if (cb->uge(w) || cb->uge(unsignedBits(a))) return bv(0, w);
    const Node *n = node(a);
    // Adding a byte displacement below an aligned element cannot carry
    // into the element index, including when the address wraps modulo 2^w.
    unsigned shift = cb->getZExtValue();
    if (n && n->op == Op::Add) {
      Ref base = n->a;
      const APInt *offset = constant(n->b);
      if (!offset) {
        base = n->b;
        offset = constant(n->a);
      }
      if (offset && offset->getActiveBits() <= shift && zeros(base) >= shift) {
        a = base;
        continue;
      }
    }
    if (n && n->op == Op::ZExt) {
      unsigned bits = n->a.width();
      return shift >= bits ? bv(0, w) : zext(extract(n->a, bits - 1, shift), n->x + shift);
    }
    if (n && (n->op == Op::Mul || n->op == Op::Shl)) {
      unsigned left;
      if (Ref base = leftScale(*n, left); base && left <= shift)
        return zext(extract(base, w - left - 1, shift - left), shift);
    }
    const APInt *c1 = n && n->op == Op::LShr ? constant(n->b) : nullptr;
    if (!c1 || c1->uge(w)) return make({Op::LShr, a, b});
    b = bv(*c1 + *cb);
    a = n->a;
  }
}
// A shift by width - 1 or more copies the sign bit into every bit, so it is
// a shift by width - 1; (x >>s c1) >>s c2 is x >>s min(c1 + c2, width - 1)
// (#708), looped.
Ref Terms::ashr(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(ca->ashr(*cb)))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return ashr(x, y); }))
      return r;
    if (ca && (ca->isZero() || ca->isAllOnes())) return a;
    if (cb && cb->isZero()) return a;
    if (unsignedBits(a) < a.width()) return lshr(a, b);
    if (!cb) return make({Op::AShr, a, b});
    unsigned w = a.width();
    if (cb->uge(w)) {
      b = bv(w - 1, w);
      continue;
    }
    const Node *n = node(a);
    unsigned by = cb->getZExtValue();
    if (n && n->op == Op::SExt) {
      unsigned k = n->a.width();
      return sext(ashr(n->a, bv(std::min(by, k - 1), k)), w - k);
    }
    unsigned shift = 0;
    if (n)
      if (Ref base = leftScale(*n, shift); base && shift && shift <= by)
        return sext(extract(base, w - shift - 1, by - shift), by);
    const APInt *c1 = n && n->op == Op::AShr ? constant(n->b) : nullptr;
    if (!c1 || c1->uge(w)) return make({Op::AShr, a, b});
    APInt sum = *c1 + *cb;
    b = sum.uge(w) ? bv(w - 1, w) : bv(sum);
    a = n->a;
  }
}

// Check every exit before building terms. Projections only follow a chain
// with at least one constant arm per choice. Comparisons admit branching,
// counting a shared subtree again when reached at a different depth.
template <Terms::ChoiceShape shape, typename Visit>
Ref Terms::foldLeaves(const Ref &x, const Node &root, Visit visit) {
  std::optional<APInt> bits;
  constexpr bool chain = shape == ChoiceShape::Chain;
  llvm::SmallVector<std::pair<const Node *, unsigned>, 16> work;
  llvm::DenseSet<std::pair<const Node *, unsigned>> seen;
  const Node *n = &root;
  unsigned depth = 0;
  for (;;) {
    if (!n || n->op != Op::Ite || depth == (chain ? 512 : 32))
      return {};
    if (chain || seen.insert({n, depth}).second) {
      if (!chain && seen.size() >= 128)
        return {};
      const APInt *b = constant(n->b), *c = constant(n->c);
      if constexpr (chain) {
        for (const APInt *v : {b, c}) {
          if (!v) continue;
          APInt value = visit(*v);
          if (!bits)
            bits = std::move(value);
          else if (*bits != value)
            return {};
        }
      }
      if (!b && !c) {
        if (chain)
          return {};
        work.emplace_back(node(n->b), depth + 1);
      }
      if (!b || !c) {
        n = node(c ? n->b : n->c);
        ++depth;
        continue;
      }
    }
    if (work.empty())
      break;
    std::tie(n, depth) = work.pop_back_val();
  }
  if constexpr (chain) {
    return bv(*bits);
  } else {
    // Choices can share subtrees. Memoize the comparison so the rewrite
    // stays linear in the validated DAG rather than its unfolded tree.
    llvm::DenseMap<const void *, Ref> folded;
    auto fold = [&](auto &&self, const Ref &term) -> Ref {
      if (const APInt *value = constant(term))
        return boolean(visit(*value));
      if (auto it = folded.find(term.id()); it != folded.end())
        return it->second;
      const Node *n = node(term);
      Ref guard = n->a, yes = n->b, no = n->c;
      Ref result = ite(guard, self(self, yes), self(self, no));
      folded.try_emplace(term.id(), result);
      return result;
    };
    return fold(fold, x);
  }
}

Ref Terms::bvand(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(*ca & *cb))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return bvand(x, y); }))
      return r;
    if ((ca && ca->isZero()) || (cb && cb->isZero())) return bv(0, a.width());
    if (cb && cb->isAllOnes()) return a;
    if (ca && ca->isAllOnes()) return b;
    if (a == b) return a;
    if (const Node *na = node(a); na && na->op == Op::BVNot && na->a == b)
      return bv(0, a.width());
    if (const Node *nb = node(b); nb && nb->op == Op::BVNot && nb->a == a)
      return bv(0, a.width());
    if (regroup(Op::BVAnd, a, b, [](const APInt &x, const APInt &y) { return x & y; }))
      continue;
    if (const APInt *mask = ca ? ca : cb) {
      const Ref &x = ca ? b : a;
      unsigned z = zeros(x);
      if (mask->getActiveBits() <= z)
        return bv(0, a.width());
      if ((~*mask).getActiveBits() <= z)
        return x;
      const Node *n = node(x);
      if (n && (n->op == Op::ZExt ||
                (n->op == Op::SExt && mask->getActiveBits() <= n->a.width())))
        return zext(bvand(n->a, bv(mask->trunc(n->a.width()))), n->x);
      // Preserve the canonical zero extension for bytes assembled with
      // leading zeroes. Comparisons can then shed the matching extensions.
      if (mask->countr_one() && (!n || n->op != Op::Concat) &&
          mask->countr_one() >= unsignedBits(x))
        return x;
      if (mask->isMask()) {
        unsigned k = mask->countr_one();
        return zext(extract(x, k - 1, 0), a.width() - k);
      }
      // Fold a constant half locally. Splitting arbitrary symbolic words
      // can expose individual byte loads and disrupt sharing in the solver.
      if (n && n->op == Op::Concat && maskDepth < MaxFoldDepth &&
          (constant(n->a) || constant(n->b))) {
        APInt high = mask->lshr(n->b.width()).trunc(n->a.width());
        APInt low = mask->trunc(n->b.width());
        if ((constant(n->a) && !high.isAllOnes()) ||
            (constant(n->b) && !low.isAllOnes())) {
          FoldGuard guard(maskDepth);
          return concat(bvand(n->a, bv(high)), bvand(n->b, bv(low)));
        }
      }
      if (n && n->op == Op::Ite)
        if (Ref v = foldLeaves<ChoiceShape::Chain>(x, *n, [&](const APInt &c) { return c & *mask; }))
          return v;
    }
    if (!ca && !cb)
      if (Ref r = joinBits(Op::BVAnd, a, b))
        return r;
    return makeComm(Op::BVAnd, a, b);
  }
}
// Both OR and XOR copy the high half of a constant mask above a zero
// extension. If the low bits of one operand are zero and the other fits
// entirely in them, neither operation has overlapping bits to combine.
Ref Terms::joinBits(Op op, const Ref &a, const Ref &b) {
  // Only push through matching extensions when the low words cancel.
  // Rebuilding an arbitrary operation underneath an extension adds a
  // second node on the common path.
  auto negatesBits = [&](const Ref &v, const Ref &w) {
    const Node *nv = node(v), *nw = node(w);
    return (nv && nv->op == Op::BVNot && nv->a == w) ||
           (nw && nw->op == Op::BVNot && nw->a == v);
  };
  const Node *x = node(a), *y = node(b);
  if (x && y && (x->op == Op::ZExt || x->op == Op::SExt) &&
      x->op == y->op && x->x == y->x && negatesBits(x->a, y->a)) {
    if (op == Op::BVAnd)
      return bv(0, a.width());
    return bv(APInt::getLowBitsSet(a.width(), x->op == Op::ZExt ? x->a.width() : a.width()));
  }
  if (op == Op::BVAnd)
    return {};
  auto join = [&](Ref high, Ref low) -> Ref {
    if (const APInt *mask = constant(high)) {
      if (const Node *n = node(low); n && n->op == Op::ZExt) {
        unsigned k = n->a.width();
        Ref c = bv(mask->trunc(k));
        Ref bits = op == Op::BVOr ? bvor(n->a, c) : bvxor(n->a, c);
        return mask->getActiveBits() <= k ? zext(bits, n->x)
                                          : concat(bv(mask->lshr(k).trunc(n->x)), bits);
      }
    }
    unsigned k = zeros(high);
    if (k == high.width())
      return low;
    if (k && unsignedBits(low) <= k)
      return concat(extract(high, high.width() - 1, k), extract(low, k - 1, 0));
    return {};
  };
  if (Ref r = join(a, b))
    return r;
  return join(b, a);
}

Ref Terms::bvor(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(*ca | *cb))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return bvor(x, y); }))
      return r;
    if ((ca && ca->isAllOnes()) || (cb && cb->isAllOnes()))
      return bv(APInt::getAllOnes(a.width()));
    if (cb && cb->isZero()) return a;
    if (ca && ca->isZero()) return b;
    if (a == b) return a;
    if (const Node *na = node(a); na && na->op == Op::BVNot && na->a == b)
      return bv(APInt::getAllOnes(a.width()));
    if (const Node *nb = node(b); nb && nb->op == Op::BVNot && nb->a == a)
      return bv(APInt::getAllOnes(a.width()));
    if (regroup(Op::BVOr, a, b, [](const APInt &x, const APInt &y) { return x | y; }))
      continue;
    if (Ref r = joinBits(Op::BVOr, a, b))
      return r;
    return makeComm(Op::BVOr, a, b);
  }
}
Ref Terms::bvxor(const Ref &a0, const Ref &b0) {
  Ref a = a0, b = b0;
  for (;;) {
    FOLD2(bv(*ca ^ *cb))
    if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return bvxor(x, y); }))
      return r;
    if (cb && cb->isZero()) return a;
    if (ca && ca->isZero()) return b;
    if (cb)
      if (const Node *n = node(a); n && n->op == Op::BVNot) {
        a = n->a;
        b = bv(~*cb);
        continue;
      }
    if (ca)
      if (const Node *n = node(b); n && n->op == Op::BVNot) {
        b = n->a;
        a = bv(~*ca);
        continue;
      }
    if (a == b) return bv(0, a.width());
    if (const Node *na = node(a); na && na->op == Op::BVNot && na->a == b)
      return bv(APInt::getAllOnes(a.width()));
    if (const Node *nb = node(b); nb && nb->op == Op::BVNot && nb->a == a)
      return bv(APInt::getAllOnes(a.width()));
    if (regroup(Op::BVXor, a, b, [](const APInt &x, const APInt &y) { return x ^ y; }))
      continue;
    if (cb && cb->isAllOnes()) return bvnot(a);
    if (ca && ca->isAllOnes()) return bvnot(b);
    if (Ref r = joinBits(Op::BVXor, a, b))
      return r;
    return makeComm(Op::BVXor, a, b);
  }
}
Ref Terms::bvnot(const Ref &a) {
  if (const APInt *ca = constant(a)) return bv(~*ca);
  if (Ref r = lift(a, [this](const Ref &x) { return bvnot(x); }))
    return r;
  if (const Node *n = node(a); n && n->op == Op::BVNot) return n->a;
  return make({Op::BVNot, a});
}

Ref Terms::advancePointer(const Ref &p, const Ref &delta) {
  unsigned w = delta.width();
  auto advancePair = [&](const Ref &pair) {
    return concat(extract(pair, pair.width() - 1, w),
                  add(extract(pair, w - 1, 0), delta));
  };
  auto pair = [&](const Ref &arm) {
    if (constant(arm))
      return true;
    const Node *n = node(arm);
    return n && n->op == Op::Concat && n->a.width() == 32 && n->b.width() == w;
  };
  Ref c, x, y;
  // Only immediate pairs: never recursively distribute over a choice tree.
  // Bound each arm to 32 nodes and the repeated delta to 16. This admits
  // ordinary GEP arithmetic but does not expand large offset expressions.
  // Existing operand DAGs remain shared; at most two pair operations result.
  if (choice(p, c, x, y) && pair(x) && pair(y) &&
      within(x, 32) && within(y, 32) && within(delta, 16))
    return ite(c, advancePair(x), advancePair(y));
  return advancePair(p);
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
  // At 64 levels or 64 visited joins the join stops, which only loses a
  // fold and keeps the recursion off the end of the stack.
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
      nh->y == nl->x + 1) {
    if (nh->a == nl->a)
      return extract(nh->a, nh->x, nl->y);
    // A low slice may have dropped an aligned operand. Reassemble the
    // original word when that same projection explains the lower piece,
    // so loading a stored base + offset still cancels the base.
    const Node *n = node(nh->a);
    if (n && (n->op == Op::Add || n->op == Op::Sub || n->op == Op::BVOr ||
              n->op == Op::BVXor || n->op == Op::BVAnd)) {
      Ref source = nh->a, result;
      unsigned high = nl->x, low = nl->y;
      if (sliceStep(*n, source, high, low, result, false) && source == nl->a)
        return extract(nh->a, nh->x, nl->y);
    }
  }
  // Preserve object/offset boundaries used by the pointer decoder.
  auto pointer = [](const Ref &a, const Ref &b) {
    return a.width() == 32 && (b.width() == 32 || b.width() == 64);
  };
  if (!pointer(hi, lo)) {
    if (ch && ch->isZero() && nl && nl->op == Op::ZExt)
      return zext(nl->a, nl->x + hi.width());
    // Only merge a neighbouring pair when doing so removes a node. Do
    // not rotate arbitrary concatenations or recurse along a deep spine.
    auto adjacent = [&](const Ref &a, const Ref &b) -> Ref {
      if (constant(a) && constant(b)) return bv(constant(a)->concat(*constant(b)));
      const Node *x = node(a), *y = node(b);
      if (x && y && x->op == Op::Extract && y->op == Op::Extract &&
          x->a == y->a && x->y == y->x + 1)
        return extract(x->a, x->x, y->y);
      return {};
    };
    if (nh && nh->op == Op::Concat && !pointer(nh->a, nh->b))
      if (Ref low = adjacent(nh->b, lo))
        return make({Op::Concat, nh->a, low});
    if (nl && nl->op == Op::Concat && !pointer(nl->a, nl->b))
      if (Ref high = adjacent(hi, nl->a))
        return make({Op::Concat, high, nl->b});
  }
  return make({Op::Concat, hi, lo});
}

// Both extract and its constant probe walk through single operands
// iteratively. Return true to continue on a smaller slice. Otherwise
// result holds the folded expression, or is empty if the rule failed.
bool Terms::sliceStep(const Node &n, Ref &e, unsigned &hi, unsigned &lo,
                      Ref &result, bool constants) {
  unsigned shift = 0;
  Ref base = n.a;
  // A low slice ignores any operand divisible by 2^(hi+1). For
  // subtraction only the subtrahend can be dropped. zeros walks its
  // own iterative worklist and never extracts terms.
  switch (n.op) {
  case Op::BVNot:
    if (hi < zeros(n.a))
      result = bv(APInt::getAllOnes(hi - lo + 1));
    return false;
  case Op::Sub:
  case Op::Add:
  case Op::BVAnd:
  case Op::BVOr:
  case Op::BVXor: {
    if (n.op != Op::BVAnd) {
      if (hi < zeros(n.b)) {
        e = n.a;
        return true;
      }
      if (n.op != Op::Sub && hi < zeros(n.a)) {
        e = n.b;
        return true;
      }
    }
    // For AND a zero operand is covered by zeros(e). An inverted
    // aligned value instead leaves the other operand unchanged.
    if (n.op == Op::BVAnd) {
      auto ones = [&](const Ref &v) {
        const Node *x = node(v);
        return x && x->op == Op::BVNot && hi < zeros(x->a);
      };
      if (ones(n.a)) {
        e = n.b;
        return true;
      }
      if (ones(n.b)) {
        e = n.a;
        return true;
      }
    }
    if (n.op == Op::Add) return false;
    if (n.op == Op::Sub) {
      // Low address bits are the negative displacement modulo 2^(hi+1).
      if (const APInt *c = constant(n.b); c && hi < zeros(n.a))
        result = bv((-*c).extractBits(hi - lo + 1, lo));
      return false;
    }
    const APInt *mask = constant(n.b);
    if (!mask) {
      mask = constant(n.a);
      base = n.b;
    }
    if (!mask)
      return false;
    APInt bits = mask->extractBits(hi - lo + 1, lo);
    if (n.op == Op::BVAnd ? bits.isAllOnes() : bits.isZero()) {
      e = base;
      return true;
    }
    if ((n.op == Op::BVAnd && bits.isZero()) || (n.op == Op::BVOr && bits.isAllOnes()))
      result = bv(bits);
    return false;
  }
  case Op::Extract:
    hi += n.y;
    lo += n.y;
    e = n.a;
    return true;
  case Op::Concat:
    if (hi < n.b.width()) {
      e = n.b;
      return true;
    }
    if (lo >= n.b.width()) {
      hi -= n.b.width();
      lo -= n.b.width();
      e = n.a;
      return true;
    }
    break;
  case Op::Mul:
  case Op::Shl:
    base = leftScale(n, shift);
    if (!base)
      return false;
    if (lo >= shift) {
      hi -= shift;
      lo -= shift;
      e = base;
      return true;
    }
    if (hi < shift) {
      result = bv(0, hi - lo + 1);
      return false;
    }
    break;
  case Op::AShr:
  case Op::LShr: {
    const APInt *amount = constant(n.b);
    if (!amount || amount->uge(n.a.width()))
      return false;
    shift = amount->getZExtValue();
    [[fallthrough]];
  }
  case Op::SExt:
  case Op::ZExt:
    if (hi < n.a.width() - shift) {
      hi += shift;
      lo += shift;
      e = n.a;
      return true;
    }
    if ((n.op == Op::ZExt || n.op == Op::LShr) && lo >= n.a.width() - shift) {
      result = bv(0, hi - lo + 1);
      return false;
    }
    break;
  default:
    return false;
  }

  // Only crossing a boundary needs recursion. Cap total splits, including
  // both branches of a shared concatenation, to bound work and stack use.
  if (!sliceDepth)
    sliceBudget = MaxFoldDepth;
  if (!sliceBudget)
    return false;
  --sliceBudget;
  FoldGuard guard(sliceDepth);
  auto part = [&](const Ref &x, unsigned h, unsigned l) {
    return constants ? extractConst(x, h, l) : extract(x, h, l);
  };
  if (n.op == Op::Concat) {
    unsigned w = n.b.width();
    if (Ref high = part(n.a, hi - w, 0))
      if (Ref low = part(n.b, w - 1, lo))
        result = concat(high, low);
  } else if (n.op == Op::Shl || n.op == Op::Mul) {
    if (Ref high = part(base, hi - shift, 0))
      result = concat(high, bv(0, shift - lo));
  } else {
    // The high bits are zero or copies of the original sign, even when
    // the entire slice is in the sign padding.
    unsigned top = n.a.width() - 1;
    unsigned start = lo >= top - shift ? top : lo + shift;
    if (Ref low = part(n.a, top, start)) {
      unsigned extra = hi - lo + 1 - low.width();
      result = n.op == Op::SExt || n.op == Op::AShr ? sext(low, extra) : zext(low, extra);
    }
  }
  return false;
}

Ref Terms::extractLeaf(const Ref &e, unsigned hi, unsigned lo) {
  if (const APInt *c = constant(e))
    return lo == 0 && hi + 1 == e.width() ? e : bv(c->extractBits(hi - lo + 1, lo));
  if (hi < zeros(e))
    return bv(0, hi - lo + 1);
  return {};
}

Ref Terms::extractConst(const Ref &root, unsigned hi, unsigned lo) {
  struct Item {
    Ref e;
    unsigned hi, lo;
  };
  Ref found;
  llvm::SmallVector<Item, 16> work{{root, hi, lo}};
  llvm::DenseSet<std::pair<const void *, uint64_t>> seen;
  while (!work.empty()) {
    auto [e, h, l] = work.pop_back_val();
    for (;;) {
      Ref v = extractLeaf(e, h, l);
      if (!v) {
        const Node *n = node(e);
        if (!n)
          return {};
        if (n->op == Op::Ite) {
          const Node *b = node(n->b), *c = node(n->c);
          if ((b && b->op == Op::Ite) || (c && c->op == Op::Ite)) {
            v = foldLeaves<ChoiceShape::Chain>(e, *n, [&](const APInt &a) {
              return a.extractBits(h - l + 1, l);
            });
          } else {
            uint64_t slice = (uint64_t(h) << 32) | l;
            if (!seen.insert({e.id(), slice}).second)
              break;
            work.push_back({n->c, h, l});
            e = n->b;
            continue;
          }
        } else if (sliceStep(*n, e, h, l, v, true))
          continue;
      }
      if (!v || (found && found != v))
        return {};
      found = v;
      break;
    }
  }
  return found;
}

// Keep in step with extractConst, which predicts where this folds to a
// constant without building terms.
Ref Terms::extract(const Ref &root, unsigned hi, unsigned lo) {
  Ref a = root;
  for (;;) {
    if (lo == 0 && hi + 1 == a.width()) return a;
    if (Ref v = extractLeaf(a, hi, lo)) return v;
    if (Ref r = lift(a, [&](const Ref &x) { return extract(x, hi, lo); }))
      return r;
    if (const Node *n = node(a)) {
      switch (n->op) {
      case Op::Ite: {
        // A field that is constant on both sides of a choice of structs, as
        // the pointer of { ptr, i64 } joined where only the i64 is not: the
        // pointer stays a choice of known objects, not one read from memory.
        // For nested choices only try the bounded constant projection.
        const Node *b = node(n->b), *c = node(n->c);
        if ((b && b->op == Op::Ite) || (c && c->op == Op::Ite)) {
          if (constant(n->b) || constant(n->c))
            if (Ref v = extractConst(a, hi, lo))
              return v;
          break;
        }
        // A projected pointer choice must expose its symbolic offsets too,
        // so range queries and finite-domain loads still see those offsets.
        // As in advancePointer, only immediate small object/offset pairs.
        if (a.width() == 64 || a.width() == 96) {
          unsigned w = a.width() - 32;
          auto pair = [&](const Ref &arm, const Node *shape) {
            return constant(arm) || (shape && shape->op == Op::Concat &&
                                    shape->a.width() == 32 && shape->b.width() == w);
          };
          if (pair(n->b, b) && pair(n->c, c) && within(n->b, 32) && within(n->c, 32)) {
            Ref guard = n->a, yes = n->b, no = n->c;
            return ite(guard, extract(yes, hi, lo), extract(no, hi, lo));
          }
        }
        if (Ref x = extractConst(n->b, hi, lo))
          if (Ref y = extractConst(n->c, hi, lo))
            return ite(n->a, x, y);
        break;
      }
      default: {
        Ref result;
        if (sliceStep(*n, a, hi, lo, result, false))
          continue;
        if (result)
          return result;
        break;
      }
      }
    }
    return make({Op::Extract, a, {}, {}, hi, lo});
  }
}

Ref Terms::zext(const Ref &a, unsigned n) {
  if (!n) return a;
  if (const APInt *ca = constant(a)) return bv(ca->zext(ca->getBitWidth() + n));
  if (Ref r = lift(a, [&](const Ref &x) { return zext(x, n); }))
    return r;
  // zext(zext(x, m), n) is zext(x, m + n) (#708).
  if (const Node *z = node(a); z && z->op == Op::ZExt)
    return zext(z->a, z->x + n);
  return make({Op::ZExt, a, {}, {}, n});
}
Ref Terms::sext(const Ref &a, unsigned n) {
  if (!n) return a;
  if (const APInt *ca = constant(a)) return bv(ca->sext(ca->getBitWidth() + n));
  if (Ref r = lift(a, [&](const Ref &x) { return sext(x, n); }))
    return r;
  if (unsignedBits(a) < a.width()) return zext(a, n);
  if (const Node *z = node(a)) {
    if (z->op == Op::SExt)
      return sext(z->a, z->x + n);
    if (z->op == Op::ZExt && z->x >= 1)
      return zext(z->a, z->x + n);
  }
  return make({Op::SExt, a, {}, {}, n});
}

std::pair<Ref, APInt> Terms::splitOffset(const Ref &e) const {
  if (const APInt *k = constant(e))
    return {Ref(), *k};
  if (const Node *n = node(e)) {
    if (n->op == Op::Add) {
      if (const APInt *k = constant(n->b))
        return {n->a, *k};
      if (const APInt *k = constant(n->a))
        return {n->b, *k};
    } else if (n->op == Op::Sub) {
      if (const APInt *k = constant(n->b))
        return {n->a, -(*k)};
    }
  }
  return {e, APInt(e.width(), 0)};
}

// A reduction over a permutation can leave the solver two long adder or
// XOR chains. Compare their leaves without rebuilding intermediate sums.
// Count visits across equalities so comparing every prefix stays linear,
// even if unfolding a shared DAG would take exponential work. Each node
// pays for two binary trees (one per side) including their leaves.
bool Terms::sameReduction(Ref a, Ref b) {
  const size_t limit = 4 * nodes.size();
  const Node *l = node(a), *r = node(b);
  while (l && r && l->op == r->op) {
    // Identical outer operations preserve equality. In particular, do
    // not distribute division over addition or compare truncated inputs.
    bool slice = l->op == Op::Extract && l->x == r->x && l->y == r->y;
    bool divide = (l->op == Op::SDiv || l->op == Op::UDiv) && l->b == r->b;
    if (!slice && !divide)
      break;
    if (reductionVisits >= limit)
      return false;
    ++reductionVisits;
    a = l->a;
    b = r->a;
    l = node(a);
    r = node(b);
  }
  if (!l || !r || l->op != r->op || (l->op != Op::Add && l->op != Op::BVXor) ||
      a.width() != b.width())
    return false;

  // Addition needs the same multiplicities, XOR only the same parity.
  // Constants combine at the reduction width, including modular wrap.
  bool isXor = l->op == Op::BVXor;
  APInt offset(a.width(), 0);
  llvm::SmallDenseMap<const void *, int64_t, 16> balance;
  llvm::SmallVector<Ref, 32> work;
  for (int sign : {1, -1}) {
    work.push_back(sign == 1 ? a : b);
    while (!work.empty()) {
      if (reductionVisits >= limit)
        return false;
      ++reductionVisits;
      Ref x = work.pop_back_val();
      if (const Node *n = node(x); n && n->op == l->op) {
        work.push_back(n->a);
        work.push_back(n->b);
      } else if (const APInt *v = constant(x)) {
        if (isXor)
          offset ^= *v;
        else if (sign > 0)
          offset += *v;
        else
          offset -= *v;
      } else if (isXor) {
        balance[x.id()] ^= 1;
      } else {
        balance[x.id()] += sign;
      }
    }
  }
  return offset.isZero() && llvm::all_of(balance, [](auto entry) { return !entry.second; });
}

std::optional<Terms::Bijection> Terms::bijection(const Ref &x) const {
  const Node *n = node(x);
  if (!n) return {};
  if (n->op == Op::BVNot)
    return Bijection{n->a, n->op, nullptr, false};
  if (n->op != Op::Add && n->op != Op::Sub && n->op != Op::BVXor && n->op != Op::Mul)
    return {};
  // Exactly the odd multipliers are units modulo two to the word width.
  if (const APInt *k = constant(n->a); k && (n->op != Op::Mul || (*k)[0]))
    return Bijection{n->b, n->op, k, true};
  if (const APInt *k = constant(n->b); k && (n->op != Op::Mul || (*k)[0]))
    return Bijection{n->a, n->op, k, false};
  return {};
}

APInt Terms::Bijection::map(const APInt &v, bool inverse) const {
  // Complement, XOR and k - x are their own inverses.
  if (op == Op::Mul) return v * (inverse ? k->multiplicativeInverse() : *k);
  if (op == Op::BVNot) return ~v;
  if (op == Op::BVXor) return v ^ *k;
  if (op == Op::Sub && constantLeft) return *k - v;
  return (op == Op::Add) != inverse ? v + *k : v - *k;
}

// Both choices select the same pair of values, possibly in reverse.
// Compare their Boolean selectors in the order of the selected values.
Ref Terms::compareChoices(Op op, const Node &a, const Node &b) {
  bool swap = a.b == b.c && a.c == b.b;
  if (!swap && (a.b != b.b || a.c != b.c))
    return {};
  const APInt *x = constant(a.b), *y = constant(a.c);
  if (!x || !y)
    return {};
  Ref left = a.a, right = swap ? lnot(b.a) : b.a;
  if (op == Op::Eq)
    return eq(left, right);
  bool less = op == Op::Slt || op == Op::Sle ? x->slt(*y) : x->ult(*y);
  if (!less)
    std::swap(left, right);
  return op == Op::Ult || op == Op::Slt ? land(left, lnot(right)) : lor(left, lnot(right));
}

Ref Terms::compareLeaves(const Ref &x, llvm::function_ref<bool(const APInt &)> predicate) {
  const Node *choice = node(x);
  const Node *yes = choice && choice->op == Op::Ite ? node(choice->b) : nullptr;
  const Node *no = choice && choice->op == Op::Ite ? node(choice->c) : nullptr;
  if (!((yes && yes->op == Op::Ite) || (no && no->op == Op::Ite)))
    return {};
  return foldLeaves<ChoiceShape::Dag>(x, *choice, predicate);
}

Ref Terms::eq(const Ref &a0, const Ref &b0) {
  if (a0 == b0) return boolean(true);
  Ref a = a0, b = b0;
  // Strip injective operations at the original width, including wrap.
  // Each step removes a node, so long chains need no recursion.
  while (a.isBV() && b.isBV()) {
    if (constant(a) || constant(b)) {
      Ref &x = constant(a) ? b : a, &c = constant(a) ? a : b;
      if (auto step = bijection(x)) {
        c = bv(step->map(*constant(c), /*inverse=*/true));
        x = step->input;
        continue;
      }
      const Node *n = node(x);
      if (n && (n->op == Op::Sub || n->op == Op::BVXor) && constant(c)->isZero()) {
        a = n->a;
        b = n->b;
        continue;
      }
      break;
    }
    const Node *x = node(a), *y = node(b);
    if (!x || !y || x->op != y->op)
      break;
    if (x->op == Op::Mul) {
      auto left = bijection(a), right = bijection(b);
      if (left && right && *left->k == *right->k) {
        a = left->input;
        b = right->input;
        continue;
      }
    }
    if ((x->op == Op::Add || x->op == Op::BVXor) && cancelAddend(*x, *y, a, b))
      continue;
    if (x->op == Op::BVNot || (x->op == Op::Sub && x->b == y->b)) {
      a = x->a;
      b = y->a;
    } else if (x->op == Op::Sub && x->a == y->a) {
      a = x->b;
      b = y->b;
    } else {
      if (x->op == Op::Ite)
        if (Ref r = compareChoices(Op::Eq, *x, *y))
          return r;
      break;
    }
  }
  if (a == b) return boolean(true);
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca && cb) return boolean(*ca == *cb);
  if (a.isBV() && b.isBV()) {
    if (!ca && !cb) {
      auto shlMulEqual = [&](const Ref &s, const Ref &m) {
        const Node *ns = node(s), *nm = node(m);
        if (!ns || ns->op != Op::Shl || !nm || nm->op != Op::Mul)
          return false;
        const APInt *c = constant(ns->b);
        if (!c || c->uge(s.width()))
          return false;
        const APInt *k = constant(nm->b);
        const Ref &y = k ? nm->a : nm->b;
        if (!k)
          k = constant(nm->a);
        return k && ns->a == y && k->isPowerOf2() && c->getZExtValue() == k->logBase2();
      };
      if (shlMulEqual(a, b) || shlMulEqual(b, a))
        return boolean(true);
      auto negMulEqual = [&](const Ref &subNode, const Ref &mulNode) {
        const Node *ns = node(subNode), *nm = node(mulNode);
        if (!ns || ns->op != Op::Sub || !nm || nm->op != Op::Mul)
          return false;
        const APInt *z = constant(ns->a);
        if (!z || !z->isZero())
          return false;
        const APInt *k = constant(nm->b);
        const Ref &y = k ? nm->a : nm->b;
        if (!k)
          k = constant(nm->a);
        return k && k->isAllOnes() && ns->b == y;
      };
      if (negMulEqual(a, b) || negMulEqual(b, a))
        return boolean(true);
      auto [ba, oa] = splitOffset(a);
      auto [bb, ob] = splitOffset(b);
      if (ba == bb)
        return boolean(oa == ob);
      const Node *na = node(a), *nb = node(b);
      if (na && nb) {
        if (na->op == nb->op && sameReduction(a, b))
          return boolean(true);
        if (na->op == nb->op && (na->op == Op::ZExt || na->op == Op::SExt)) {
          unsigned hi = a.width() - std::min(na->x, nb->x) - 1;
          return eq(extract(a, hi, 0), extract(b, hi, 0));
        }
        if (na->op == Op::Sub && nb->op == Op::Sub && na->b == nb->b)
          if (const APInt *c1 = constant(na->a), *c2 = constant(nb->a); c1 && c2)
            return boolean(*c1 == *c2);
      }
    }
    const Ref *c = ca ? &a : cb ? &b : nullptr;
    const Ref &x = ca ? b : a;
    if (c) {
      // Reject constants outside the image of the extension. For values
      // in range keep the shared extended operand. Narrowing equality to
      // the extracted bits can make the solver rebuild the same test.
      if (const Node *nx = node(x)) {
        const APInt &cv = *constant(*c);
        if (nx->op == Op::BVAnd || nx->op == Op::BVOr) {
          const APInt *mask = constant(nx->b);
          if (!mask)
            mask = constant(nx->a);
          if (mask && (nx->op == Op::BVAnd ? (cv & *mask) != cv : (cv | *mask) != cv))
            return boolean(false);
        }
        if ((nx->op == Op::ZExt && cv.getActiveBits() > nx->a.width()) ||
            (nx->op == Op::SExt && !cv.isSignedIntN(nx->a.width())))
          return boolean(false);
      }
      const Node *choice = node(x);
      if (Ref result = compareLeaves(x, [&](const APInt &v) { return v == *constant(*c); }))
        return result;

      // When one arm is constant, expose the guard only if the
      // other arm is small enough that its comparison cannot duplicate a
      // large data term.
      if (choice && choice->op == Op::Ite) {
        Ref guard = choice->a, yes = choice->b, no = choice->c;
        if (yes == *c && within(no, 32))
          return lor(guard, eq(no, *c));
        if (no == *c && within(yes, 32))
          return lor(lnot(guard), eq(yes, *c));
        // Comparing a different constant directly with a read can duplicate
        // work on a shared array choice even when the read has few nodes.
        if (constant(yes) && within(no, 32, Budget::NoReads))
          return land(lnot(guard), eq(no, *c));
        if (constant(no) && within(yes, 32, Budget::NoReads))
          return land(guard, eq(yes, *c));
      }
    }
  }
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return eq(x, y); }))
    return r;
  if (a.isBool()) {
    if (ca) return ca->isOne() ? b : lnot(b);
    if (cb) return cb->isOne() ? a : lnot(a);
    const Node *na = node(a), *nb = node(b);
    if (negates(a, b, nb))
      return boolean(false);
    if (na && nb && na->op == Op::Not && nb->op == Op::Not)
      return eq(na->a, nb->a);
  } else if (eqConcatDepth < MaxFoldDepth) {
    if (ca || cb) {
      // A constant against a concat compares part by part, so a pointer to a
      // known object is never equal to null or to another object's pointer.
      const Ref &c = ca ? a : b, &x = ca ? b : a;
      if (const Node *n = node(x); n && n->op == Op::Concat) {
        FoldGuard guardDepth(eqConcatDepth);
        unsigned w = n->b.width();
        return land(eq(extract(c, c.width() - 1, w), n->a), eq(extract(c, w - 1, 0), n->b));
      }
    } else {
      const Node *na = node(a), *nb = node(b);
      if (na && nb && na->op == Op::Concat && nb->op == Op::Concat &&
          na->b.width() == nb->b.width() &&
          (na->a == nb->a || na->b == nb->b ||
           (constant(na->a) && constant(nb->a)) ||
           (constant(na->b) && constant(nb->b)))) {
        FoldGuard guardDepth(eqConcatDepth);
        return land(eq(na->a, nb->a), eq(na->b, nb->b));
      }
    }
  }
  if (!a.isBool())
    if (Ref r = pushed(Op::Eq, a, b))
      return r;
  return makeComm(Op::Eq, a, b);
}

template <Terms::Op op>
Ref Terms::compare(const Ref &a, const Ref &b) {
  constexpr bool sign = op == Op::Slt || op == Op::Sle;
  constexpr bool inclusive = op == Op::Ule || op == Op::Sle;
  constexpr Op extension = sign ? Op::SExt : Op::ZExt;
  FOLD2(boolean((inclusive && *ca == *cb) || (sign ? ca->slt(*cb) : ca->ult(*cb))))
  if (Ref r = lift(a, b, [this](const Ref &x, const Ref &y) { return compare<op>(x, y); }))
    return r;
  if (a == b) return boolean(inclusive);

  // Nothing is below the minimum or above the maximum. For <= these
  // endpoints on the opposite sides instead make the result true.
  const APInt *min = inclusive ? ca : cb, *max = inclusive ? cb : ca;
  if ((min && (sign ? min->isMinSignedValue() : min->isZero())) ||
      (max && (sign ? max->isMaxSignedValue() : max->isAllOnes())))
    return boolean(inclusive);

  // At a one-value endpoint, the comparison fixes the operand.
  if (cb) {
    APInt low = sign ? APInt::getSignedMinValue(a.width()) : APInt(a.width(), 0);
    if (*cb == (inclusive ? low : low + 1))
      return eq(a, bv(low));
  }
  if (ca) {
    APInt high = sign ? APInt::getSignedMaxValue(b.width()) : APInt::getAllOnes(b.width());
    if (*ca == (inclusive ? high : high - 1))
      return eq(b, bv(high));
  }

  auto fits = [](const APInt &c, unsigned w) {
    return sign ? c.isSignedIntN(w) : c.getActiveBits() <= w;
  };
  const Node *na = node(a), *nb = node(b);
  if (na && nb && na->op == Op::Concat && nb->op == Op::Concat &&
      na->b.width() == nb->b.width() && eqConcatDepth < MaxFoldDepth) {
    FoldGuard guard(eqConcatDepth);
    if (na->a == nb->a)
      return compare<inclusive ? Op::Ule : Op::Ult>(na->b, nb->b);
    if (na->b == nb->b || (constant(na->a) && constant(nb->a)))
      return compare<op>(na->a, nb->a);
  }
  // Different high words decide the order. With matching high words
  // the low words compare unsigned even for a signed whole.
  if (const Node *n = ca ? nb : cb ? na : nullptr; n && n->op == Op::Concat)
    if (const APInt *prefix = constant(n->a)) {
      const APInt &k = ca ? *ca : *cb;
      APInt high = k.extractBits(prefix->getBitWidth(), n->b.width());
      if (*prefix != high)
        return boolean((sign ? prefix->slt(high) : prefix->ult(high)) != bool(ca));
      Ref low = bv(k.trunc(n->b.width()));
      return compare<inclusive ? Op::Ule : Op::Ult>(ca ? low : n->b, ca ? n->b : low);
    }
  if (na && nb && na->op == Op::Ite && nb->op == Op::Ite)
    if (Ref r = compareChoices(op, *na, *nb))
      return r;
  // A zero extension is nonnegative. Handle negative constants here,
  // then let the unsigned comparison check fit and narrow the constant.
  if (sign && ((na && na->op == Op::ZExt && cb) || (nb && nb->op == Op::ZExt && ca))) {
    if ((ca ? ca : cb)->isNegative())
      return boolean(ca != nullptr);
    return inclusive ? ule(a, b) : ult(a, b);
  }
  if (ca || cb) {
    const APInt &target = ca ? *ca : *cb;
    if (Ref folded = compareLeaves(ca ? b : a, [&](const APInt &v) {
          const APInt &lhs = ca ? target : v, &rhs = ca ? v : target;
          return (inclusive && lhs == rhs) || (sign ? lhs.slt(rhs) : lhs.ult(rhs));
        }))
      return folded;
  }
  if (na && na->op == extension) {
    if (nb && nb->op == extension) {
      unsigned hi = a.width() - std::min(na->x, nb->x) - 1;
      return compare<op>(extract(a, hi, 0), extract(b, hi, 0));
    }
    if (cb) {
      unsigned w = na->a.width();
      if (!fits(*cb, w)) return boolean(!sign || cb->isNonNegative());
      return compare<op>(na->a, bv(cb->trunc(w)));
    }
  } else if (ca && nb && nb->op == extension) {
    unsigned w = nb->a.width();
    if (!fits(*ca, w)) return boolean(sign && ca->isNegative());
    return compare<op>(bv(ca->trunc(w)), nb->a);
  } else if (sign && na && nb && na->op == Op::ZExt && nb->op == Op::ZExt &&
             na->x >= 1 && nb->x >= 1) {
    // Both sign bits are zero. The narrow operands are unsigned.
    return inclusive ? ule(a, b) : ult(a, b);
  }
  if (int o = order(a, b, inclusive, sign); o >= 0) return boolean(o);
  if (Ref r = pushed(op, a, b)) return r;
  return make({op, a, b});
}

Ref Terms::ult(const Ref &a, const Ref &b) { return compare<Op::Ult>(a, b); }
Ref Terms::ule(const Ref &a, const Ref &b) { return compare<Op::Ule>(a, b); }
Ref Terms::slt(const Ref &a, const Ref &b) { return compare<Op::Slt>(a, b); }
Ref Terms::sle(const Ref &a, const Ref &b) { return compare<Op::Sle>(a, b); }

Ref Terms::lnot(const Ref &a) {
  if (const APInt *ca = constant(a)) return boolean(ca->isZero());
  if (const Node *n = node(a); n && n->op == Op::Not) return n->a;
  return make({Op::Not, a});
}

bool Terms::negates(const Ref &c, const Ref &x, const Node *nx) const {
  if (nx && nx->op == Op::Not)
    return nx->a == c;
  const Node *nc = node(c);
  return nc && nc->op == Op::Not && nc->a == x;
}

bool Terms::excludesChoice(const Ref &guard, const Ref &inequality) const {
  auto unequal = [&](const Ref &term) -> const Node * {
    const Node *n = node(term);
    if (!n || n->op != Op::Not)
      return nullptr;
    n = node(n->a);
    return n && n->op == Op::Eq && n->a.isBV() ? n : nullptr;
  };
  const Node *cmp = unequal(inequality);
  if (!cmp)
    return false;
  // This is an optional contradiction proof. Bound all guard and choice
  // visits, including repeats and both operands, so growing a path cannot
  // cause quadratic rescans. An unfinished proof leaves the conjunction for
  // the solver. The budget leaves room for 128-arm membership checks.
  unsigned remaining = 1024;
  // Either operand may be the choice. Never expand comparisons into a
  // cross product of their arms: collect excluded values by term identity.
  for (const Ref &value : {cmp->a, cmp->b}) {
    const Node *root = node(value);
    if (!root || root->op != Op::Ite)
      continue;
    llvm::SmallPtrSet<const void *, 16> excluded;
    llvm::SmallVector<Ref, 16> work{guard, inequality};
    llvm::SmallPtrSet<const void *, 32> seen;
    while (!work.empty()) {
      if (!remaining)
        return false;
      --remaining;
      Ref at = work.pop_back_val();
      if (!seen.insert(at.id()).second)
        continue;
      const Node *n = node(at);
      if (n && n->op == Op::And) {
        work.push_back(n->a);
        work.push_back(n->b);
      } else if (const Node *eq = unequal(at)) {
        if (eq->a == value)
          excluded.insert(eq->b.id());
        if (eq->b == value)
          excluded.insert(eq->a.id());
      }
    }
    if (excluded.size() < 2)
      continue;
    work.push_back(value);
    seen.clear();
    bool covered = true;
    while (!work.empty()) {
      if (!remaining)
        return false;
      --remaining;
      Ref at = work.pop_back_val();
      if (excluded.contains(at.id()) || !seen.insert(at.id()).second)
        continue;
      const Node *n = node(at);
      if (!n || n->op != Op::Ite) {
        covered = false;
        break;
      }
      work.push_back(n->b);
      work.push_back(n->c);
    }
    if (covered)
      return true;
  }
  return false;
}

Ref Terms::land(const Ref &a, const Ref &b) {
  Ref lhs = a, rhs = b;
  for (;;) {
    if (isFalse(lhs) || isFalse(rhs)) return boolean(false);
    if (isTrue(lhs)) return rhs;
    if (isTrue(rhs) || lhs == rhs) return lhs;
    const Node *na = node(lhs), *nb = node(rhs);
    if ((na && na->op == Op::Not && na->a == rhs) || (nb && nb->op == Op::Not && nb->a == lhs))
      return boolean(false);
    // Either arm contradicts the negation of the whole disjunction.
    auto excludesArm = [&](const Node *n, const Ref &arm) {
      if (!n || n->op != Op::Not)
        return false;
      const Node *disj = node(n->a);
      return disj && disj->op == Op::Or && (disj->a == arm || disj->b == arm);
    };
    if (excludesArm(na, rhs) || excludesArm(nb, lhs))
      return boolean(false);
    // Absorption keeps a reloaded nullable pointer test equal to its guard.
    if (na && na->op == Op::Or && (na->a == rhs || na->b == rhs))
      return rhs;
    if (nb && nb->op == Op::Or && (nb->a == lhs || nb->b == lhs))
      return lhs;
    // Complement reduction: a and (not a or b) is a and b, a keeping its side.
    if (nb && nb->op == Op::Or) {
      if (negates(nb->a, lhs, na)) { rhs = nb->b; continue; }
      if (negates(nb->b, lhs, na)) { rhs = nb->a; continue; }
    }
    if (na && na->op == Op::Or) {
      if (negates(na->a, rhs, nb)) { lhs = na->b; continue; }
      if (negates(na->b, rhs, nb)) { lhs = na->a; continue; }
    }
    // Only land interns an ordered And, after checking this exact pair.
    // Rebuilding it under path facts need not scan the guard spine again.
    if (na && na->op == Op::And)
      if (Ref existing = memoFind({Op::And, lhs.id(), rhs.id(), nullptr, 0, 0}))
        return existing;
    // A join's guard: an arm c contradicts drops out, (x or y) and c being
    // y and c, so the guard is again the arm's spine the folds look up.
    if (na && na->op == Op::Or) {
      if (settles(na->a, rhs) < 0) { lhs = na->b; continue; }
      if (settles(na->b, rhs) < 0) { lhs = na->a; continue; }
    }
    // A condition the guard already has: g and c is g, and g and not c is
    // false, which prunes the edge while it is walked.
    if (int k = settles(lhs, rhs))
      return k > 0 ? lhs : boolean(false);
    if (int k = settles(rhs, lhs))
      return k > 0 ? rhs : boolean(false);
    if (excludesChoice(lhs, rhs) || excludesChoice(rhs, lhs))
      return boolean(false);
    return make({Op::And, lhs, rhs});
  }
}
Ref Terms::lor(const Ref &a, const Ref &b) {
  return disjoin(a, b, false);
}

Ref Terms::joinGuards(const Ref &a, const Ref &b) {
  return disjoin(a, b, true);
}

Ref Terms::disjoin(const Ref &a, const Ref &b, bool symmetricChains) {
  Ref lhs = a, rhs = b;
  for (;;) {
    if (isTrue(lhs) || isTrue(rhs)) return boolean(true);
    if (isFalse(lhs)) return rhs;
    if (isFalse(rhs) || lhs == rhs) return lhs;
    const Node *na = node(lhs), *nb = node(rhs);
    if ((na && na->op == Op::Not && na->a == rhs) ||
        (nb && nb->op == Op::Not && nb->a == lhs))
      return boolean(true);
    // Branches rejoining, as ESBMC's guard |= with the one-conjunct suffixes
    // it sees in practice: (p and x) or (p and y) is p and (x or y), so an
    // if/else diamond joins back to p, and p or (p and x) is p, as is
    // p or (x and p).
    bool andA = na && na->op == Op::And, andB = nb && nb->op == Op::And;
    if (andB && (nb->a == lhs || nb->b == lhs))
      return lhs;
    if (andA && (na->a == rhs || na->b == rhs))
      return rhs;
    // (not u or not v) or (u and v) is true, in either pairing and order: the
    // last arm of an if (u && v) join, once the first two have become
    // not u or not v.
    if (const Node *o = andB && na && na->op == Op::Or   ? na
                        : andA && nb && nb->op == Op::Or ? nb
                                                         : nullptr) {
      const Node *n = o == na ? nb : na;
      auto negated = [this](const Ref &c, const Ref &x) {
        const Node *nc = node(c), *nx = node(x);
        return (nc && nc->op == Op::Not && nc->a == x) || (nx && nx->op == Op::Not && nx->a == c);
      };
      if ((negated(o->a, n->a) && negated(o->b, n->b)) ||
          (negated(o->a, n->b) && negated(o->b, n->a)))
        return boolean(true);
    }
    // Complement reduction: a or (not a and b) is a or b, a keeping its side.
    if (andB) {
      if (negates(nb->a, lhs, na)) { rhs = nb->b; continue; }
      if (negates(nb->b, lhs, na)) { rhs = nb->a; continue; }
    }
    if (andA) {
      if (negates(na->a, rhs, nb)) { lhs = na->b; continue; }
      if (negates(na->b, rhs, nb)) { lhs = na->a; continue; }
    }
    if (andA && andB && lorDepth < MaxFoldDepth) {
      FoldGuard guard(lorDepth);
      if (na->a == nb->a)
        return land(na->a, disjoin(na->b, nb->b, symmetricChains));
      // Keep distinct path prefixes intact when a shared suffix alone
      // cannot settle the disjunction. Factoring it out can duplicate
      // work in the solver when those prefixes are also used elsewhere.
      if (na->b == nb->b && negates(na->a, nb->a, node(nb->a)))
        return na->b;
      if (na->a == nb->b)
        return land(na->a, disjoin(na->b, nb->a, symmetricChains));
      if (na->b == nb->a)
        return land(na->b, disjoin(na->a, nb->b, symmetricChains));
    }
    // Disjunction chains from if / else-if / else rejoin when the last two
    // arms collapse to their shared parent guard:
    // ((x or (p and c)) or (p and not c)) folds to (x or p), cascading up the
    // chain back to the guard before the cascade without rebuilding shared nodes.
    // other is a copy: the mirrored call passes lhs, which a fold reassigns.
    auto foldOrChain = [&](const Node *orNode, const Ref &orTerm, Ref other,
                           const Node *otherNode, bool otherAnd, bool &changed) -> Ref {
      Ref x = orNode->a, y = orNode->b;
      if ((symmetricChains && x == other) || y == other)
        return orTerm;
      const Node *nx = node(x), *ny = node(y);
      if ((symmetricChains && nx && nx->op == Op::Not && nx->a == other) ||
          (symmetricChains && otherNode && otherNode->op == Op::Not && otherNode->a == x) ||
          (ny && ny->op == Op::Not && ny->a == other) ||
          (otherNode && otherNode->op == Op::Not && otherNode->a == y))
        return boolean(true);
      bool andY = ny && ny->op == Op::And;
      if (otherAnd && (otherNode->a == y || (symmetricChains && otherNode->a == x)))
        return orTerm;
      if (andY && ny->a == other) {
        lhs = x;
        rhs = other;
        changed = true;
        return {};
      }
      if (andY && otherAnd && ny->a == otherNode->a) {
        const Node *nc1 = node(ny->b), *nc2 = node(otherNode->b);
        if ((nc1 && nc1->op == Op::Not && nc1->a == otherNode->b) ||
            (nc2 && nc2->op == Op::Not && nc2->a == ny->b)) {
          lhs = x;
          rhs = ny->a;
          changed = true;
          return {};
        }
      }
      return {};
    };
    if (na && na->op == Op::Or) {
      bool changed = false;
      if (Ref r = foldOrChain(na, lhs, rhs, nb, andB, changed))
        return r;
      if (changed)
        continue;
    }
    if (symmetricChains && nb && nb->op == Op::Or) {
      bool changed = false;
      if (Ref r = foldOrChain(nb, rhs, lhs, na, andA, changed))
        return r;
      if (changed)
        continue;
    }
    return make({Op::Or, lhs, rhs});
  }
}

// Guards grow as land(parent, condition), a chain down the left side; the
// folds look that far up it, enough for nested branches and constant per
// call.
static constexpr unsigned SpineBound = 64;

int Terms::conjunct(const Ref &g, const Ref &c) const {
  const Node *nc = nodeById(c.id());
  const void *e = g.id();
  for (unsigned i = 0; i < SpineBound; ++i) {
    const Node *n = nodeById(e);
    bool isAnd = n && n->op == Op::And;
    const void *lit = isAnd ? n->b.id() : e; // the bottom is a conjunct too
    if (lit == c.id())
      return 1;
    const Node *nl = nodeById(lit);
    if ((nc && nc->op == Op::Not && nc->a.id() == lit) ||
        (nl && nl->op == Op::Not && nl->a == c))
      return -1;
    if (!isAnd)
      return 0;
    e = n->a.id();
  }
  return 0;
}

int Terms::settles(const Ref &g, const Ref &c) const {
  const Node *nc = node(c), *n = nc;
  int sign = 1;
  if (n && n->op == Op::Not) {
    n = node(n->a);
    sign = -1;
  }
  if (!n || n->op != Op::And)
    return conjunct(g, c);
  const Ref targets[] = {n->a, n->b};
  const Node *targetNodes[] = {node(targets[0]), node(targets[1])};
  int found[] = {0, 0};
  Ref tail = g;
  // Match the condition and both children in the same bounded spine walk.
  // A whole-condition match still takes priority over either child.
  for (unsigned i = 0; i < SpineBound; ++i) {
    const Node *part = node(tail);
    bool isAnd = part && part->op == Op::And;
    const Ref &lit = isAnd ? part->b : tail;
    const Node *nl = node(lit);
    auto match = [&](const Ref &target, const Node *nt) {
      if (lit == target) return 1;
      return ((nt && nt->op == Op::Not && nt->a == lit) ||
              (nl && nl->op == Op::Not && nl->a == target)) ? -1 : 0;
    };
    if (int whole = match(c, nc)) return whole;
    for (unsigned j = 0; j < 2; ++j)
      if (!found[j]) found[j] = match(targets[j], targetNodes[j]);
    if (!isAnd) break;
    tail = part->a;
  }
  if (found[0] < 0 || found[1] < 0)
    return -sign;
  return found[0] > 0 && found[1] > 0 ? sign : 0;
}

Ref Terms::lxor(const Ref &a, const Ref &b) {
  const APInt *ca = constant(a), *cb = constant(b);
  if (ca) return ca->isOne() ? lnot(b) : b;
  if (cb) return cb->isOne() ? lnot(a) : a;
  if (a == b) return boolean(false);
  if (negates(a, b, node(b))) return boolean(true);
  return makeComm(Op::Xor, a, b);
}

Ref Terms::ite(const Ref &c0, const Ref &a0, const Ref &b0) {
  Ref c = c0, a = a0, b = b0;
  for (;;) {
    if (isTrue(c) || a == b) return a;
    if (isFalse(c)) return b;
    if (a.isBool()) {
      if (isTrue(a) && isFalse(b)) return c;
      if (isFalse(a) && isTrue(b)) return lnot(c);
    }
    // An arm that is an ite sharing the other arm merges into one condition,
    // so that a choice of constants (a phi of malloc's result and null) stays
    // one ite that split sees.
    if (const Node *n = node(a); n && n->op == Op::Ite && n->c == b) {
      c = land(c, n->a);
      a = n->b;
      continue;
    }
    if (const Node *n = node(b); n && n->op == Op::Ite && n->c == a) {
      c = land(lnot(c), n->a);
      b = a;
      a = n->b;
      continue;
    }
    // Each arm as its side of the condition sees it: given 0 < m, the arm
    // ite(m < 0, 0, m) is m (given). Once: the arms given returns need not
    // be ones it leaves alone, and rebuilding with them again never ended on
    // zero_sum5.
    if (!a.isBool()) {
      Ref p = given(a, c, true), q = given(b, c, false);
      if (p != a || q != b) {
        bool outer = inAssuming;
        inAssuming = true;
        Ref r = ite(c, p, q);
        inAssuming = outer;
        return r;
      }
    }
    if (const Node *nc = node(c); nc && nc->op == Op::Not) {
      if (Ref existing = memoFind({Op::Ite, nc->a.id(), b.id(), a.id(), 0, 0}))
        return existing;
    } else if (Ref notC = memoFind({Op::Not, c.id(), nullptr, nullptr, 0, 0})) {
      if (Ref existing = memoFind({Op::Ite, notC.id(), b.id(), a.id(), 0, 0}))
        return existing;
    }
    return make({Op::Ite, c, a, b});
  }
}

Ref Terms::choose(llvm::ArrayRef<std::pair<Ref, Ref>> arms) {
  assert(!arms.empty());
  if (arms.size() == 1)
    return arms[0].second;
  if (arms.size() == 2)
    return ite(arms[1].first, arms[1].second, arms[0].second);
  const Ref &first = arms[0].second;
  bool allSame = true;
  for (size_t i = 1; i < arms.size(); ++i)
    if (arms[i].second != first) {
      allSame = false;
      break;
    }
  if (allSame)
    return first;

  struct Group {
    Ref value;
    llvm::SmallVector<Ref, 4> conds;
  };
  llvm::SmallVector<Group, 8> groups;
  llvm::SmallDenseMap<const void *, unsigned, 16> index;
  for (const auto &[cond, val] : arms) {
    auto [it, inserted] = index.try_emplace(val.id(), groups.size());
    if (inserted)
      groups.push_back({val, {cond}});
    else
      groups[it->second].conds.push_back(cond);
  }
  // Keep the pairwise join's default. Grouping still needs one ite per
  // other value, but does not introduce the first arm's guard into the
  // expression: pairwise joins never tested that guard.
  Ref r = groups[0].value;
  for (unsigned g = 1; g < groups.size(); ++g) {
    Ref cond = groups[g].conds[0];
    for (size_t k = 1; k < groups[g].conds.size(); ++k)
      cond = lor(cond, groups[g].conds[k]);
    r = ite(cond, groups[g].value, r);
  }
  return r;
}

Ref Terms::addCarry(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->uadd_ov(*cb, o), boolean(o)))
  return makeComm(Op::UAddO, a, b);
}

bool Terms::fitsArithmetic(Op op, Ref a, Ref b) {
  if (rangesFit(op, a, b, {}))
    return true;
  // Ranges can miss known zero high bits, and stop at 64 bits.
  unsigned w = a.width();
  if (op == Op::UAddO)
    return unsignedBits(a) < w && unsignedBits(b) < w;
  if (op == Op::UMulO)
    return uint64_t(unsignedBits(a)) + unsignedBits(b) <= w;

  auto [x, sx] = effectiveWidth(a);
  auto [y, sy] = effectiveWidth(b);
  if (op == Op::SMulO)
    return uint64_t(x) + y + (!sx && !sy) <= w;
  // Two nonnegative signed values can never overflow subtraction.
  if (op == Op::SSubO && !sx && !sy)
    return true;
  // Otherwise both signed widths must leave a spare bit.
  return x + !sx < w && y + !sy < w;
}

Ref Terms::uaddo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->uadd_ov(*cb, o), boolean(o)))
  if (fitsArithmetic(Op::UAddO, a, b))
    return boolean(false);
  if (const APInt *c = ca ? ca : cb) {
    if (c->isZero())
      return boolean(false);
    const Ref &x = ca ? b : a;
    return ugt(x, bv(APInt::getMaxValue(x.width()) - *c));
  }
  return makeComm(Op::UAddO, a, b);
}
Ref Terms::saddo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->sadd_ov(*cb, o), boolean(o)))
  if (fitsArithmetic(Op::SAddO, a, b))
    return boolean(false);
  if (const APInt *c = ca ? ca : cb) {
    if (c->isZero())
      return boolean(false);
    const Ref &x = ca ? b : a;
    unsigned w = x.width();
    if (c->isStrictlyPositive())
      return sgt(x, bv(APInt::getSignedMaxValue(w) - *c));
    return slt(x, bv(APInt::getSignedMinValue(w) - *c));
  }
  return makeComm(Op::SAddO, a, b);
}
Ref Terms::usubo(const Ref &a, const Ref &b) {
  return ult(a, b);
}
Ref Terms::ssubo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->ssub_ov(*cb, o), boolean(o)))
  if (fitsArithmetic(Op::SSubO, a, b))
    return boolean(false);
  if (a == b)
    return boolean(false);
  unsigned w = a.width();
  if (cb) {
    if (cb->isZero())
      return boolean(false);
    if (cb->isStrictlyPositive())
      return slt(a, bv(APInt::getSignedMinValue(w) + *cb));
    return sgt(a, bv(APInt::getSignedMaxValue(w) + *cb));
  }
  if (ca) {
    if (ca->isNonNegative())
      return slt(b, bv(*ca - APInt::getSignedMaxValue(w)));
    return sgt(b, bv(*ca - APInt::getSignedMinValue(w)));
  }
  return make({Op::SSubO, a, b});
}
Ref Terms::umulo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->umul_ov(*cb, o), boolean(o)))
  if (fitsArithmetic(Op::UMulO, a, b))
    return boolean(false);
  if (const APInt *c = ca ? ca : cb) {
    if (c->ule(1))
      return boolean(false);
    const Ref &x = ca ? b : a;
    return ugt(x, bv(APInt::getMaxValue(x.width()).udiv(*c)));
  }
  return makeComm(Op::UMulO, a, b);
}
Ref Terms::smulo(const Ref &a, const Ref &b) {
  bool o;
  FOLD2(((void)ca->smul_ov(*cb, o), boolean(o)))
  if (fitsArithmetic(Op::SMulO, a, b))
    return boolean(false);
  if (const APInt *c = ca ? ca : cb) {
    if (c->isZero())
      return boolean(false);
    const Ref &x = ca ? b : a;
    unsigned w = x.width();
    APInt smin = APInt::getSignedMinValue(w);
    // Check -1 before +1: at width 1, bit pattern 1 is -1 (INT_MIN).
    if (c->isAllOnes())
      return eq(x, bv(smin));
    if (c->isOne())
      return boolean(false);
    APInt smax = APInt::getSignedMaxValue(w);
    if (c->isStrictlyPositive())
      return lor(slt(x, bv(smin.sdiv(*c))), sgt(x, bv(smax.sdiv(*c))));
    return lor(slt(x, bv(smax.sdiv(*c))), sgt(x, bv(smin.sdiv(*c))));
  }
  return makeComm(Op::SMulO, a, b);
}
#undef FOLD2

std::vector<Ref> Terms::readIndices(const Ref &array) const {
  std::vector<Ref> result;
  for (; indexedEntries < entries.size(); ++indexedEntries) {
    const Node &n = entries[indexedEntries].n;
    if (n.op == Op::Select)
      readEntries[n.a.id()].push_back(indexedEntries);
  }
  if (auto it = readEntries.find(array.id()); it != readEntries.end()) {
    result.reserve(it->second.size());
    for (uint32_t i : it->second)
      result.push_back(entries[i].n.b);
  }
  return result;
}

Ref Terms::select(const Ref &array, const Ref &index) {
  if (!constant(index))
    return uncached(array, index);
  auto key = std::make_pair(array.id(), index.id());
  if (auto it = pinnedSelects.find(key); it != pinnedSelects.end())
    return it->second;
  if (auto it = selects.find(key); it != selects.end())
    return it->second;
  Ref r = uncached(array, index);
  selects.try_emplace(key, r);
  return r;
}

bool Terms::differentPrefix(const Ref &index, const APInt &value) {
  if (const Node *n = node(index); n && n->op == Op::Concat)
    if (const APInt *prefix = constant(n->a))
      return *prefix != value.extractBits(prefix->getBitWidth(), n->b.width());
  return false;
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
  const Node *last = node(arr);
  if (last && last->op == Op::Store && last->b == index)
    return last->c;
  struct Location { Ref prefix, base; APInt offset; };
  auto location = [this](Ref at) {
    Ref prefix;
    // Compare offsets only under an identical concatenated prefix.
    if (const Node *n = node(at); n && n->op == Op::Concat) {
      prefix = n->a;
      at = n->b;
    }
    APInt offset(at.width(), 0);
    for (unsigned budget = 8; budget; --budget) {
      const Node *n = node(at);
      if (!n) break;
      if (n->op == Op::Add && constant(n->b)) {
        offset += *constant(n->b);
        at = n->a;
      } else if (n->op == Op::Add && constant(n->a)) {
        offset += *constant(n->a);
        at = n->b;
      } else if (n->op == Op::Sub && constant(n->b)) {
        offset -= *constant(n->b);
        at = n->a;
      } else break;
    }
    if (const APInt *c = constant(at)) {
      offset += *c;
      at = {};
    }
    return Location{prefix, at, std::move(offset)};
  };
  // Compare modular displacements only under a common base. Different
  // constant object prefixes cannot alias regardless of the displacement.
  auto peel = [&](Ref &from, const Ref &stop, const Location &wanted, unsigned budget) -> Ref {
    for (; budget && from != stop; --budget) {
      const Node *n = node(from);
      if (!n || n->op != Op::Store)
        break;
      if (n->b == index)
        return n->c;
      Location at = location(n->b);
      if (at.prefix == wanted.prefix && at.base == wanted.base &&
          at.offset.getBitWidth() == wanted.offset.getBitWidth()) {
        if (at.offset == wanted.offset)
          return n->c;
      } else if (at.prefix && !wanted.prefix && !wanted.base) {
        if (!differentPrefix(n->b, wanted.offset))
          break;
      } else if (wanted.prefix && !at.prefix && !at.base) {
        if (!differentPrefix(index, at.offset))
          break;
      } else {
        if (!at.prefix || !wanted.prefix || at.prefix.width() != wanted.prefix.width())
          break;
        const APInt *x = constant(at.prefix), *y = constant(wanted.prefix);
        if (!x || !y || *x == *y)
          break;
      }
      from = n->a;
    }
    return {};
  };
  if (last && last->op == Op::Store && index.isBV() && !constant(index)) {
    if (Ref hit = peel(arr, {}, location(index), 16))
      return hit;
    last = node(arr);
  }
  if (last && last->op == Op::Ite) {
    const Node *yes = node(last->b), *no = node(last->c);
    bool left = yes && yes->op == Op::Store, right = no && no->op == Op::Store;
    if (left && right && yes->b == index && no->b == index)
      return ite(last->a, yes->c, no->c);
    // Keep constant reads on read()'s shared budget and guard policy.
    if (index.isBV() && (left || right) && ((left && right) || !constant(index))) {
      Location wanted = location(index);
      Ref a = last->b, b = last->c;
      Ref x = peel(a, b, wanted, 8), y = peel(b, last->b, wanted, 8);
      if (x && y)
        return ite(last->a, x, y);
      if (!constant(index) && selectDepth < MaxFoldDepth) {
        // Stop on the first hit. Only look through the older writes to
        // establish that the opposite arm is the original array.
        auto over = [this](Ref from, Ref base) {
          for (unsigned i = 0; i < 8; ++i) {
            const Node *n = node(from);
            if (!n || n->op != Op::Store)
              return false;
            from = n->a;
            if (from == base)
              return true;
          }
          return false;
        };
        FoldGuard depth(selectDepth);
        if (a == last->c || b == last->b)
          return select(a == last->c ? last->c : last->b, index);
        if (x && over(last->b, last->c))
          return ite(last->a, x, select(last->c, index));
        if (y && over(last->c, last->b))
          return ite(last->a, select(last->b, index), y);
      }
    }
  }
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
  if (const Node *n = node(arr); n && n->op == Op::Ite && selectDepth < MaxFoldDepth) {
    const Node *nb = node(n->b), *nc = node(n->c);
    bool flat = (!nb || nb->op != Op::Ite) && (!nc || nc->op != Op::Ite);
    if (flat && ((!lambdas.empty() && (lambdas.count(n->b.id()) || lambdas.count(n->c.id()))) ||
                 (filled.count(n->b.id()) && filled.count(n->c.id())))) {
      FoldGuard guard(selectDepth);
      Ref c = n->a, b = n->b, d = n->c;
      return ite(c, select(b, index), select(d, index));
    }
  }
  // At this index, replacing the havoc base by its old array changes only
  // the outside value. Stores and choices commute with that replacement.
  // Both arrays stay native solver arrays, with no equation per read.
  if (auto u = under.find(arr.id()); u != under.end() && u->second.size() == 1) {
    auto l = lambdas.find(u->second.front().id());
    if (l != lambdas.end() && l->second.inside &&
        !lambdas.count(l->second.below.id()) && !under.count(l->second.below.id())) {
      Ref in = l->second.inside(index);
      if (isTrue(in))
        return make({Op::Select, arr, index});
      Ref old = select(rewriteArray(arr, preservedArrays), index);
      return isFalse(in) ? old : ite(in, make({Op::Select, arr, index}), old);
    }
  }
  // All partitions of one write agree inside its range. Outside, each
  // keeps its own old bytes. At this index both substitutions commute
  // with every intervening store or array choice, so only one writer
  // needs a defining equation even when the read has many candidates.
  if (auto u = under.find(arr.id());
      u != under.end() && u->second.size() > 1 && selectDepth < MaxFoldDepth) {
    if (Ref common = sharedWrite.lookup(arr.id())) {
      FoldGuard guard(selectDepth);
      Ref in = inWrite.at(common.id())(index);
      if (isTrue(in))
        return select(rewriteArray(arr, writtenArrays), index);
      Ref old = select(rewriteArray(arr, preservedArrays), index);
      return isFalse(in) ? old : ite(in, select(rewriteArray(arr, writtenArrays), index), old);
    }
    // Constant indices already share a cached read and native store
    // lookups. Leave those choices intact for the array solver.
    if (!constant(index)) {
      // This symbolic read would constrain every reachable lambda at
      // this index. Read the joined arrays as scalars instead. Stop once
      // a single definition suffices, keeping ordinary store chains native.
      FoldGuard guard(selectDepth);
      return reduce(arr, index);
    }
  }
  // Only a newly interned select needs the preservation equations.
  size_t before = entries.size();
  Ref r = make({Op::Select, arr, index});
  if (!lambdas.empty() && entries.size() != before && under.count(arr.id())) {
    llvm::SmallVector<Ref, 8> work{arr};
    while (!work.empty()) {
      Ref cur = work.pop_back_val();
      if (!constrained.insert({cur.id(), index.id()}).second)
        continue;
      if (lambdas.count(cur.id())) {
        // A havoc definition itself contains a select of cur. Its presence
        // does not mean the preservation equation has been asserted.
        // Built as is: eq() may rewrite the select under the definition's
        // own guard (pushed) into the definition, which leaves it free.
        Ref read = make({Op::Select, cur, index}), def = reduce(cur, index);
        if (read != def)
          addDefinition(makeComm(Op::Eq, read, def));
      } else if (auto u = under.find(cur.id()); u != under.end()) {
        llvm::SmallVector<Ref, 2> kids = u->second;
        for (const Ref &k : kids)
          work.push_back(k);
      }
    }
  }
  return r;
}

void Terms::shareWrite(const Ref &array, Ref &representative, Def inRange) {
  if (!representative) {
    representative = array;
    inWrite.try_emplace(array.id(), std::move(inRange));
  }
  sharedWrite.try_emplace(array.id(), representative);
  writtenArrays.try_emplace(array.id(), representative);
  preservedArrays.try_emplace(array.id(), lambdas.at(array.id()).below);
}

Ref Terms::rewriteArray(const Ref &array, llvm::DenseMap<const void *, Ref> &replacements) {
  auto known = [&](const Ref &a) {
    return replacements.count(a.id()) || !under.count(a.id());
  };
  auto value = [&](const Ref &a) {
    auto it = replacements.find(a.id());
    return it == replacements.end() ? a : it->second;
  };
  llvm::SmallVector<Ref, 16> work{array};
  while (!work.empty()) {
    Ref a = work.back();
    if (known(a)) {
      work.pop_back();
      continue;
    }
    const Node n = *node(a);
    if (n.op == Op::Store) {
      if (!known(n.a)) {
        work.push_back(n.a);
        continue;
      }
      replacements.try_emplace(a.id(), store(value(n.a), n.b, n.c));
    } else {
      assert(n.op == Op::Ite);
      if (!known(n.b)) {
        work.push_back(n.b);
        continue;
      }
      if (!known(n.c)) {
        work.push_back(n.c);
        continue;
      }
      replacements.try_emplace(a.id(), ite(n.a, value(n.b), value(n.c)));
    }
    work.pop_back();
  }
  return value(array);
}

Ref Terms::havoc(const camada::SMTSortRef &sort, const std::string &name,
                 const Ref &below, Def inside, std::function<bool(const Ref &)> misses) {
  Ref r(s.mkSymbol(name, sort));
  // The self select is free inside the range. Equating it to this
  // definition constrains only the elements that havoc must preserve.
  auto def = [=, this](const Ref &index) {
    Ref in = inside(index);
    if (isFalse(in))
      return select(below, index);
    Ref arbitrary = make({Op::Select, r, index});
    return isTrue(in) ? arbitrary : ite(in, arbitrary, select(below, index));
  };
  if (!misses)
    misses = [=, this](const Ref &index) { return isFalse(inside(index)); };
  lambdas.emplace(r.id(), Lambda{std::move(def), below, std::move(misses), std::move(inside)});
  preservedArrays.try_emplace(r.id(), below);
  return r;
}

Ref Terms::lambda(const camada::SMTSortRef &sort, const std::string &name, Def def,
                  const Ref &below, std::function<bool(const Ref &)> misses) {
  Ref r(s.mkSymbol(name, sort));
  lambdas.emplace(r.id(), Lambda{std::move(def), below, std::move(misses), {}});
  return r;
}

Ref Terms::reduce(const Ref &l, const Ref &index) {
  if (auto it = reduced.find({l.id(), index.id()}); it != reduced.end())
    return it->second.second;
  Ref r;
  if (auto it = lambdas.find(l.id()); it != lambdas.end()) {
    r = it->second.def(index);
  } else {
    const Node n = *node(l);
    if (n.op == Op::Ite) {
      Ref yes = select(n.b, index);
      Ref no = select(n.c, index);
      r = ite(n.a, yes, no);
    } else {
      assert(n.op == Op::Store);
      r = ite(eq(n.b, index), n.c, select(n.a, index));
    }
  }
  reduced.try_emplace({l.id(), index.id()}, index, r);
  return r;
}

// Iterative postorder for deep guards. The caller resolves leaves and
// memoized results, and records each node once all its children are ready.
template <bool scalarOnly, typename Resolve, typename Finish>
Ref Terms::rebuildDag(Ref e, Resolve known, Finish finish) const {
  llvm::SmallVector<Ref, 32> pending{e};
  while (!pending.empty()) {
    Ref x = pending.back();
    if (known(x)) {
      pending.pop_back();
      continue;
    }
    const Node *n = node(x);
    if (!n || (scalarOnly && ((!x.isBool() && !x.isBV()) ||
                              n->op == Op::Select || n->op == Op::Store)))
      return {};
    Ref kids[3] = {n->a, n->b, n->c}, now[3];
    bool ready = true;
    for (unsigned j = 0; j < 3; ++j)
      if (kids[j] && !(now[j] = known(kids[j]))) {
        pending.push_back(kids[j]);
        ready = false;
      }
    if (!ready)
      continue;
    pending.pop_back();
    finish(x, *n, now[0], now[1], now[2]);
  }
  return known(e);
}

Ref Terms::substitute(const Ref &e, const Ref &from, const Ref &to) {
  // A symbol cannot occur beneath an entry made before its birth.
  // Its first possible user has exactly that index. Other replacements
  // (including compound terms) still use the ordinary structural walk.
  auto symbol = symbols.find(from.id());
  uint32_t birth = symbol == symbols.end() ? 0 : symbol->second.birth;
  auto &slot = freeOf[from.id()];
  if (!slot)
    slot = std::make_unique<llvm::DenseSet<const void *>>();
  llvm::DenseSet<const void *> &same = *slot;
  llvm::DenseMap<const void *, Ref> done;
  // What x becomes, or null while its operands are pending.
  auto known = [&](const Ref &x) -> Ref {
    if (x == from)
      return to;
    if (birth) {
      auto entry = nodes.find(x.id());
      if (entry == nodes.end() || entry->second.idx < birth)
        return x;
    } else if (!node(x))
      return x;
    if (same.count(x.id()))
      return x;
    auto it = done.find(x.id());
    return it == done.end() ? Ref() : it->second;
  };
  auto finish = [&](Ref x, const Node &n, Ref a, Ref b, Ref c) {
    if (a == n.a && b == n.b && c == n.c)
      freeOfEntries += same.insert(x.id()).second;
    else
      done.try_emplace(x.id(), rebuild(n, a, b, c));
  };
  return rebuildDag<false>(e, known, finish);
}

Ref Terms::copyScalar(Ref e, Terms &destination,
                      llvm::DenseMap<const void *, Ref> &copies) const {
  auto known = [&](Ref x) -> Ref {
    if (auto it = copies.find(x.id()); it != copies.end())
      return it->second;
    if (isTrue(x) || isFalse(x))
      return destination.boolean(isTrue(x));
    if (const APInt *value = constant(x))
      return destination.bv(*value);
    return {};
  };
  auto finish = [&](Ref x, const Node &n, Ref a, Ref b, Ref c) {
    copies.try_emplace(x.id(), destination.rebuild(n, a, b, c));
  };
  return rebuildDag<true>(e, known, finish);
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
  case Op::SSubO: return ssubo(a, b);
  case Op::UMulO: return umulo(a, b);
  case Op::SMulO: return smulo(a, b);
  case Op::Select: return select(a, b);
  case Op::Store: return store(a, b, c);
  }
  llvm_unreachable("operation");
}

Ref Terms::read(Ref &arr, const APInt &i, unsigned &steps, Join join) {
  const Node *n = steps ? node(arr) : nullptr;
  for (; steps > 0; --steps) {
    if (n && n->op == Op::Ite) {
      --steps;
      Ref guard = n->a, a = n->b, b = n->c;
      // Memory joins leave expensive arithmetic in arrays. Rebuilding a byte
      // choice under such a guard exposes that arithmetic at every read.
      if (join == Join::Check && arithmetic(guard))
        return {};
      if (join == Join::Check || join == Join::Rebuild) {
        Ref x = read(a, i, steps, join), y = x ? read(b, i, steps, join) : Ref();
        return !y ? Ref() : join == Join::Check ? x : ite(guard, x, y);
      }
      if (join == Join::Top || join == Join::Same) {
        // Sides that reach one array past stores at other indices read
        // the same value from it. Visit that shared tail once, including
        // during a same-value search, rather than spending the budget twice.
        auto past = [&](Ref &x) {
          for (const Node *m = node(x); steps && m && m->op == Op::Store; m = node(x), --steps) {
            const APInt *cs = constant(m->b);
            if (cs ? *cs == i : !differentPrefix(m->b, i))
              return;
            x = m->a;
          }
        };
        past(a);
        past(b);
        if (a == b) {
          if (join == Join::Same)
            return read(a, i, steps, Join::Same);
          // A byte unchanged by the choices below needs no guard in its
          // value, even when those guards contain expensive arithmetic.
          unsigned sameSteps = steps;
          Ref sameArray = a;
          if (Ref same = read(sameArray, i, sameSteps, Join::Same))
            return same;
          unsigned dry = steps;
          Ref c = a;
          if (read(c, i, dry, Join::Check))
            return read(a, i, steps, Join::Rebuild);
          // Reuse an earlier read of the common array. On a miss, keep
          // the original array so later reads still share its stores.
          auto it = selects.find({a.id(), bv(i).id()});
          return it == selects.end() ? Ref() : it->second;
        }
      }
      Ref x = read(a, i, steps, Join::Same), y = x ? read(b, i, steps, Join::Same) : Ref();
      // A flushed object can use a constant array for its most common
      // byte. The other bytes fold through stores, but this byte may come
      // from the array default on either side. Recover the outer choice
      // when each side has a single value, so concat can reassemble the
      // word. Nested Same searches must still agree without a guard.
      if (join == Join::Top && y)
        return ite(guard, x, y);
      return y && x == y ? x : Ref();
    }
    if (!n || n->op != Op::Store)
      break;
    const APInt *cs = constant(n->b);
    if (!cs && !differentPrefix(n->b, i))
      break;
    if (cs && *cs == i)
      return n->c;
    arr = n->a;
    n = n->x ? &entries[n->x - 1].n : node(arr);
  }
  auto it = filled.find(arr.id());
  return it != filled.end() ? it->second.second : Ref();
}

template <class F>
bool Terms::allScalarNodes(llvm::ArrayRef<Ref> roots, F accept) const {
  llvm::DenseSet<const void *> seen;
  llvm::SmallVector<Ref, 32> pending(roots.begin(), roots.end());
  while (!pending.empty()) {
    Ref r = pending.pop_back_val();
    if (!r || !seen.insert(r.id()).second)
      continue;
    const Node *n = node(r);
    if (!n || n->op == Op::Select)
      continue;
    if (!accept(n))
      return false;
    pending.append({n->a, n->b, n->c});
  }
  return true;
}

void Terms::comparisons(llvm::ArrayRef<Ref> roots,
                        llvm::function_ref<void(Ref, Ref, bool)> visit) const {
  allScalarNodes(roots, [&](const Node *n) {
    if (n->op == Op::Slt || n->op == Op::Sle)
      visit(n->a, n->b, true);
    if (n->op == Op::Ult || n->op == Op::Ule)
      visit(n->a, n->b, false);
    return true;
  });
}

bool Terms::linearStep(llvm::ArrayRef<Ref> roots) const {
  return allScalarNodes(roots, [&](const Node *n) {
    switch (n->op) {
    case Op::Mul: case Op::UMulO: case Op::SMulO: {
      auto shiftScale = [](const APInt *c) {
        return c && (c->isPowerOf2() || (-*c).isPowerOf2());
      };
      if (!shiftScale(constant(n->a)) && !shiftScale(constant(n->b)))
        return false;
      break;
    }
    case Op::UDiv: case Op::SDiv: case Op::URem: case Op::SRem: {
      const APInt *d = constant(n->b);
      if (!d || !d->isPowerOf2())
        return false;
      break;
    }
    case Op::Shl: case Op::LShr: case Op::AShr:
      if (!constant(n->b))
        return false;
      break;
    default:
      break;
    }
    return true;
  });
}

bool Terms::guardStrides(const Ref &e, bool guard, bool *hasArithmetic) {
  enum : unsigned {
    Nonlinear = 1, ValueArithmetic = 2, ComplexChoice = 4, AnyArithmetic = 8,
    All = Nonlinear | ValueArithmetic | ComplexChoice
  };
  if (hasArithmetic)
    *hasArithmetic = false;
  if (!e || e.entry())
    return true;
  auto inner = [this](const void *p) -> const Node * {
    if (!p || Term::constantId(p))
      return nullptr;
    auto it = nodes.find(p);
    if (it == nodes.end())
      return nullptr;
    const Node &n = entries[it->second.idx].n;
    return n.op == Op::Select ? nullptr : &n;
  };
  auto known = [&](const void *p) { return !inner(p) || strides.count(p); };
  auto value = [&](const void *p) { return inner(p) ? strides.lookup(p) : 0u; };
  llvm::SmallVector<const void *, 32> stack{e.id()};
  while (!stack.empty()) {
    const void *p = stack.back();
    if (known(p)) {
      stack.pop_back();
      continue;
    }
    const Node &n = *inner(p);
    bool arithmetic = n.op == Op::Mul || n.op == Op::UDiv || n.op == Op::SDiv ||
                      n.op == Op::URem || n.op == Op::SRem;
    bool hard = arithmetic;
    if (n.op == Op::Mul) {
      const APInt *a = constant(n.a), *b = constant(n.b);
      hard = !((a && a->isPowerOf2()) || (b && b->isPowerOf2()));
    }
    // A nonlinear root already decides the result, without visiting its DAG.
    if (hard) {
      stack.pop_back();
      strides.try_emplace(p, Nonlinear | AnyArithmetic);
      arith.try_emplace(p, true);
      continue;
    }
    const void *kids[] = {n.a.id(), n.b.id(), n.c.id()};
    bool ready = true;
    for (const void *k : kids)
      if (k && !known(k)) {
        stack.push_back(k);
        ready = false;
      }
    if (!ready)
      continue;
    stack.pop_back();
    unsigned flags = arithmetic ? ValueArithmetic | AnyArithmetic : 0u;
    if (n.op == Op::Ite && (!constant(n.b) || !constant(n.c)))
      flags |= ComplexChoice;
    // An ITE guard is shared by the byte choices, so only nonlinear
    // arithmetic there disqualifies it. Its value arms stay simple.
    for (unsigned i = 0; i < 3; ++i)
      flags |= value(kids[i]) &
               (AnyArithmetic | (n.op == Op::Ite && i == 0 ? Nonlinear : All));
    strides.try_emplace(p, flags);
    arith.try_emplace(p, flags & AnyArithmetic);
  }
  unsigned flags = value(e.id());
  if (hasArithmetic)
    *hasArithmetic = flags & AnyArithmetic;
  return !(flags & (guard ? Nonlinear : All));
}

bool Terms::arithmetic(const Ref &e) {
  if (!e || e.entry())
    return false;
  // Iterative, as an ite chain can be deeper than the stack. A read from an
  // array is a leaf: what was stored there is the solver's business only
  // when the read needs it.
  auto inner = [this](const void *p) -> const Node * {
    if (!p || Term::constantId(p))
      return nullptr;
    auto it = nodes.find(p);
    if (it == nodes.end())
      return nullptr;
    const Node &n = entries[it->second.idx].n;
    return n.op == Op::Select ? nullptr : &n;
  };
  auto own = [](const Node &n) {
    return n.op == Op::Mul || n.op == Op::UDiv || n.op == Op::SDiv || n.op == Op::URem ||
           n.op == Op::SRem;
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

void Terms::setReadRanges(bool enabled) {
  if (arrayReadRanges == enabled)
    return;
  givenEpoch += 2;
  arrayReadRanges = enabled;
  lastSelection.reset();
  ranges.clear();
  sranges.clear();
  clearScratch();
}

Terms::ReadValues Terms::selectValues(const Node &read, Known known) {
  if (!arrayReadRanges)
    return {};
  llvm::SmallVector<Ref, 8> values, pending{read.a};
  llvm::DenseSet<const void *> seen;
  // Memory's byte-array indices include an object id and can exceed 64
  // bits. Disagreement in any word, including its stride residue, proves
  // the full indices unequal; equality needs every word to be singleton.
  llvm::SmallVector<std::optional<Range>, 2> index;
  for (unsigned low = 0; low < read.b.width(); low += 64)
    index.push_back(rangeOf(extract(read.b, std::min(low + 63, read.b.width() - 1), low), known));
  // A constant store index has the same range on every path. For a
  // symbolic index the store's own bounds might have changed even when
  // the read's bounds did not. Never cache those traversals.
  if (lastSelection && lastSelection->read == &read && lastSelection->index == index)
    return lastSelection->values;
  bool constantStores = true;
  while (!pending.empty()) {
    Ref array = pending.pop_back_val();
    if (!seen.insert(array.id()).second)
      continue;
    if (Ref value = filledWith(array)) {
      values.push_back(value);
      continue;
    }
    const Node *n = node(array);
    if (!n)
      return {};
    if (n->op == Op::Ite) {
      pending.append({n->b, n->c});
      continue;
    }
    if (n->op != Op::Store)
      return {};
    constantStores &= constant(n->b) != nullptr;
    bool disjoint = false, same = true;
    for (unsigned part = 0; part < index.size(); ++part) {
      // Without the read's range in this word, the write's cannot show
      // either answer: neither extract nor range it.
      const auto &wanted = index[part];
      if (!wanted) {
        same = false;
        continue;
      }
      unsigned low = 64 * part;
      auto at = rangeOf(extract(n->b, std::min(low + 63, n->b.width() - 1), low), known);
      same &= at && wanted->lo == wanted->hi && at->lo == at->hi && wanted->lo == at->lo;
      if (!at)
        continue;
      uint64_t stride = std::gcd(wanted->stride, at->stride);
      disjoint |= wanted->hi < at->lo || at->hi < wanted->lo ||
                  (stride && wanted->lo % stride != at->lo % stride);
    }
    if (!disjoint)
      values.push_back(n->c);
    // When this write certainly supplies the read, the base is irrelevant.
    same |= read.b == n->b;
    if (!same)
      pending.push_back(n->a);
  }
  if (constantStores)
    lastSelection.emplace(ReadSelection{&read, std::move(index), values});
  return values;
}

std::optional<Terms::Range>
Terms::rangeOf(const Ref &e, Known known, const std::optional<Bounds> *fact,
               const ReadValues *selected) {
#ifndef NDEBUG
  FoldGuard query(rangeQueryDepth);
#endif
  if (!e.isBV() || e.width() > 64)
    return std::nullopt;
  if (const APInt *c = constant(e))
    return Range{c->getZExtValue(), c->getZExtValue(), 0};
  std::optional<Range> r;
  if (auto b = bounds.find(e.id()); b != bounds.end())
    r = Range{0, b->second.second - 1, 1};
  else if (node(e)) {
    const auto &cache = known ? scratch : ranges;
    auto it = cache.find(e.id());
    r = it == cache.end() ? shapes(e, known, selected) : it->second;
  }
  std::optional<Bounds> f = fact ? *fact : known ? known(e) : std::nullopt;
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
std::optional<Terms::Range> Terms::shapes(const Ref &e, Known known,
                                          const ReadValues *selected) {
  auto &cache = known ? scratch : ranges;
  // A suspended node resumes with every scheduled operand cached. Entries
  // live in a deque, so the node pointer stays valid as the walk builds terms.
  llvm::SmallVector<std::pair<Ref, const Node *>, 32> stack{{e, nullptr}};
  llvm::SmallVector<ReadValues, 1> reads;
  while (!stack.empty()) {
    auto [x, resume] = stack.back();
    if (!resume && cache.count(x.id())) {
      stack.pop_back();
      continue;
    }
    const Node *n = resume ? resume : node(x);
    ReadValues values;
    const ReadValues *children = x == e ? selected : nullptr;
    if (n->op == Op::Select && !children) {
      values = resume ? reads.pop_back_val() : selectValues(*n, known);
      children = &values;
    }
    if (!resume) {
      size_t before = stack.size();
      auto schedule = [&](const Ref &k) {
        if (k && k.isBV() && k.width() <= 64 && node(k) && !bounds.count(k.id()) &&
            !cache.count(k.id()))
          stack.emplace_back(k, nullptr);
      };
      bool ite = n->op == Op::Ite;
      if (children) {
        for (const Ref &k : *children)
          schedule(k);
      } else {
        bool two = n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul ||
                   n->op == Op::Concat || n->op == Op::URem || n->op == Op::UDiv ||
                   n->op == Op::BVOr || n->op == Op::BVXor || n->op == Op::BVAnd;
        bool one = two || n->op == Op::BVNot || n->op == Op::Extract ||
                   n->op == Op::ZExt || n->op == Op::SExt;
        bool byConst = (n->op == Op::Shl || n->op == Op::LShr) && constant(n->b);
        Ref k0 = ite ? n->b : (one || byConst) ? n->a : Ref();
        Ref k1 = ite ? n->c : two ? n->b : Ref();
        schedule(k0);
        schedule(k1);
      }
      if (stack.size() != before) {
        if (!lookInto(knownBudget, ite, known)) {
          stack.resize(before - 1);
          cache.try_emplace(x.id(), shapes(x, {}));
        } else {
          stack[before - 1].second = n;
          if (children == &values)
            reads.push_back(std::move(values));
        }
        continue;
      }
    }
    stack.pop_back();
    cache.try_emplace(x.id(), shape(*n, x.width(), known, children ? *children : values));
  }
  return cache.lookup(e.id());
}

std::optional<Terms::Range> Terms::armRange(const Ref &arm, const Ref &cond, bool holds,
                                            Known known) {
  std::optional<Range> r = rangeOf(arm, known);
  unsigned w = arm.width();
  uint64_t ulo = 0, uhi = umax(w);
  bool met = false;
  auto meet = [&](const Ref &part) {
    if (auto i = armInterval(arm, part, holds, known)) {
      ulo = std::max(ulo, i->first);
      uhi = std::min(uhi, i->second);
      met = true;
    }
  };
  const Node *c = node(cond);
  Ref test = cond;
  if (c && c->op == Op::Not) {
    holds = !holds;
    test = c->a;
    c = node(test);
  }
  if (c && c->op == (holds ? Op::And : Op::Or)) {
    meet(c->a);
    meet(c->b);
  } else
    meet(test);
  if (!met)
    return r;
  if (std::optional<Bounds> f = known ? known(arm) : std::nullopt) {
    ulo = std::max(ulo, f->ulo);
    uhi = std::min(uhi, f->uhi);
  }
  if (ulo > uhi) // an arm never taken
    return r;
  std::optional<Bounds> f = Bounds{ulo, uhi, smin(w), smax(w)};
  auto narrowed = rangeOf(arm, known, &f);
  return narrowed ? narrowed : r;
}

std::optional<std::pair<uint64_t, uint64_t>>
Terms::armInterval(const Ref &arm, const Ref &cond, bool holds, Known known) {
  const Node *c = node(cond);
  if (c && c->op == Op::Not) {
    holds = !holds;
    c = node(c->a);
  }
  if (!c || (c->op != Op::Slt && c->op != Op::Sle && c->op != Op::Ult && c->op != Op::Ule))
    return std::nullopt;
  bool sign = c->op == Op::Slt || c->op == Op::Sle;
  const APInt *below = constant(c->a), *k = below ? below : constant(c->b);
  if (!k)
    return std::nullopt;
  const Ref &x = below ? c->b : c->a;
  const Node *n = node(arm);
  const APInt *zero = n && n->op == Op::Sub ? constant(n->a) : nullptr;
  bool negated = zero && zero->isZero();
  const Ref &base = negated ? n->b : arm;
  if (base != x)
    if (n = node(base); !n || n->op != (sign ? Op::SExt : Op::ZExt) || n->a != x)
      return std::nullopt;

  // The values of x, as the comparison reads them, and so those of base.
  using S = __int128;
  unsigned xw = x.width();
  S lo = sign ? S(smin(xw)) : 0, hi = sign ? S(smax(xw)) : S(umax(xw));
  auto meet = [&](S l, S h) {
    lo = std::max(lo, l);
    hi = std::min(hi, h);
  };
  if (std::optional<Bounds> f = known ? known(x) : std::nullopt)
    sign ? meet(f->slo, f->shi) : meet(f->ulo, f->uhi);
  if (auto v = rangeOf(x, known)) {
    if (!sign)
      meet(v->lo, v->hi);
    else if (oneSide(v->lo, v->hi, xw))
      meet(toSigned(v->lo, xw), toSigned(v->hi, xw));
  }
  S limit = sign ? S(k->getSExtValue()) : S(k->getZExtValue());
  // With k on the left, k < x fails as x <= k holds.
  bool inclusive = (c->op == Op::Sle || c->op == Op::Ule) == holds;
  if (holds == !below)
    meet(lo, inclusive ? limit : limit - 1);
  else
    meet(inclusive ? limit : limit + 1, hi);
  if (lo > hi)
    return std::nullopt; // the arm is never taken
  if (negated)
    lo = -std::exchange(hi, -lo);
  if (hi < 0) {
    lo += S(1) << arm.width();
    hi += S(1) << arm.width();
  }
  if (lo < 0)
    return std::nullopt; // both sides of zero, so not one unsigned interval
  return std::make_pair(uint64_t(lo), uint64_t(hi));
}

std::optional<Terms::Range> Terms::shape(const Node &n, unsigned width, Known known,
                                         llvm::ArrayRef<Ref> selected) {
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
    } else if (n.op == Op::Mul) {
      // Full-width products fit U; make rejects any target-width wrap.
      r = make(U(a->lo) * b->lo, U(a->hi) * b->hi, 1);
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
  case Op::LShr:
    if (const APInt *c = constant(n.b)) {
      // Shift amount is below width because lshr folds larger ones (#712).
      uint64_t by = c->getLimitedValue(width);
      if ((a = get(n.a)))
        r = right(*a, by);
      else if (by > 0)
        r = make(0, max >> by, 1);
    }
    break;
  case Op::UDiv:
    // A possible zero divisor admits the full-width all-ones result.
    if ((b = get(n.b)) && b->lo && b->lo <= b->hi) {
      a = get(n.a);
      r = a ? make(a->lo / b->hi, a->hi / b->lo, 1) : make(0, max / b->lo, 1);
    }
    break;
  case Op::URem:
    if ((b = get(n.b)) && b->lo > 0 && b->lo <= b->hi) {
      uint64_t lim = b->hi - 1;
      a = get(n.a);
      r = make(0, a ? std::min(a->hi, lim) : lim, 1);
    }
    break;
  case Op::BVNot:
    if ((a = get(n.a)))
      r = make(max - a->hi, max - a->lo, a->stride);
    break;
  case Op::BVAnd:
    a = get(n.a);
    b = get(n.b);
    if (a || b)
      r = make(0, std::min<U>(a ? a->hi : max, b ? b->hi : max), 1);
    break;
  case Op::BVOr:
  case Op::BVXor:
    if ((a = get(n.a)) && (b = get(n.b))) {
      unsigned bits = std::bit_width(a->hi | b->hi);
      r = make(n.op == Op::BVOr ? std::max(a->lo, b->lo) : 0, (U(1) << bits) - 1, 1);
    }
    break;
  case Op::Extract:
    if ((a = get(n.a)))
      r = right(*a, n.y);
    // Truncation can wrap the interval. Retain only the field width.
    if (!r)
      r = make(0, max, 1);
    break;
  case Op::ZExt: // any value of the operand's width, if nothing narrower
    r = (a = get(n.a)) ? a : make(0, umax(n.a.width()), 1);
    break;
  case Op::SExt: // below the sign bit, as zext
    if ((a = get(n.a)) && !(a->hi >> (n.a.width() - 1)))
      r = a;
    break;
  case Op::Select:
    for (const Ref &value : selected) {
      a = get(value);
      if (!a)
        return std::nullopt;
      r = r ? make(std::min(r->lo, a->lo), std::max(r->hi, a->hi), 1) : a;
    }
    break;
  case Op::Ite:
    if (!(a = armRange(n.b, n.a, true, known)) || !(b = armRange(n.c, n.a, false, known)))
      break;
    r = make(std::min(a->lo, b->lo), std::max(a->hi, b->hi),
             std::gcd(std::gcd(a->stride, b->stride),
                      a->lo > b->lo ? a->lo - b->lo : b->lo - a->lo));
    break;
  default:
    break;
  }
  return r;
}

// The least and greatest of a op b (+, - or *) over signed intervals a and
// b, when no value wraps past w bits.
static std::optional<std::pair<int64_t, int64_t>>
signedOp(char op, std::pair<int64_t, int64_t> a, std::pair<int64_t, int64_t> b, unsigned w,
         bool wrapping = false) {
  using S = __int128;
  S lo, hi;
  if (op == '+') {
    lo = S(a.first) + b.first, hi = S(a.second) + b.second;
  } else if (op == '-') {
    lo = S(a.first) - b.second, hi = S(a.second) - b.first;
  } else {
    // Multiplying by smin(w) = 2^(w-1) (e.g. from shl(x, w-1)) yields 0 for
    // even x and smin(w) for odd x, always within [smin(w), 0]. This is
    // a range of the wrapped value, never evidence that overflow is absent.
    if (wrapping && b.first == b.second && b.first == smin(w))
      return a.first == 0 && a.second == 0 ? std::make_pair(int64_t(0), int64_t(0))
                                           : std::make_pair(smin(w), int64_t(0));
    if (wrapping && a.first == a.second && a.first == smin(w))
      return b.first == 0 && b.second == 0 ? std::make_pair(int64_t(0), int64_t(0))
                                           : std::make_pair(smin(w), int64_t(0));
    S c[] = {S(a.first) * b.first, S(a.first) * b.second, S(a.second) * b.first,
             S(a.second) * b.second};
    lo = *std::min_element(c, c + 4), hi = *std::max_element(c, c + 4);
  }
  if (lo < smin(w) || hi > smax(w))
    return std::nullopt;
  return std::make_pair(int64_t(lo), int64_t(hi));
}

std::optional<std::pair<int64_t, int64_t>>
Terms::srange(const Ref &e, Known known, const std::optional<Bounds> *fact) {
#ifndef NDEBUG
  FoldGuard query(rangeQueryDepth);
#endif
  if (!e.isBV() || e.width() > 64)
    return std::nullopt;
  auto &cache = known ? sscratch : sranges;
  // Resume after each term's signed operands, as in shapes. Symbols and
  // constants have no node and never suspend.
  llvm::SmallVector<std::pair<Ref, const Node *>, 32> stack{{e, nullptr}};
  llvm::SmallVector<ReadValues, 1> reads;
  while (!stack.empty()) {
    auto [x, resume] = stack.back();
    if (!resume && cache.count(x.id())) {
      stack.pop_back();
      continue;
    }
    const Node *n = resume ? resume : node(x);
    bool arith = n && (n->op == Op::Add || n->op == Op::Sub || n->op == Op::Mul);
    bool ext = n && n->op == Op::SExt;
    bool complement = n && n->op == Op::BVNot;
    bool byConst = n &&
                   (n->op == Op::Shl || n->op == Op::AShr || n->op == Op::SDiv ||
                    n->op == Op::SRem) &&
                   constant(n->b);
    bool ite = n && n->op == Op::Ite;
    bool read = n && n->op == Op::Select;
    ReadValues children;
    if (read)
      children = resume ? reads.pop_back_val() : selectValues(*n, known);
    bool cut = false;
    if (!resume) {
      size_t before = stack.size();
      auto schedule = [&](const Ref &k) {
        if (k && k.isBV() && k.width() <= 64 && !cache.count(k.id()))
          stack.emplace_back(k, nullptr);
      };
      if (read) {
        for (const Ref &k : children)
          schedule(k);
      } else {
        schedule(ite ? n->b : arith || ext || complement || byConst ? n->a : Ref());
        schedule(ite ? n->c : arith ? n->b : Ref());
      }
      // Past the budget, use the range on every path.
      if (stack.size() != before) {
        if (lookInto(knownSBudget, ite, known)) {
          stack[before - 1].second = n;
          if (read)
            reads.push_back(std::move(children));
          continue;
        }
        stack.resize(before);
        cut = true;
      }
    }
    stack.pop_back();
    unsigned w = x.width();
    int64_t lo = smin(w), hi = smax(w);
    auto meet = [&](int64_t l, int64_t h) {
      lo = std::max(lo, l);
      hi = std::min(hi, h);
    };
    if (cut)
      if (auto all = srange(x, {}))
        meet(all->first, all->second);
    // rangeOf and the signed meet use the same fact, even when it is absent.
    std::optional<Bounds> f = x == e && fact ? *fact : known ? known(x) : std::nullopt;
    if (auto r = rangeOf(x, known, &f, read ? &children : nullptr);
        r && oneSide(r->lo, r->hi, w))
      meet(toSigned(r->lo, w), toSigned(r->hi, w));
    if (f)
      meet(f->slo, f->shi);
    if (ext)
      if (auto a = cache.lookup(n->a.id()))
        meet(a->first, a->second);
    if (complement)
      if (auto a = cache.lookup(n->a.id()))
        meet(~a->second, ~a->first);
    // Signed arithmetic that cannot wrap.
    if (arith)
      if (auto a = cache.lookup(n->a.id()))
        if (auto b = cache.lookup(n->b.id()))
          if (auto r = signedOp(n->op == Op::Add ? '+' : n->op == Op::Sub ? '-' : '*', *a, *b, w, true))
            meet(r->first, r->second);
    if (byConst) {
      const APInt *c = constant(n->b);
      auto a = cache.lookup(n->a.id());
      if (n->op == Op::Shl && a) {
        // Shift amount is below w because shl folds larger ones (#712).
        unsigned shift = static_cast<unsigned>(c->getZExtValue());
        using S = __int128;
        S slo = S(a->first) * (S(1) << shift);
        S shi = S(a->second) * (S(1) << shift);
        if (slo >= smin(w) && shi <= smax(w))
          meet(int64_t(slo), int64_t(shi));
      } else if (n->op == Op::AShr) {
        if (a) {
          unsigned shift = static_cast<unsigned>(c->getLimitedValue(w - 1));
          meet(a->first >> shift, a->second >> shift);
        }
      } else if (n->op == Op::SDiv && !c->isZero()) {
        if (a) {
          int64_t d = c->getSExtValue();
          if (!(d == -1 && a->first == smin(w))) {
            int64_t dlo = a->first / d, dhi = a->second / d;
            if (d < 0)
              std::swap(dlo, dhi);
            meet(dlo, dhi);
          }
        }
      } else if (n->op == Op::SRem && !c->isZero()) {
        using S = __int128;
        S mag = S(c->getSExtValue());
        if (mag < 0)
          mag = -mag;
        S lim = mag - 1;
        S rlo = -lim, rhi = lim;
        if (a) {
          if (a->first >= 0)
            rlo = 0, rhi = std::min<S>(a->second, lim);
          else if (a->second <= 0)
            rlo = std::max<S>(a->first, -lim), rhi = 0;
          else
            rlo = std::max<S>(a->first, -lim), rhi = std::min<S>(a->second, lim);
        }
        meet(int64_t(std::max<S>(rlo, smin(w))), int64_t(std::min<S>(rhi, smax(w))));
      }
    }
    if (read && !children.empty()) {
      int64_t low = smax(w), high = smin(w);
      bool complete = true;
      for (const Ref &value : children) {
        auto r = cache.lookup(value.id());
        if (!r) {
          complete = false;
          break;
        }
        low = std::min(low, r->first);
        high = std::max(high, r->second);
      }
      if (complete)
        meet(low, high);
    }
    if (ite) {
      auto a = cache.lookup(n->b.id()), b = cache.lookup(n->c.id());
      if (a && b)
        meet(std::min(a->first, b->first), std::max(a->second, b->second));
    }
    std::optional<std::pair<int64_t, int64_t>> r;
    if (lo <= hi)
      r = std::make_pair(lo, hi);
    cache.try_emplace(x.id(), r);
  }
  return cache.lookup(e.id());
}

bool Terms::rangesFit(Op op, const Ref &a, const Ref &b, Known known) {
  if (op == Op::UAddO || op == Op::UMulO) {
    using U = unsigned __int128;
    std::optional<Range> x = rangeOf(a, known), y = x ? rangeOf(b, known) : std::nullopt;
    return x && y && (op == Op::UAddO ? U(x->hi) + y->hi : U(x->hi) * y->hi) <= umax(a.width());
  }
  auto x = srange(a, known), y = x ? srange(b, known) : std::nullopt;
  char sign = op == Op::SAddO ? '+' : op == Op::SSubO ? '-' : '*';
  return x && y && signedOp(sign, *x, *y, a.width());
}

int Terms::order(const Ref &a, const Ref &b, bool orEqual, bool sign, Known known) {
#ifndef NDEBUG
  FoldGuard query(rangeQueryDepth);
#endif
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

Ref Terms::comparisonEndpoint(Ref condition, bool holds, Ref index) {
  const Node *n = node(condition);
  if (!n || (n->a != index && n->b != index))
    return {};
  bool left = n->a == index;
  bool before;
  switch (n->op) {
  case Op::Eq:
    before = !holds;
    break;
  case Op::Slt:
  case Op::Ult:
  case Op::Sle:
  case Op::Ule:
    if (left != holds)
      return {};
    before = left == (n->op == Op::Slt || n->op == Op::Ult);
    break;
  default:
    return {};
  }
  Ref bound = left ? n->b : n->a;
  return before ? sub(bound, bv(1, index.width())) : bound;
}

bool Terms::orderQuery(const Ref &condition) const {
  const Node *n = node(condition);
  if (!n)
    return false;
  // Signed offset limits also apply to non-leaf left sides.
  if (n->op == Op::Slt && n->a.width() <= 64)
    return true;
  return (n->op == Op::Eq || n->op == Op::Ult || n->op == Op::Ule ||
          n->op == Op::Slt || n->op == Op::Sle) &&
         leaf(n->a) && leaf(n->b) && n->a.isBV() && n->b.isBV() &&
         n->a.width() == n->b.width();
}

void Terms::addOrderFact(OrderRelations &relations, const void *id, bool holds) const {
  auto it = nodes.find(id);
  if (it == nodes.end())
    return;
  const Node &n = entries[it->second.idx].n;
  if (n.op == Op::Slt && holds && n.b.width() <= 64) {
    auto [y, shift] = splitOffset(n.b);
    if (y && shift.isNegative()) {
      auto [x, offset] = splitOffset(n.a);
      relations.premises.insert(id);
      relations.limits[{x.id(), y.id()}].push_back({offset.getZExtValue(), (-shift).getZExtValue()});
    }
  }
  if (!leaf(n.a) || !leaf(n.b) || !n.a.isBV() || !n.b.isBV() ||
      n.a.width() != n.b.width())
    return;
  auto edge = [&](OrderRelations::Edges &edges, Ref a, Ref b, bool strict) {
    relations.premises.insert(id);
    edges.add(a, b, strict);
  };
  if (n.op == Op::Eq) {
    if (holds)
      for (auto *edges : {&relations.unsignedEdges, &relations.signedEdges}) {
        edge(*edges, n.a, n.b, false);
        edge(*edges, n.b, n.a, false);
      }
    return; // Disequality alone has no direction.
  }
  bool sign = n.op == Op::Slt || n.op == Op::Sle;
  bool strict = n.op == Op::Ult || n.op == Op::Slt;
  if (!sign && n.op != Op::Ult && n.op != Op::Ule)
    return;
  // !(a < b) means b <= a; !(a <= b) means b < a.
  edge(sign ? relations.signedEdges : relations.unsignedEdges,
       holds ? n.a : n.b, holds ? n.b : n.a, holds ? strict : !strict);
}

void Terms::OrderRelations::Edges::add(Ref a, Ref b, bool strict) {
  next[a.id()].emplace_back(b.id(), strict);
  for (auto &search : searches)
    search.source = nullptr;
}

bool Terms::OrderRelations::Edges::reaches(Ref a, Ref b, bool strict) const {
  if (!next.contains(a.id()))
    return false;
  if (searches[recent].source != a.id())
    recent ^= 1;
  auto &search = searches[recent];
  if (search.source != a.id()) {
    search.source = a.id();
    search.reached.clear();
    search.pending.clear();
    search.reached[a.id()] = Inclusive;
    search.pending.push_back(a.id());
  }
  // Pause as soon as a sufficient path exists. A later strict query can
  // resume the same frontier. A strict path subsumes an inclusive one, so
  // each vertex enters the worklist at most twice, even on cycles.
  Path needed = strict ? Strict : Inclusive;
  while (search.reached.lookup(b.id()) < needed) {
    if (search.pending.empty())
      return false;
    auto at = search.pending.pop_back_val();
    auto it = next.find(at);
    if (it == next.end())
      continue;
    Path path = search.reached.lookup(at);
    for (auto [dest, edgeStrict] : it->second) {
      Path via = edgeStrict ? Strict : path;
      Path &best = search.reached[dest];
      if (via > best) {
        best = via;
        search.pending.push_back(dest);
      }
    }
  }
  return true;
}

int Terms::orderTruth(const OrderRelations &relations, const Ref &condition, Known known) const {
  return orderTruth(relations, node(condition), known);
}

int Terms::orderTruth(const OrderRelations &relations, const Node *n, Known known) const {
  if (n && n->op == Op::Slt && known && !relations.limits.empty() && n->a.width() <= 64) {
    auto [x, offset] = splitOffset(n->a);
    auto it = relations.limits.find({x.id(), n->b.id()});
    if (it != relations.limits.end())
      if (auto bounds = known(n->b)) {
        // Let a be the original left side, including its modular offset.
        // If y - d cannot underflow, a < y - d implies a + i < y for
        // 0 <= i <= d. This also proves that adding i cannot overflow.
        unsigned w = n->a.width();
        uint64_t room = uint64_t(bounds->slo) - uint64_t(smin(w));
        for (auto limit : it->second) {
          uint64_t i = (offset.getZExtValue() - limit.offset) & umax(w);
          if (limit.distance <= room && i <= limit.distance)
            return 1;
        }
      }
  }
  if (!n || !leaf(n->a) || !leaf(n->b) || !n->a.isBV() || !n->b.isBV() ||
      n->a.width() != n->b.width())
    return -1;
  if (n->op == Op::Eq) {
    for (auto *edges : {&relations.unsignedEdges, &relations.signedEdges}) {
      if (edges->reaches(n->a, n->b, true) || edges->reaches(n->b, n->a, true))
        return 0;
      if (edges->reaches(n->a, n->b, false) && edges->reaches(n->b, n->a, false))
        return 1;
    }
    return -1;
  }
  bool sign = n->op == Op::Slt || n->op == Op::Sle;
  bool strict = n->op == Op::Ult || n->op == Op::Slt;
  if (!sign && n->op != Op::Ult && n->op != Op::Ule)
    return -1;
  const auto &edges = sign ? relations.signedEdges : relations.unsignedEdges;
  if (edges.reaches(n->a, n->b, strict))
    return 1;
  if (edges.reaches(n->b, n->a, !strict))
    return 0;
  return -1;
}

int Terms::decide(const Ref &cmp, Known known, KnownBool truth) {
  clearScratch();
  return decided(cmp, known, {truth, {}});
}

int Terms::decideReuse(const Ref &cmp, Known known, KnownBool truth) {
  resetKnownBudgets();
  return decided(cmp, known, {truth, {}});
}

int Terms::decided(const Ref &cmp, Known known, const PathTruth &truth, unsigned depth) {
#ifndef NDEBUG
  FoldGuard query(rangeQueryDepth);
#endif
  if (isTrue(cmp))
    return 1;
  if (isFalse(cmp))
    return 0;
  if (depth == 0) {
    decisionBudget = 64;
    resetKnownBudgets();
  }
  if (!decisionBudget)
    return -1;
  --decisionBudget;
  if (truth && !constant(cmp))
    if (int d = truth(cmp); d >= 0)
      return d;
  const Node *n = node(cmp);
  if (!n)
    return -1;
  // Signed and unsigned order agree within either sign half and reverse
  // across halves. These five cases partition every pair of bit patterns.
  enum : unsigned {
    Equal = 1, SameLess = 2, SameGreater = 4, NegativeFirst = 8, NegativeSecond = 16,
    SameSign = Equal | SameLess | SameGreater,
    Opposite = NegativeFirst | NegativeSecond,
    All = SameSign | Opposite,
    ULess = SameLess | NegativeSecond, UGreater = SameGreater | NegativeFirst,
    SLess = SameLess | NegativeFirst, SGreater = SameGreater | NegativeSecond
  };
  auto possibleOrders = [&]() -> unsigned {
    const Ref &a = n->a, &b = n->b;
    if (!truth || !leaf(a) || !leaf(b) || !a.isBV() || !b.isBV())
      return All;
    unsigned possible = All;
    auto query = [&](Op op, Ref x, Ref y) {
      // A general truth callback may recognize even a newly built term.
      // The encoder instead has an identity map plus a separate order graph.
      if (!truth.orders) {
        Ref test = rebuild(Node{op, x, y}, x, y, {});
        return isTrue(test) ? 1 : isFalse(test) ? 0 : truth(test);
      }
      if (!x || !y)
        return -1;
      if (x == y)
        return int(op == Op::Eq || op == Op::Ule || op == Op::Sle);
      if (op != Op::Eq && !bounds.empty())
        if (int d = order(x, y, op == Op::Ule || op == Op::Sle,
                          op == Op::Slt || op == Op::Sle); d >= 0)
          return d;
      Ref test = memoFind({op, x.id(), y.id(), nullptr, 0, 0});
      if (!test && op == Op::Eq)
        test = memoFind({op, y.id(), x.id(), nullptr, 0, 0});
      if (test)
        return truth(test);
      // A comparison absent from the term table has no explicit fact.
      // Transitive paths and signed limits can still decide it.
      Node candidate{op, x, y};
      return orderTruth(truth.orders(), &candidate, known);
    };
    auto restrict = [&](Op op, Ref x, Ref y, unsigned mask) {
      if (!decisionBudget)
        return;
      --decisionBudget;
      int d = query(op, x, y);
      if (d >= 0)
        possible &= d ? mask : (All ^ mask);
    };
    auto unsignedOrder = [&](Ref x, Ref y) {
      restrict(Op::Eq, x, y, Equal);
      restrict(Op::Ult, x, y, ULess);
      restrict(Op::Ule, x, y, ULess | Equal);
      restrict(Op::Ult, y, x, UGreater);
      restrict(Op::Ule, y, x, UGreater | Equal);
    };
    if (n->op == Op::UAddO) {
      // A complement of a leaf cannot participate in transitive orders.
      // Without an existing complement there is no direct fact either.
      auto complement = [&](Ref x) {
        return truth.orders ? memoFind({Op::BVNot, x.id(), nullptr, nullptr, 0, 0}) : bvnot(x);
      };
      unsignedOrder(a, complement(b));
      unsignedOrder(b, complement(a));
    } else {
      unsignedOrder(a, b);
      restrict(Op::Slt, a, b, SLess);
      restrict(Op::Sle, a, b, SLess | Equal);
      restrict(Op::Slt, b, a, SGreater);
      restrict(Op::Sle, b, a, SGreater | Equal);
    }
    return possible ? possible : All;
  };
  auto relation = [&](unsigned accepts) {
    unsigned possible = possibleOrders();
    if (!(possible & ~accepts))
      return 1;
    return (possible & accepts) ? -1 : 0;
  };
  switch (n->op) {
  case Op::Not: {
    int d = decided(n->a, known, truth, depth + 1);
    return d < 0 ? d : !d;
  }
  case Op::And:
  case Op::Or: {
    int a = decided(n->a, known, truth, depth + 1);
    if ((n->op == Op::And && a == 0) || (n->op == Op::Or && a == 1))
      return a;
    int b = decided(n->b, known, truth, depth + 1);
    if (n->op == Op::And) {
      if (b == 0) return 0;
      if (a == 1 && b == 1) return 1;
    } else {
      if (b == 1) return 1;
      if (a == 0 && b == 0) return 0;
    }
    return -1;
  }
  case Op::Ite:
    if (n->b.isBool()) {
      int c = decided(n->a, known, truth, depth + 1);
      if (c >= 0)
        return decided(c ? n->b : n->c, known, truth, depth + 1);
      int a = decided(n->b, known, truth, depth + 1), b = decided(n->c, known, truth, depth + 1);
      return a >= 0 && a == b ? a : -1;
    }
    return -1;
  case Op::Ult:
  case Op::Ule:
  case Op::Slt:
  case Op::Sle: {
    bool sign = n->op == Op::Slt || n->op == Op::Sle;
    bool inclusive = n->op == Op::Ule || n->op == Op::Sle;
    unsigned accepts = sign ? SLess : ULess;
    if (inclusive)
      accepts |= Equal;
    if (int d = relation(accepts); d >= 0)
      return d;
    return order(n->a, n->b, inclusive, sign, known);
  }
  case Op::Eq: { // unequal when the ranges, or the signed ones, are apart
    if (int d = relation(Equal); d >= 0)
      return d;
    // A constant the path excludes from the other side.
    for (auto [x, c] : {std::pair(n->a, n->b), std::pair(n->b, n->a)})
      if (const APInt *v = constant(c); v && v->getBitWidth() <= 64 && known)
        if (std::optional<Bounds> f = known(x);
            f && llvm::is_contained(f->excluded, v->getZExtValue()))
          return 0;
    std::optional<Range> x = rangeOf(n->a, known), y = rangeOf(n->b, known);
    if (x && y && (x->hi < y->lo || y->hi < x->lo))
      return 0;
    if (!truth.peeling && x && y) {
      // Equal values must agree modulo every common divisor of the strides.
      // A singleton has stride zero and contributes its only residue.
      uint64_t d = std::gcd(x->stride, y->stride);
      if (d > 1 && x->lo % d != y->lo % d)
        return 0;
    }
    if (x && y && x->lo == x->hi && y->lo == y->hi) // one value each, the same
      return 1;
    // A join can keep Boolean exclusions but only a coarse numeric hull.
    // For a small leaf interval, those facts may exclude every other value.
    if (truth && known)
      for (auto [term, c, r] : {std::tuple(n->a, n->b, x), std::tuple(n->b, n->a, y)})
        if (const APInt *v = constant(c); v && v->getBitWidth() <= 64 && leaf(term) &&
            r && r->hi - r->lo < MaxExcluded && r->lo <= v->getZExtValue() &&
            v->getZExtValue() <= r->hi) {
          bool only = true;
          for (uint64_t i = 0; i <= r->hi - r->lo; ++i) {
            uint64_t value = r->lo + i;
            if (value == v->getZExtValue()) continue;
            Ref same = eq(term, bv(value, term.width()));
            if (!isFalse(same) && truth(same) != 0) {
              only = false;
              break;
            }
          }
          if (only) return 1;
        }
    auto sx = srange(n->a, known), sy = srange(n->b, known);
    if (sx && sy && (sx->second < sy->first || sy->second < sx->first))
      return 0;
    return -1;
  }
  case Op::UAddO:
  case Op::UMulO: { // no overflow when the result's extremes fit
    if (n->op == Op::UAddO)
      if (int d = relation(UGreater); d >= 0)
        return d;
    return rangesFit(n->op, n->a, n->b, known) ? 0 : -1;
  }
  case Op::SAddO:
  case Op::SSubO:
  case Op::SMulO: {
    // Subtracting within a sign half or adding across halves always
    // fits. The converse need not hold, so keep the range fallback.
    if (n->op == Op::SSubO && !(possibleOrders() & Opposite))
      return 0;
    if (n->op == Op::SAddO && !(possibleOrders() & SameSign))
      return 0;
    return rangesFit(n->op, n->a, n->b, known) ? 0 : -1;
  }
  default:
    return -1;
  }
}

Terms::Bounds Terms::intersect(const Bounds &a, const Bounds &b) {
  Bounds both{std::max(a.ulo, b.ulo), std::min(a.uhi, b.uhi),
              std::max(a.slo, b.slo), std::min(a.shi, b.shi)};
  for (const Bounds *bound : {&a, &b})
    for (uint64_t v : bound->excluded)
      if (both.excluded.size() < MaxExcluded && !llvm::is_contained(both.excluded, v))
        both.excluded.push_back(v);
  return both;
}

void Terms::narrow(const Ref &cond, bool holds, Known known,
                   llvm::function_ref<void(const Ref &, const Bounds &)> set,
                   NarrowMemo *memo, llvm::function_ref<uint64_t()> version) {
#ifndef NDEBUG
  FoldGuard query(rangeQueryDepth);
#endif
  assert((!memo || version) && "a retained narrow memo needs a facts version");
  NarrowMemo local;
  if (!memo)
    memo = &local;
  uint64_t localVersion = 0;
  auto sync = [&] {
    uint64_t v = version ? version() : localVersion;
    if (memo->version != v || memo->boundsVersion != boundsVersion) {
      memo->results.clear();
      memo->facts.clear();
      memo->scratchClears = ~uint64_t(0);
      memo->version = v;
      memo->boundsVersion = boundsVersion;
    }
  };
  auto facts = [&](const Ref &x) -> std::optional<Bounds> {
    auto [it, fresh] = memo->facts.try_emplace(x.id());
    if (fresh && known)
      it->second = known(x);
    return it->second;
  };
  // e's bounds under known as they are now.
  auto now = [&](const Ref &e) {
    sync();
    if (auto it = memo->results.find(e.id()); it != memo->results.end()) {
      // Keep scratch only when no other query or facts change replaced it.
      // Otherwise invalidate assuming's generation even without a new walk.
      if (!constant(e)) {
        if (memo->scratchClears != scratchClears)
          clearScratch();
        memo->scratchClears = scratchClears;
      }
      return it->second;
    }
    unsigned w = e.width();
    Bounds b{0, umax(w), smin(w), smax(w)};
    std::optional<Bounds> f = facts(e);
    if (const APInt *c = constant(e)) {
      // Match rangeOf's point and srange's signed intersection without
      // touching scratch. Other srange callers retain constant entries:
      // those can affect the node budget of a later walk in their query.
      b.ulo = b.uhi = c->getZExtValue();
      int64_t v = c->getSExtValue();
      if (!f || (f->slo <= v && v <= f->shi))
        b.slo = b.shi = v;
    } else {
      // Reuse shared subexpressions only within the same facts generation.
      // Exhaustion can leave coarse answers in scratch, so a new root
      // needs a fresh walk then. Each root gets its own traversal budget.
      if (memo->scratchClears != scratchClears || !knownBudget.nodes || !knownBudget.ites ||
          !knownSBudget.nodes || !knownSBudget.ites)
        clearScratch();
      else
        resetKnownBudgets();
      if (std::optional<Range> r = rangeOf(e, known ? Known(facts) : Known(), &f))
        b.ulo = r->lo, b.uhi = r->hi;
      if (auto s = srange(e, known ? Known(facts) : Known(), &f))
        b.slo = s->first, b.shi = s->second;
    }
    if (f)
      b.excluded = f->excluded;
    if (!constant(e))
      memo->scratchClears = scratchClears;
    memo->results[e.id()] = b;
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
    ++localVersion;
    // zext(x) <= 9 is x <= 9, and sext(x) >= -3 is x >= -3 as signed numbers;
    // zext(x) != 5 is x != 5, and sext(x) != -3 is x != -3.
    const Node *x = node(e);
    // Undo a constant translation in the bit-vector ring. A circular
    // interval can cross zero or the sign boundary. In each order only
    // tighten the hull when its endpoints are still in increasing order.
    if (x && (x->op == Op::Add || x->op == Op::Sub)) {
      auto step = bijection(e);
      if (!step || (step->op == Op::Sub && step->constantLeft))
        return;
      auto inverse = [&](uint64_t v) {
        return step->map(APInt(w, v), true).getZExtValue();
      };
      Ref a = step->input;
      Bounds ba = now(a), na = ba;
      uint64_t lo = inverse(b.ulo), hi = inverse(b.uhi);
      if (lo <= hi) {
        na.ulo = std::max(ba.ulo, lo);
        na.uhi = std::min(ba.uhi, hi);
      }
      if (toSigned(lo, w) <= toSigned(hi, w)) {
        na.slo = std::max(ba.slo, toSigned(lo, w));
        na.shi = std::min(ba.shi, toSigned(hi, w));
      }
      // A signed interval spanning zero can have a full unsigned hull.
      // Translate it separately, rejecting wrap at the signed boundary.
      if (b.slo < 0 && b.shi >= 0) {
        int64_t first = toSigned(inverse(toUnsigned(b.slo, w)), w);
        int64_t last = toSigned(inverse(toUnsigned(b.shi, w)), w);
        if (first <= last) {
          na.slo = std::max(na.slo, first);
          na.shi = std::min(na.shi, last);
        }
      }
      for (uint64_t v : b.excluded) {
        uint64_t u = inverse(v);
        if (!llvm::is_contained(na.excluded, u))
          na.excluded.push_back(u);
      }
      update(a, ba, na);
      return;
    }
    // A wrapping signed abs has nonnegative values only after INT_MIN is
    // excluded. Its upper bound then bounds either sign of the same operand.
    if (x && x->op == Op::Ite && e.isBV() && w <= 64) {
      const Node *cmp = node(x->a), *neg = node(x->b);
      const Ref &a = x->c;
      auto zero = [&](const Ref &v) {
        const APInt *c = constant(v);
        return c && c->getBitWidth() == w && c->isZero();
      };
      if (a.isBV() && a.width() == w && x->b.width() == w &&
          cmp && cmp->op == Op::Slt && cmp->a == a && zero(cmp->b) &&
          neg && neg->op == Op::Sub && zero(neg->a) && neg->b == a) {
        Bounds ba = now(a), na = ba;
        if (ba.slo > smin(w) && b.shi >= 0) {
          na.slo = std::max(ba.slo, -b.shi);
          na.shi = std::min(ba.shi, b.shi);
          update(a, ba, na);
        }
        return;
      }
    }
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
  // eq(f(x), c) records the exclusion on x after inverting f. When
  // f(x) == g(y), carry each excluded value through f and then g's
  // inverse. Intervals cannot be transported this way across wraparound.
  auto shareExclusions = [&](Ref a, Ref b) {
    if (!known || constant(a) || constant(b))
      return;
    using Steps = llvm::SmallVector<Bijection, 4>;
    auto peel = [&](Ref &x) {
      Steps steps;
      while (auto step = bijection(x)) {
        steps.push_back(*step);
        x = step->input;
      }
      return steps;
    };
    Steps left = peel(a), right = peel(b);
    if (left.empty() && right.empty())
      return;
    auto transfer = [&](Ref from, const Steps &out, Ref to, const Steps &in) {
      auto source = known(from);
      if (!source || source->excluded.empty())
        return;
      Bounds before = now(to), after = before;
      for (uint64_t value : source->excluded) {
        APInt v(from.width(), value);
        for (const auto &step : llvm::reverse(out))
          v = step.map(v, /*inverse=*/false);
        for (const auto &step : in)
          v = step.map(v, /*inverse=*/true);
        if (!llvm::is_contained(after.excluded, v.getZExtValue()))
          after.excluded.push_back(v.getZExtValue());
      }
      update(to, before, after);
    };
    transfer(a, left, b, right);
    transfer(b, right, a, left);
  };
  // A disjunction of equalities bounds one term by the constants it can be.
  // Share this extra search budget across all literals of the condition.
  unsigned alternativeBudget = 64;
  auto constantAlternatives = [&](const Ref &lit, bool holds) {
    llvm::SmallVector<std::pair<Ref, bool>, 8> work{{lit, holds}};
    llvm::DenseSet<std::pair<const void *, unsigned>> seen;
    Ref subject;
    Bounds span{};
    while (!work.empty()) {
      auto [x, h] = work.pop_back_val();
      if (!seen.insert({x.id(), h}).second)
        continue;
      if (!alternativeBudget)
        return;
      --alternativeBudget;
      if (const APInt *v = constant(x)) {
        if (v->isZero() == h) // this alternative cannot hold
          continue;
        return; // a true alternative leaves the term unrestricted
      }
      const Node *n = node(x);
      if (!n) return;
      if (n->op == Op::Not) {
        work.emplace_back(n->a, !h);
      } else if ((n->op == Op::Or && h) || (n->op == Op::And && !h)) {
        work.emplace_back(n->a, h);
        work.emplace_back(n->b, h);
      } else if (n->op == Op::Ite && n->b.isBool() &&
                 constant(n->b) && constant(n->b)->isZero() != h) {
        work.emplace_back(n->a, true);
        work.emplace_back(n->c, h);
      } else if (n->op == Op::Ite && n->c.isBool() &&
                 constant(n->c) && constant(n->c)->isZero() != h) {
        work.emplace_back(n->a, false);
        work.emplace_back(n->b, h);
      } else if (n->op == Op::Eq && h && n->a.isBV() && n->a.width() <= 64) {
        Ref term = n->a, c = n->b;
        if (constant(term)) std::swap(term, c);
        const APInt *v = constant(c);
        if (!v || constant(term) || (subject && subject != term)) return;
        uint64_t u = v->getZExtValue();
        int64_t vSigned = v->getSExtValue();
        if (!subject) {
          subject = term;
          span = Bounds{u, u, vSigned, vSigned};
        } else {
          span.ulo = std::min(span.ulo, u);
          span.uhi = std::max(span.uhi, u);
          span.slo = std::min(span.slo, vSigned);
          span.shi = std::max(span.shi, vSigned);
        }
      } else return;
    }
    if (subject) {
      Bounds before = now(subject), after = before;
      after.ulo = std::max(after.ulo, span.ulo);
      after.uhi = std::min(after.uhi, span.uhi);
      after.slo = std::max(after.slo, span.slo);
      after.shi = std::min(after.shi, span.shi);
      update(subject, before, after);
    }
  };
  literals(cond, holds, [&](const Ref &lit, bool h) {
    const Node *p = node(lit);
    if (!p) return;
    const Node &n = *p;
    if (n.op == Op::Or || n.op == Op::And || n.op == Op::Ite) {
      constantAlternatives(lit, h);
      return;
    }
    bool sign = n.op == Op::Slt || n.op == Op::Sle;
    if ((!sign && n.op != Op::Ult && n.op != Op::Ule && n.op != Op::Eq) || !n.a.isBV() ||
        n.a.width() > 64)
      return;
    unsigned w = n.a.width();
    if (n.op == Op::Eq) {
      Bounds ba = now(n.a), bb = now(n.b);
      if (h) { // a = b: each is within the other's bounds
        Bounds both = intersect(ba, bb);
        update(n.a, ba, both);
        update(n.b, bb, both);
        shareExclusions(n.a, n.b);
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

// Keep the pruning in given in step with the operations that consume
// bounds. Select can also create a new comparison while peeling a store.
Terms::BoundsUse Terms::boundsUse(Op op) {
  switch (op) {
  case Op::Eq:
  case Op::Ult:
  case Op::Ule:
  case Op::Slt:
  case Op::Sle:
  case Op::UAddO:
  case Op::SAddO:
  case Op::SSubO:
  case Op::UMulO:
  case Op::SMulO:
    return BoundsUse::Predicate;
  case Op::SDiv:
  case Op::SRem:
  case Op::AShr:
  case Op::UDiv:
  case Op::URem:
    return BoundsUse::Arithmetic;
  case Op::Select:
    return BoundsUse::Select;
  case Op::Add:
  case Op::Sub:
  case Op::Mul:
  case Op::Shl:
  case Op::LShr:
  case Op::BVAnd:
  case Op::BVOr:
  case Op::BVXor:
  case Op::BVNot:
  case Op::Concat:
  case Op::Extract:
  case Op::ZExt:
  case Op::SExt:
  case Op::And:
  case Op::Or:
  case Op::Xor:
  case Op::Not:
  case Op::Ite:
  case Op::Store:
    return BoundsUse::None;
  }
  llvm_unreachable("unknown op");
}

Ref Terms::assumed(const Ref &x, Known known, Assumed &memo, unsigned &budget, const PathTruth &truth) {
#ifndef NDEBUG
  FoldGuard query(rangeQueryDepth);
#endif
  if (auto it = memo.find(x.id()); it != memo.end())
    return it->second;
  if (!budget)
    return x;
  if (truth && x.isBool() && !constant(x))
    if (int d = truth(x); d >= 0) {
      --budget;
      Ref r = boolean(d);
      memo[x.id()] = r;
      return r;
    }
  const Node *n = node(x);
  if (!n)
    return x;
  --budget;
  // Operands in order, so that what the budget reaches does not depend on
  // the compiler.
  auto go = [&](const Ref &e) {
    // Below the cutoff the walk can still reuse a previously folded node.
    if (budget) return assumed(e, known, memo, budget, truth);
    auto it = memo.find(e.id());
    return it == memo.end() ? e : it->second;
  };
  auto go2 = [&](const Ref &e, const Ref &f) {
    Ref first = go(e);
    return std::make_pair(first, go(f));
  };
  Ref a = n->a, b = n->b, c = n->c, r = x;
  unsigned hi = n->x, lo = n->y;
  switch (boundsUse(n->op)) {
  case BoundsUse::Predicate:
    if (int d = decided(x, known, truth); d >= 0) {
      r = boolean(d);
    } else {
      // Without truth the walk cannot tell a test the path's guards hold
      // from any other, so one the bounds do not settle stays the term it
      // is: rebuilt over its operands as the path sees them, it would be a
      // second test of the same thing, and the solver would have to prove
      // the two equal, through a multiplier when they compare products
      // (#1382). With truth a test the guards hold was settled above.
      auto [p, q] = go2(a, b);
      if (p != a || q != b)
        if (Ref s = rebuild(*n, p, q, c); truth || isTrue(s) || isFalse(s))
          r = s;
    }
    break;
  case BoundsUse::Select: { // past the stores at indices b never equals
    // The index folds too, or a pointer used both here and elsewhere in e
    // reaches the formula twice, folded and not.
    b = go(b);
    Ref arr = a, i, v, at;
    while (budget && stored(arr, at, i, v)) {
      --budget;
      Ref same = eq(b, i);
      // Reserve stride disjointness for deciding predicates. Peeling extra
      // stores here can make the same load reach different array prefixes
      // as facts change or the walk runs out of budget. A guard on the
      // first read then no longer covers the second.
      int d = isTrue(same) ? 1 : isFalse(same) ? 0
                          : decided(same, known, {truth.lookup, truth.orders, true});
      if (d == 1) {
        r = v;
        break;
      }
      if (d < 0)
        break;
      arr = at;
    }
    if (r == x && (arr != a || b != n->b))
      r = select(arr, b);
    break;
  }
  case BoundsUse::Arithmetic: {
    Op op = n->op;
    auto [p, q] = go2(a, b);
    auto nonnegative = [&](Ref v) {
      auto bounds = srange(v, known);
      return bounds && bounds->first >= 0;
    };
    if (op == Op::UDiv || op == Op::URem) {
      auto left = rangeOf(p, known), right = rangeOf(q, known);
      if (left && right && left->hi < right->lo) {
        r = op == Op::UDiv ? bv(0, p.width()) : p;
        break;
      }
    } else if (nonnegative(p) && (op == Op::AShr || nonnegative(q))) {
      r = op == Op::AShr ? lshr(p, q) : op == Op::SDiv ? udiv(p, q) : urem(p, q);
      break;
    }
    if (p != a || q != b)
      r = rebuild(*n, p, q, c);
    break;
  }
  case BoundsUse::None:
    switch (n->op) {
    case Op::Not:
      if (Ref p = go(a); p != a)
        r = lnot(p);
      break;
    case Op::And:
    case Op::Or: {
      Ref p = go(a);
      if (n->op == Op::And ? isFalse(p) : isTrue(p)) {
        r = p;
      } else if (Ref q = go(b); p != a || q != b) {
        r = n->op == Op::And ? land(p, q) : lor(p, q);
      }
      break;
    }
    case Op::Ite: {
      Ref d = go(a);
      if (isTrue(d) || isFalse(d)) {
        r = go(isTrue(d) ? b : c);
      } else {
        auto [p, q] = go2(b, c);
        // A guard that stays the same connective (And, Or or Not) keeps its
        // original node, so phi ites remain shared with the path guards they
        // came from (rebuilding stripped guard chains slowed freire1_valuebound2
        // from 7 s to over 60 s), while other conditions and full collapses
        // still simplify (keeping esbmc/32_floppy's solve speedup).
        const Node *na = node(a), *nd = node(d);
        bool guard = na && nd && na->op == nd->op &&
                     (na->op == Op::And || na->op == Op::Or || na->op == Op::Not);
        Ref cond = guard ? a : d;
        if (cond != a || p != b || q != c)
          r = ite(cond, p, q);
      }
      break;
    }
    case Op::Concat: {
      auto [p, q] = go2(a, b);
      if (p != a || q != b)
        r = concat(p, q);
      break;
    }
    case Op::Extract:
      if (Ref p = go(a); p != a)
        r = extract(p, hi, lo);
      break;
    case Op::ZExt:
      if (Ref p = go(a); p != a)
        r = zext(p, hi);
      break;
    case Op::SExt:
      if (Ref p = go(a); p != a)
        r = sext(p, hi);
      break;
    case Op::Store: break;
    default: { // arithmetic: its operands rebuilt, so that an ite inside folds
      auto [p, q] = b ? go2(a, b) : std::make_pair(go(a), b);
      if (p != a || q != b)
        r = rebuild(*n, p, q, c);
      break;
    }
    }
    break;
  }
  // With no budget left, the walk below x may have been cut: a memo kept
  // between walks must not give that result to one that could go further.
  if (budget)
    memo[x.id()] = r;
  return r;
}

Ref Terms::assuming(const Ref &e, Known known, unsigned budget, KnownBool truth, Assumed *memo,
                    bool keep, KnownOrders orders) {
  Assumed local;
  if (!keep) {
    assert(!rangeQueryDepth && "assuming would replace an open range query's scratch");
    clearScratch(); // known stays as it is through the walk
  }
  bool outer = inAssuming;
  inAssuming = true;
  Ref r = assumed(e, known, memo ? *memo : local, budget, {truth, orders});
  inAssuming = outer;
  return r;
}

Ref Terms::given(const Ref &e, const Ref &cond, bool holds) {
  auto key = std::make_pair(cond.id(), unsigned(holds));
  if (inAssuming || constant(e) || !(e.isBV() || e.isBool()) || noBounds.contains(key))
    return e;
  assert(!rangeQueryDepth && "given would disturb an open range query");
  uint32_t young = youngestDecision(e);
  if (!young)
    return e;
  auto it = givenBounds.find(key);
  if (it == givenBounds.end()) {
    GuardBounds got;
    inAssuming = true; // narrow's range queries, too
    narrow(cond, holds, {}, [&](const Ref &x, const Bounds &b) {
      got[x.id()] = &*boundValues.insert(b).first;
    });
    inAssuming = false;
    if (got.empty()) {
      noBounds.insert(key);
      return e;
    }
    it = givenBounds.try_emplace(key, std::move(got)).first;
  }
  const auto &got = it->second;
  // Every operation that consults bounds in assumed is younger than
  // its operands. If every bounded term was made after all of those
  // operations, no bound applies and the walk would give e back.
  if (llvm::all_of(got, [&](const auto &kv) {
        if (auto n = nodes.find(kv.first); n != nodes.end())
          return young <= n->second.idx;
        auto x = symbols.find(kv.first);
        return x != symbols.end() && young <= x->second.birth;
      }))
    return e;
  auto known = [&](const Ref &x) -> std::optional<Bounds> {
    auto it = got.find(x.id());
    return it == got.end() ? std::nullopt : std::optional<Bounds>(*it->second);
  };
  if (preserveProductWidth || deferBooleanJoins)
    return assuming(e, known, 64);

  // Size the index with the walk, up to 2 MiB. The exact same query
  // always starts with fresh ranges and the same traversal budget.
  constexpr size_t maxSlots = 65536;
  if (givenCache.size() < entries.size() && givenCache.size() < maxSlots)
    givenCache.resize(std::bit_ceil(std::min(maxSlots, entries.size())));
  size_t slot = llvm::hash_combine(e.id(), cond.id(), holds) & (givenCache.size() - 1);
  auto &cached = givenCache[slot];
  uint64_t stamp = givenEpoch | holds;
  if (cached.input == e && cached.guard == cond && cached.stamp == stamp) {
    clearScratch();
    return cached.result;
  }
  Ref result = assuming(e, known, 64);
  cached = {e, cond, result, stamp};
  return result;
}

uint32_t Terms::youngestDecision(const Ref &e) {
  if (!node(e))
    return 0;
  // Iterative, as a sum can be deeper than the stack: each node after its
  // operands. Nothing is inserted into nodes here, so its slots stay put.
  llvm::SmallVector<Ref, 32> stack{e};
  while (!stack.empty()) {
    Ref x = stack.back();
    Slot &slot = nodes.find(x.id())->second;
    if (slot.decision) {
      stack.pop_back();
      continue;
    }
    const Node &n = entries[slot.idx].n;
    uint32_t r = 0;
    bool ready = true;
    for (const Ref &k : {n.a, n.b, n.c})
      if (node(k)) {
        if (uint32_t d = nodes.find(k.id())->second.decision)
          r = std::max(r, d - 1);
        else {
          stack.push_back(k);
          ready = false;
        }
      }
    if (!ready)
      continue;
    stack.pop_back();
    switch (boundsUse(n.op)) {
    case BoundsUse::Select:
      r = ~uint32_t(0) - 1;
      break;
    case BoundsUse::Predicate:
    case BoundsUse::Arithmetic:
      r = std::max(r, slot.idx + 1);
      break;
    case BoundsUse::None:
      break;
    }
    slot.decision = r + 1;
  }
  return nodes.find(e.id())->second.decision - 1;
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
  bool outer = inAssuming;
  inAssuming = true;
  auto build = [&](const Ref &side, const Ref &arm) {
    return left ? rebuild(cmp, arm, side, Ref()) : rebuild(cmp, side, arm, Ref());
  };
  Ref r = ite(n.a, build(yes, n.b), build(no, n.c));
  inAssuming = outer;
  return r;
}

unsigned Terms::zeros(const Ref &e) {
  // The answer for x when it needs no walk: a constant's, 0 for anything
  // without a trailing-zero rule, or the one kept.
  auto get = [&](const Ref &x) -> std::optional<unsigned> {
    if (const APInt *c = constant(x))
      return c->countr_zero();
    const Node *n = node(x);
    if (!n)
      return 0;
    switch (n->op) {
    case Op::Add:
    case Op::Sub:
    case Op::Mul:
    case Op::BVAnd:
    case Op::BVOr:
    case Op::BVXor:
    case Op::Extract:
    case Op::Concat:
    case Op::ZExt:
    case Op::SExt:
    case Op::Ite:
      break;
    case Op::LShr:
    case Op::Shl:
      if (!constant(n->b))
        return 0;
      break;
    default:
      return 0;
    }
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
    if (n->op == Op::Extract || n->op == Op::LShr) {
      auto a = get(n->a);
      if (!a) {
        stack.push_back(n->a);
        continue;
      }
      unsigned skip = n->op == Op::Extract ? n->y : constant(n->b)->getZExtValue();
      stack.pop_back();
      zeroBits[x.id()] = *a == n->a.width() ? x.width()
                         : *a > skip ? std::min(*a - skip, x.width()) : 0;
      continue;
    }
    if (n->op == Op::Shl) {
      // Shift amount is below x.width() because shl folds larger ones (#712).
      const APInt *sh = constant(n->b);
      std::optional<unsigned> a = get(n->a);
      if (!a) {
        stack.push_back(n->a);
        continue;
      }
      stack.pop_back();
      zeroBits[x.id()] = static_cast<unsigned>(
          std::min<uint64_t>(static_cast<uint64_t>(*a) + sh->getZExtValue(), x.width()));
      continue;
    }
    if (n->op == Op::ZExt || n->op == Op::SExt) {
      std::optional<unsigned> a = get(n->a);
      if (!a) {
        stack.push_back(n->a);
        continue;
      }
      stack.pop_back();
      zeroBits[x.id()] = *a == n->a.width() ? x.width() : *a;
      continue;
    }
    const Ref &lhs = n->op == Op::Ite ? n->b : n->a;
    const Ref &rhs = n->op == Op::Ite ? n->c : n->b;
    std::optional<unsigned> b = get(rhs);
    if (n->op == Op::Concat && b && *b != rhs.width()) {
      stack.pop_back();
      zeroBits[x.id()] = *b;
      continue;
    }
    std::optional<unsigned> a = get(lhs);
    if (!a)
      stack.push_back(lhs);
    if (!b)
      stack.push_back(rhs);
    if (!a || !b)
      continue;
    stack.pop_back();
    unsigned res = 0;
    if (n->op == Op::Concat)
      res = *b == rhs.width() ? *b + *a : *b;
    else if (n->op == Op::Mul)
      res = std::min(*a + *b, x.width());
    else if (n->op == Op::BVAnd)
      res = std::max(*a, *b);
    else
      res = std::min(*a, *b);
    zeroBits[x.id()] = res;
  }
  return *get(e);
}

Ref Terms::countZeros(const Ref &a, bool leading) {
  unsigned w = a.width();
  if (const APInt *c = constant(a))
    return bv(leading ? c->countl_zero() : c->countr_zero(), w);
  unsigned low = zeros(a), high = unsignedBits(a);
  unsigned bits = std::bit_width(w);
  Ref result = bv(w, bits);
  // Later set bits override earlier ones. Only the possible nonzero
  // window matters, but the count is relative to the original width.
  for (unsigned i = low; i < high; ++i) {
    unsigned bit = leading ? i : high - 1 - (i - low);
    result = ite(eq(extract(a, bit, bit), bv(1, 1)),
                 bv(leading ? w - 1 - bit : bit, bits), result);
  }
  return zext(result, w - bits);
}

Ref Terms::store(const Ref &array, const Ref &index, const Ref &value) {
  // Storing a constant array's own value changes nothing. A flush stores each
  // byte's provenance, which for a zero-filled object's own arrays is the
  // value they already hold, so that array stays constant.
  if (auto it = filled.find(array.id()); it != filled.end() && it->second.second == value)
    return array;
  if (const Node *vn = node(value); vn && vn->op == Op::Select && vn->a == array && vn->b == index)
    return array;
  if (const Node *an = node(array); an && an->op == Op::Store && an->b == index)
    return store(an->a, index, value);
  if (const APInt *ci = constant(index)) {
    Ref arr = array;
    unsigned steps = 16;
    if (Ref cur = read(arr, *ci, steps); cur == value)
      return array;
  }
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
