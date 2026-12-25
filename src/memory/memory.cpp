#include "memory/memory.h"
#include "memory/table.h"
#include "ir/debug.h"

#include "util/unsupported.h"
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Support/SaveAndRestore.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/GlobalVariable.h>
#include <set>
#include <utility>
#include <vector>

using namespace llvm;
using vereda::encode::Term;
using camada::SMTSortRef;
using vereda::Unsupported;

namespace vereda::memory {

static const unsigned ObjBits = 32;
static const int64_t IntProvenance = -1; // a byte that holds no pointer
// A byte nothing wrote. Read from a heap or stack object, a pointer made of
// it points into this pseudo-object unless it is null: dereferencing it is
// undefined (Memory::garbage). Elsewhere it reads as an integer's.
static const int64_t GarbageProvenance = -2;
// A byte the environment wrote: the outside memory and argv's at the
// program's start, and what a call without a body or
// __VERIFIER_nondet_memory writes. It holds no pointer to an object, as an
// integer's, but a pointer read from it is null or past the first page.
static const int64_t EnvProvenance = -3;
// A pointer the program made from an address that names no object, a
// literal or computed (Memory::firstPage): its bytes read
// as an integer's, but a pointer read from them is invalid.
static const int64_t NoObjectProvenance = -4;
// A pointer the runtime wrote (main's argv past the modelled entries, envp's
// entries): its bytes hold null or an address past the first page, read as
// an integer's (Memory::runtimePointers).
static const int64_t RuntimeProvenance = -5;

// A pointer converted to a machine integer. Pointer loads still convert
// its address afresh, but the exit scan can recognize a whole saved word.
static const int64_t AddressProvenance = -6;

static bool provenanceTag(uint64_t id) {
  return id == uint32_t(IntProvenance) || id == uint32_t(GarbageProvenance) ||
         id == uint32_t(EnvProvenance) || id == uint32_t(NoObjectProvenance) ||
         id == uint32_t(RuntimeProvenance) || id == uint32_t(AddressProvenance);
}

static unsigned storeBits(const DataLayout &dl, Type *ty) {
  return 8 * dl.getTypeStoreSize(ty).getFixedValue();
}

Memory::Memory(encode::Terms &t, const DataLayout &dl, bool trackInit)
    : t(t), s(t.solver()), dl(dl), ptrBits(dl.getPointerSizeInBits(0)), trackInit(trackInit) {
  if (dl.isBigEndian())
    throw Unsupported("big-endian targets");
  objects.push_back({t.bv(0, ptrBits), t.bv(0, ptrBits), t.boolean(true), 0, false, true});
  exposedObjects.push_back(0);
  end = t.bv(FirstPage - 1, ptrBits);
  lowEnd = firstHigh = t.bv(0, ptrBits);
  emptyHigh = t.boolean(true);
  leakWordsMissed = t.boolean(false);
}

SMTSortRef Memory::pointerSort() { return s.mkBVSort(ObjBits + ptrBits); }
Term Memory::ptr(Term obj, Term off) { return t.concat(obj, off); }
Term Memory::null() { return t.bv(0, ObjBits + ptrBits); }
Term Memory::object(Term p) {
  return t.extract(p, ObjBits + ptrBits - 1, ptrBits);
}
Term Memory::offset(Term p) { return t.extract(p, ptrBits - 1, 0); }
Term Memory::advance(Term p, Term delta) {
  Term r = t.advancePointer(p, delta);
  return preserveNoObject(p, r);
}
Term Memory::preserveNoObject(Term p, Term r) {
  if (trackGarbage && hasNoObjectAddresses && r != p && !t.constant(r)) {
    Term none = firstPage(p, true);
    if (!t.isFalse(none)) {
      noObjectOf.try_emplace(r.id(), r, none);
      firstPageOf.try_emplace(r.id(), r, t.lor(firstPage(r), none));
    }
  }
  return r;
}
Term Memory::mask(Term p, Term m) {
  if (const APInt *mv = t.constant(m); mv && mv->isAllOnes())
    return p;
  Term c, x, y;
  if (t.split(p, c, x, y))
    return t.ite(c, mask(x, m), mask(y, m));
  Term obj = object(p), r;
  if (const APInt *id = t.constant(obj); id && id->ult(objects.size())) {
    uint64_t o = id->getZExtValue();
    if (o == 0)
      r = ptr(obj, t.bvand(offset(p), m));
    // When m only clears bits already zero in base(o), ((base + off) & m) - base == off & m.
    uint64_t a = objects[o].align;
    if (const APInt *mv = t.constant(m);
        mv && a > 1 && isPowerOf2_64(a) && (~*mv).ult(a))
      r = ptr(obj, t.bvand(offset(p), m));
  }
  if (!r)
    r = ptr(obj, t.sub(t.bvand(address(p), m), base(obj)));
  return preserveNoObject(p, r);
}
Term Memory::bytePtr(Term p, uint64_t i) {
  if (!i)
    return p;
  return advance(p, t.bv(i, ptrBits));
}
// Fresh placements: objects whose address the program cannot observe keep
// a gapped chain, so their one-past addresses are unique; observed objects
// take any disjoint order (sorted runs) and may meet at one past. Reuse may
// extend beyond the original request, so check reused ranges explicitly.
// No object reaches into the last page, which holds the error pointers
// (Linux's ERR_PTR, MAP_FAILED) as the first holds null: a compare with a
// constant in either page can then tell nothing of where objects lie.
Term Memory::lastPage() {
  APInt end = lowerHalf ? APInt::getSignedMaxValue(ptrBits) : APInt::getMaxValue(ptrBits);
  return t.bv(end.getZExtValue() - (FirstPage - 1), ptrBits);
}
Term Memory::belowLastPage(Term b, Term size) {
  // Keep the endpoint shared with placement and separation constraints.
  // Moving the size to the other side was slower even for constant sizes.
  return t.land(t.lnot(t.addCarry(b, size)), t.ule(t.add(b, size), lastPage()));
}
void Memory::reserveRange(encode::Terms &t, unsigned ptrBits, FreeOrderState &st,
                          const DeferredRange &r) {
  auto &s = t.solver();
  auto commit = [&](const LayoutRange &range) {
    auto run = std::make_shared<LayoutRun>();
    run->rows.push_back({range.active, t.ite(range.active, range.base, t.bv(0, ptrBits)),
                                     t.ite(range.active, range.past, t.bv(0, ptrBits))});
    run->count = t.ite(range.active, t.bv(1, 1), t.bv(0, 1));
    size_t level = 0;
    while (level < st.runs.size() && st.runs[level]) {
      const auto &old = *st.runs[level];
      auto merged = std::make_shared<LayoutRun>();
      merged->rows = old.rows;
      merged->rows.insert(merged->rows.end(), run->rows.rbegin(), run->rows.rend());
      auto &rows = merged->rows;
      // Two increasing runs, one reversed, form a bitonic sequence.
      for (size_t stride = rows.size() / 2; stride; stride /= 2)
        for (size_t i = 0; i < rows.size(); ++i) {
          size_t j = i ^ stride;
          if (i >= j) continue;
          auto a = rows[i], b = rows[j];
          Term swap = t.lor(t.land(t.lnot(a.active), b.active),
              t.land(t.land(a.active, b.active), t.ugt(a.base, b.base)));
          rows[i] = {t.ite(swap, b.active, a.active), t.ite(swap, b.base, a.base),
                     t.ite(swap, b.past, a.past)};
          rows[j] = {t.ite(swap, a.active, b.active), t.ite(swap, a.base, b.base),
                     t.ite(swap, a.past, b.past)};
        }
      for (size_t i = 1; i < rows.size(); ++i)
        t.addLayout(t.implies(rows[i].active, t.ult(rows[i - 1].past, rows[i].base)));
      merged->count = t.add(t.zext(old.count, 1), t.zext(run->count, 1));
      run = std::move(merged);
      st.runs[level++].reset();
    }
    unsigned bits = run->count.width();
    run->bases = run->pasts = t.constArray(s.mkBVSort(bits), t.bv(0, ptrBits));
    for (size_t i = 0; i < run->rows.size(); ++i) {
      run->bases = t.store(run->bases, t.bv(i, bits), run->rows[i].base);
      run->pasts = t.store(run->pasts, t.bv(i, bits), run->rows[i].past);
    }
    if (level == st.runs.size()) st.runs.emplace_back();
    st.runs[level] = std::move(run);
  };
  auto gap = [&](const LayoutRange &range, const LayoutRun &run) {
    unsigned bits = run.count.width();
    Term rank = t.bv(0, bits);
    // Count the live bases <= the new base. Inactive rows form a suffix.
    for (size_t stride = run.rows.size(); stride; stride /= 2) {
      Term probe = t.add(rank, t.bv(stride - 1, bits));
      Term before = t.land(t.ult(probe, run.count),
                           t.ule(t.select(run.bases, probe), range.base));
      rank = t.ite(before, t.add(rank, t.bv(stride, bits)), rank);
    }
    Term lower = t.lor(t.eq(rank, t.bv(0, bits)),
        t.ult(t.select(run.pasts, t.sub(rank, t.bv(1, bits))), range.base));
    Term upper = t.lor(t.eq(rank, run.count), t.ult(range.past, t.select(run.bases, rank)));
    t.addLayout(t.implies(range.active, t.land(lower, upper)));
  };
  if (r.observed && st.exposed.size() == ptrBits) {
    for (const auto &old : st.pending) commit(old);
    st.pending.clear();
    st.exposed.clear();
  }
  auto separate = [&](const LayoutRange &old) {
    Term disjoint;
    // Both bases are multiples of their common power-of-two alignment.
    // In alignment units, overlap is one circular interval [-left,right].
    // Translating it by left makes disjointness a single unsigned test.
    // Arbitrary-header queries retain endpoint order atoms for sorted-run
    // propagation. Otherwise use a singleton inequality, or distance only
    // at the original width, without a quotient extraction.
    const APInt *aSize = t.constant(r.size), *bSize = t.constant(old.size);
    uint64_t alignment = std::min(std::max<uint64_t>(r.align, 1),
                                  std::max<uint64_t>(old.align, 1));
    if (!st.endpointDisjointness && aSize && bSize &&
        aSize->getActiveBits() <= 64 && bSize->getActiveBits() <= 64 &&
        isPowerOf2_64(std::max<uint64_t>(r.align, 1)) &&
        isPowerOf2_64(std::max<uint64_t>(old.align, 1))) {
      using U = unsigned __int128;
      unsigned shift = Log2_64(alignment);
      if (shift < ptrBits) {
        U a = aSize->getZExtValue(), b = bSize->getZExtValue();
        U aEnd = r.observed ? (a ? a - 1 : 0) : a;
        U bEnd = old.observed ? (b ? b - 1 : 0) : b;
        U left = (bEnd + !r.observed) / alignment;
        U right = (aEnd + !old.observed) / alignment;
        unsigned bits = ptrBits - shift;
        if (left + right < (U(1) << bits)) {
          if (!left && !right) {
            disjoint = t.lnot(t.eq(r.origin, old.origin));
          } else if (!shift) {
            Term delta = t.sub(old.origin, r.origin);
            disjoint = t.ugt(t.add(delta, t.bv(uint64_t(left), bits)),
                             t.bv(uint64_t(left + right), bits));
          }
        }
      }
    }
    if (!disjoint)
      disjoint = t.lor(t.ult(r.past, old.base), t.ult(old.past, r.base));
    t.addLayout(t.implies(t.land(r.active, old.active), disjoint));
  };
  if (r.observed) {
    for (const auto &old : st.pending) separate(old);
  } else {
    for (size_t i : st.exposed) separate(st.pending[i]);
  }
  LayoutRange next = r;
  if (r.observed) st.exposed.push_back(st.pending.size());
  for (const auto &run : st.runs)
    if (run) gap(next, *run);
  st.pending.push_back(next);
}

void Memory::emitFreeOrder(encode::Terms &t, unsigned ptrBits, FreeOrderState &live) {
  if (live.emitted)
    return;
  // The exact dump must expand the same ranges without draining the live
  // queue. Its immutable sorted runs can be shared with the copy.
  std::optional<FreeOrderState> snapshot;
  auto &st = t.dumpingLayout() ? snapshot.emplace(live) : live;
  st.emitted = true;
  if (st.chainOrder) {
    t.addLayout(t.lnot(st.chainOrder));
    if (!snapshot && t.chainOrder() == st.chainOrder)
      t.setChainOrder({}, {});
  }
  auto pending = std::move(st.deferred);
  st.deferred.clear();
  for (const auto &r : pending)
    reserveRange(t, ptrBits, st, r);
}

// Below the sorted-run threshold, reserveRange compares each observed
// range to every hidden range and each other observed range once. Apply
// the pointer-width budget to those comparisons. Reaching the sorted-run
// threshold still warrants a chain regardless of the hidden population.
static bool preferChain(const Memory::FreeOrderState &st, unsigned bits) {
  uint64_t observed = st.observedCount;
  if (observed >= bits)
    return true;
  uint64_t hidden = st.deferred.size() - observed;
  return observed && observed * hidden + observed * (observed - 1) / 2 >= bits;
}

static Term alignedAddress(encode::Terms &t, Term addr, uint64_t align) {
  if (align == 1)
    return t.boolean(true);
  if (isPowerOf2_64(align)) {
    unsigned low = std::min<unsigned>(Log2_64(align), addr.width());
    return t.eq(t.extract(addr, low - 1, 0), t.bv(0, low));
  }
  return t.eq(t.bvand(addr, t.bv(align - 1, addr.width())), t.bv(0, addr.width()));
}

// Each member satisfies objects[id].exists => select(dead, id). Existence
// is immutable, so these summaries can be shared by every allocation snapshot.
const llvm::BitVector &Memory::surelyDead(Term dead) {
  if (auto it = surelyDeadSets.find(dead.id()); it != surelyDeadSets.end())
    return it->second;
  llvm::SmallVector<std::pair<uint64_t, bool>, 8> writes;
  llvm::BitVector set;
  for (Term at = dead, a, i, v;;) {
    if (auto it = surelyDeadSets.find(at.id()); it != surelyDeadSets.end()) {
      set = it->second;
      break;
    }
    if (t.stored(at, a, i, v)) {
      if (const APInt *k = t.constant(i)) {
        if (k->ult(objects.size()))
          writes.push_back({k->getZExtValue(), t.isTrue(v)});
      } else if (!t.isTrue(v)) {
        break; // An unknown index may clear any earlier flag.
      }
      at = a;
      continue;
    }
    Term c, x, y;
    if (t.choice(at, c, x, y)) {
      set = surelyDead(x);
      llvm::BitVector other = surelyDead(y);
      unsigned size = std::max(set.size(), other.size());
      set.resize(size);
      other.resize(size);
      for (unsigned id = 0; id < size; ++id) {
        bool left = set.test(id), right = other.test(id);
        set[id] = (left && right) ||
                  (left && t.entails(objects[id].exists, c)) ||
                  (right && t.entailsNot(objects[id].exists, c));
      }
    }
    break;
  }
  for (auto [id, isDead] : llvm::reverse(writes)) {
    if (id >= set.size())
      set.resize(id + 1);
    set[id] = isDead;
  }
  return surelyDeadSets[dead.id()] = std::move(set);
}

void Memory::deferHeapPairs(const Object &o, const State *life) {
  auto ranges = delayedHeap.lock();
  auto append = [&](const Object &object) {
    // Only a heap pair consults the newer allocation's heap lifetime map.
    uint64_t id = object.kind == Kind::Heap ? &object - objects.data() : 0;
    ranges->push_back({object.base, t.add(object.base, object.size), object.exists,
                       object.reused ? object.reused : t.boolean(false), id});
  };
  if (!ranges) {
    // The first possible reuse must also avoid earlier, fresh ranges.
    ranges = std::make_shared<std::vector<HeapRange>>();
    delayedHeap = ranges;
    for (size_t i = 1; i < objects.size(); ++i)
      if (&objects[i] != &o && objects[i].laidOut)
        append(objects[i]);
  }
  size_t index = ranges->size();
  append(o);
  Term dead = life ? life->dead : Term{};
  uint64_t through = life ? life->deadThrough : 0;
  // The memory may be released before the solver consumes this layout.
  t.deferLayout([ranges, index, dead, through, &t = t] {
    const auto &current = (*ranges)[index];
    for (const auto &old : ArrayRef(*ranges).take_front(index)) {
      Term guard = t.land(t.land(current.exists, old.exists), t.lor(current.reuse, old.reuse));
      if (t.isFalse(guard)) continue;
      if (current.id && old.id && old.id <= through)
        guard = t.land(guard, t.lnot(t.select(dead, t.bv(old.id, ObjBits))));
      t.addLayout(t.separationConstraint({guard, current.base, current.past, old.base, old.past}));
    }
  });
}

void Memory::place(const Object &o, Term past, const State *lifetimes) {
  Term b = o.base;
  Term reused = o.reused ? o.reused : t.boolean(false);
  if (!past)
    past = t.add(b, o.size);
  // An integer read anywhere in the program can enable heap reuse even
  // when the walk never observes a base. As long as the allocator can fit
  // every object without reuse, such a query needs no pair constraints.
  // Retain the lifetime array once per placement and expand the pairs on
  // publication or an exact dump. Stack reuse has its own lifetime rules.
  if (reuseFreed && !reuseStack && !reusedObjects.empty() && t.delayingLayout()) {
    deferHeapPairs(o, lifetimes);
  } else if (reuseStack || (reuseFreed && firstHeap < objects.size())) {
    // Deferred placements can occur in either order. Check a pair when
    // its second layout is bound, including stacks placed after a reuse.
    // A fresh range needs separation only from potential reuses.
    size_t count = o.reused ? objects.size() : reusedObjects.size();
    for (size_t i = o.reused ? 1 : 0; i < count; ++i) {
      size_t id = o.reused ? i : reusedObjects[i];
      const Object &other = objects[id];
      if (&other == &o || !other.laidOut) continue;
      if (reuseStack && o.kind == Kind::Stack && other.kind == Kind::Stack) {
        const Object &newer = &o > &other ? o : other;
        size_t older = &o > &other ? id : &o - objects.data();
        if (newer.allocationDead && older <= newer.allocationDeadThrough) {
          const auto &surely = surelyDead(newer.allocationDead);
          if (older < surely.size() && surely.test(older)) continue;
        }
      }
      Term both = t.land(o.exists, other.exists);
      if (t.isFalse(both)) continue;
      if (reuseStack && o.kind == Kind::Stack && other.kind == Kind::Stack) {
        const Object &newer = &o > &other ? o : other;
        size_t older = &o > &other ? id : &o - objects.data();
        if (newer.allocationDead && older <= newer.allocationDeadThrough) {
          Term dead = t.select(newer.allocationDead, t.bv(older, ObjBits));
          // A returned object's death may be conditional on the same
          // guard as its existence. Avoid constructing a range constraint
          // when the pair's existence already implies that death.
          if (t.entails(both, dead)) continue;
          both = t.land(both, t.lnot(dead));
        }
      } else if (o.kind == Kind::Heap && other.kind == Kind::Heap) {
        // The threaded walker checks heap pairs in schedule order.
        if (!lifetimes) continue;
        both = t.land(both, t.lnot(deadAt(*lifetimes, id)));
      }
      if (t.isFalse(both)) continue;
      Term either = other.reused ? t.lor(reused, other.reused) : reused;
      Term guard = t.land(both, either), otherPast = t.add(other.base, other.size);
      if (reuseStack && t.deferSeparation(guard, b, past, other.base, otherPast))
        continue;
      Term separate = t.lor(t.ult(past, other.base), t.ult(otherPast, b));
      t.addLayout(t.implies(guard, separate));
    }
  }
  // Until an observed object is placed, every layout is main's chain.
  if (o.observed)
    flexibleOrder = true;
  if (flexibleOrder) {
    // Observed objects may take every order. Hidden objects retain their chain
    // below. Observed objects never advance that chain.
    // Reused ranges are checked above with the existing lifetime rules.
    if (o.observed) {
      Term layout = t.land(t.ugt(b, t.bv(0, ptrBits)), belowLastPage(b, o.size));
      if (o.kind != Kind::Heap)
        layout = t.land(layout, t.uge(b, t.bv(FirstPage, ptrBits)));
      if (o.align > 1)
        layout = t.land(layout, alignedAddress(t, b, o.align));
      t.addLayout(t.implies(o.exists, layout));
    }
    // A range includes both its start and its end: two
    // ranges are disjoint when one's end is below the other's start. An
    // observed object spans its own bytes (an empty one keeps one), so two of
    // them may meet at one past; a hidden one adds a byte on each side, which
    // keeps its one-past address and its base off every other object.
    auto makeRange = [&](const Object &range, Term limit) -> std::optional<DeferredRange> {
      Term active = t.land(range.exists, t.lnot(range.reused ? range.reused : t.boolean(false)));
      if (t.isFalse(active)) return std::nullopt;
      Term one = t.bv(1, ptrBits), zero = t.bv(0, ptrBits);
      Term start = range.observed ? range.base : t.sub(range.base, one);
      Term last = range.observed
          ? t.add(range.base, t.ite(t.eq(range.size, zero), zero, t.sub(range.size, one)))
          : limit;
      return DeferredRange{start, last, active, range.base, range.size, range.align, range.observed};
    };
    auto reserve = [&](const Object &range, Term limit) {
      auto r = makeRange(range, limit);
      if (!r) return;
      if (deferFreeOrder && !freeOrder->emitted) {
        freeOrder->deferred.push_back(*r);
        if (r->observed)
          ++freeOrder->observedCount;
      } else {
        reserveRange(t, ptrBits, *freeOrder, *r);
      }
    };
    if (!orderInitialized) {
      orderInitialized = true;
      if (!reserveLastPage) {
        reserveLastPage = true;
        Term top = lastPage();
        if (end != t.bv(FirstPage - 1, ptrBits))
          t.addLayout(t.ule(end, top));
        if (lowEnd != t.bv(0, ptrBits))
          t.addLayout(t.ule(lowEnd, top));
      }
      if (deferFreeOrder && !freeOrder->emitted) {
        freeOrder->chainOrder = t.symbol("chainOrder#" + std::to_string(fresh++), s.mkBoolSort());
        freeOrder->chainEnd = end;
        auto st = freeOrder;
        unsigned bits = ptrBits;
        t.setChainOrder(
            freeOrder->chainOrder,
            [&t = this->t, bits, st] { emitFreeOrder(t, bits, *st); },
            [bits, st] { return preferChain(*st, bits); });
      }
      for (size_t id = 1; id < objects.size(); ++id) {
        const Object &other = objects[id];
        if (&other != &o && other.laidOut)
          reserve(other, t.add(other.base, other.size));
      }
    }
    reserve(o, past);
    // The chain starts each range (as reserve() widens it) above the end of
    // the previous one, so every chain layout is a free-order layout: a
    // hidden object keeps its byte after an empty observed one too.
    if (deferFreeOrder && !freeOrder->emitted)
      if (auto r = makeRange(o, past)) {
        Term above = t.ugt(r->base, freeOrder->chainEnd);
        if (o.kind == Kind::Heap)
          above = t.land(above, t.uge(b, t.bv(FirstPage, ptrBits)));
        if (lowEnd != t.bv(0, ptrBits))
          above = t.land(above, t.ugt(r->base, lowEnd));
        t.addLayout(t.implies(t.land(freeOrder->chainOrder, r->active), above));
        freeOrder->chainEnd = t.ite(r->active, r->past, freeOrder->chainEnd);
      }
    if (o.observed)
      return;
  }
  Term low = o.kind == Kind::Heap ? t.ult(b, t.bv(FirstPage, ptrBits)) : t.boolean(false);
  Term empty = emptyHigh;
  Term room, lowPast;
  // Before any ordinary base exists, a prior low object may extend
  // above the page. The first ordinary base must also follow it.
  auto ordinary = [&] {
    Term after = t.ugt(b, end);
    if (!t.isFalse(empty) && lowEnd != t.bv(0, ptrBits))
      after = t.land(after, t.ugt(b, lowEnd));
    return after;
  };
  if (o.kind == Kind::Heap) {
    // Only the page offset contributes to the end of a low allocation.
    Term within = t.bvand(b, t.bv(FirstPage - 1, ptrBits));
    lowPast = t.add(within, o.size);
    const APInt *size = t.constant(o.size);
    bool contained = isPowerOf2_64(o.align) && size && size->ult(o.align);
    if (contained && (t.isFalse(empty) || lowEnd == t.bv(0, ptrBits))) {
      // Even one past the last aligned low start fits on the page.
      // Compare once against the endpoint of the chosen range.
      room = t.ugt(b, t.ite(low, lowEnd, end));
    } else {
      Term below = t.lor(empty, t.ult(lowPast, firstHigh));
      Term lowRoom = contained ? t.ugt(within, lowEnd) : t.land(t.ugt(within, lowEnd), below);
      room = t.ite(low, lowRoom, ordinary());
    }
  } else {
    room = ordinary();
  }
  // A reusable stack range can lack a predecessor, so the chain ends that a
  // later reservation bounds do not cover it: keep it below the last page
  // always, directly on its base for a fixed extent. Without the
  // reservation any other object need only not wrap.
  Term fits;
  if (o.reused && o.kind == Kind::Stack && t.constant(o.size)) {
    Term top = lastPage();
    fits = t.land(t.ule(o.size, top), t.ule(b, t.sub(top, o.size)));
  } else if (!reserveLastPage) {
    fits = t.lnot(t.uaddo(b, o.size));
  } else {
    fits = belowLastPage(b, o.size);
  }
  Term layout = t.land(t.lor(reused, room), fits);
  if (reuseStack && o.kind == Kind::Stack)
    layout = t.land(layout, t.ugt(b, t.bv(FirstPage, ptrBits)));
  else if (o.reused)
    layout = t.land(layout, t.ugt(b, t.bv(0, ptrBits)));
  if (o.align > 1)
    layout = t.land(layout, alignedAddress(t, b, o.align));
  t.addLayout(t.implies(o.exists, layout));
  Term allocated = t.land(o.exists, t.lnot(reused));
  if (lowPast)
    lowEnd = t.ite(t.land(allocated, low), lowPast, lowEnd);
  Term high = t.land(allocated, t.lnot(low));
  if (!t.isFalse(empty)) {
    firstHigh = t.ite(t.land(empty, high), b, firstHigh);
    emptyHigh = t.land(empty, t.lnot(high));
  }
  end = t.ite(high, past, end);
}

void Memory::markPossiblyFreed(uint64_t id) {
  // A possibly freed start no longer wins at a shared boundary.
  if (!objects[id].possiblyFreed) {
    objects[id].possiblyFreed = true;
    addressScans.clear();
  }
}

void Memory::ensureLayout(uint64_t id) {
  if (id == 0 || id >= objects.size() || objects[id].laidOut)
    return;
  Object &o = objects[id];
  if (auto log = layoutJournal.lock())
    log->placed.push_back(id);
  o.laidOut = true;
  place(o);
  if (allBaseRows)
    pinBase(id);
}

void Memory::pinBase(uint64_t id) {
  if (baseRows.insert(id).second) {
    if (auto log = layoutJournal.lock())
      log->bases.push_back(id);
    Term b = id == uint32_t(GarbageProvenance) ? objects[0].base : objects[id].base;
    Term k = t.bv(id, ObjBits);
    t.addConstraint(t.eq(t.select(bases, k), b));
    t.pinSelect(bases, k, b);
  }
}

void Memory::pinSize(uint64_t id) {
  if (sizeRows.insert(id).second) {
    if (auto log = layoutJournal.lock())
      log->sizes.push_back(id);
    Term sz = objects[id].size;
    Term k = t.bv(id, ObjBits);
    t.addConstraint(t.eq(t.select(sizes, k), sz));
    t.pinSelect(sizes, k, sz);
  }
}

// A load can join the ids and addresses of several objects under the
// same guards. Check every pair before folding the offset to zero, even
// when base(obj) needs a symbolic table lookup.
bool Memory::matchingBases(Term obj, Term bits) {
  SmallVector<std::pair<Term, Term>, 8> work{{obj, bits}};
  llvm::SmallDenseSet<std::pair<const void *, const void *>, 8> seen;
  while (!work.empty()) {
    auto [id, addr] = work.pop_back_val();
    if (!seen.insert({id.id(), addr.id()}).second)
      continue;
    if (const APInt *o = t.constant(id)) {
      if (o->uge(objects.size()) || objects[o->getZExtValue()].base != addr)
        return false;
      continue;
    }
    Term c, x, y, d, a, b;
    if (!t.choice(id, c, x, y) || !t.choice(addr, d, a, b) || c != d)
      return false;
    work.append({{x, a}, {y, b}});
  }
  return true;
}

Term Memory::base(Term obj) {
  Term c, x, y;
  if (t.split(obj, c, x, y))
    return t.ite(c, base(x), base(y));
  // A pointer of bytes nothing wrote has its bits for an address, as one
  // made from an integer (object 0) has: they may hold any object's.
  Term garbage = t.bv(GarbageProvenance, ObjBits);
  if (obj == garbage)
    return objects[0].base;
  if (const APInt *id = t.constant(obj); id && id->ult(objects.size())) {
    uint64_t idx = id->getZExtValue();
    ensureLayout(idx);
    return objects[idx].base;
  }

  // Ask for completeness explicitly. candidates()'s ordinary exposed-only
  // fallback is not a proof that a symbolic ID cannot name a private row.
  // An unexplained read must retain all rows.
  bool unknown = false;
  auto ids = candidates(obj, true, &unknown);
  for (uint64_t id : ids)
    if (id >= objects.size() && !provenanceTag(id))
      unknown = true;
  if (!bases)
    bases = t.symbol("bases", s.mkArraySort(s.mkBVSort(ObjBits), s.mkBVSort(ptrBits)));
  if (unknown && !allBaseRows) {
    // An opaque read can name every exposed object. Finite reads only need
    // the rows below; creating their table must not place unrelated objects.
    for (uint64_t id : ArrayRef(exposedObjects).drop_front())
      ensureLayout(id);
    // An opaque ID may name even a future private allocation. Preserve the
    // general API's full-table invariant, including later materializations.
    allBaseRows = true;
    for (unsigned id = 0; id < objects.size(); ++id)
      if (id == 0 || objects[id].laidOut)
        pinBase(id);
    if (trackGarbage)
      pinBase(uint32_t(GarbageProvenance));
  }
  // A complete set names only existing objects. Future allocations and other
  // materialized private addresses cannot affect this select; publish them
  // only if a later decode actually names them (or has an opaque ID).
  for (uint64_t id : ids) {
    if (id < objects.size()) {
      ensureLayout(id);
      pinBase(id);
    } else if (id == uint32_t(GarbageProvenance)) {
      pinBase(id);
    }
  }
  return t.select(bases, obj);
}

// Choices may share arms and chain once per loop iteration. Visit the
// left arm first, then the right, without using the C++ call stack.
// A known identity takes precedence over splitting. A missing optional
// aborts the walk, whereas an empty Term is a cacheable answer for isNull.
template <class Memo, class Leaf>
static Term mapChoiceDAG(
    encode::Terms &t, Term root, Memo &memo, Leaf leaf,
    function_ref<bool(Term, Term &, Term &, Term &)> split = nullptr,
    function_ref<Term(Term)> known = nullptr,
    function_ref<Term(Term, Term, Term)> join = nullptr) {
  SmallVector<std::pair<Term, bool>, 16> work{{root, false}};
  while (!work.empty()) {
    auto [node, ready] = work.pop_back_val();
    if (memo.contains(node.id()))
      continue;
    if (known)
      if (Term value = known(node)) {
        memo[node.id()] = value;
        continue;
      }
    Term c, x, y;
    if (!(split ? split(node, c, x, y) : t.choice(node, c, x, y))) {
      std::optional<Term> value = leaf(node);
      if (!value)
        return {};
      memo[node.id()] = *value;
    } else if (!ready) {
      work.push_back({node, true});
      if (!memo.contains(y.id()))
        work.push_back({y, false});
      if (!memo.contains(x.id()))
        work.push_back({x, false});
    } else {
      memo[node.id()] = join ? join(c, x, y)
                             : t.ite(c, memo.lookup(x.id()), memo.lookup(y.id()));
    }
  }
  return memo.lookup(root.id());
}

// What a table holds at a symbolic offset, from arms that each test one
// offset of a complete domain. Entries with the most common value need no
// test: another arm holds, or that value does.
static Term tableValue(encode::Terms &t, MutableArrayRef<std::pair<Term, Term>> arms) {
  llvm::SmallDenseMap<const void *, unsigned, 16> uses;
  for (const auto &arm : arms)
    ++uses[arm.second.id()];
  std::swap(arms.front(), *llvm::max_element(arms, [&](const auto &a, const auto &b) {
    return uses.lookup(a.second.id()) < uses.lookup(b.second.id());
  }));
  return t.choose(arms);
}

Term Memory::size(Term obj) {
  auto row = [this](Term o) {
    if (const APInt *id = t.constant(o); id && id->ult(objects.size()))
      return objects[id->getZExtValue()].size;
    // Borrow a cached candidate list only until we have decided whether a
    // uniform size folds this read. Publishing a complete table makes any
    // remaining candidates irrelevant as soon as uniformity fails.
    bool unknown = false;
    SmallVector<uint64_t, 4> collected;
    ArrayRef<uint64_t> ids;
    auto cached = pointerCandidates[true].find(o.id());
    if (cached != pointerCandidates[true].end()) {
      ids = cached->second.ids;
      unknown = cached->second.fromMemory;
    } else {
      collected = candidates(o, true, &unknown);
      ids = collected;
    }
    Term commonSize;
    bool uniform = !unknown && !ids.empty();
    for (uint64_t id : ids) {
      if (allSizeRows && !uniform)
        return t.select(sizes, o);
      if (id >= objects.size()) {
        uniform = false;
        if (!provenanceTag(id))
          unknown = true;
      } else if (uniform) {
        if (!commonSize)
          commonSize = objects[id].size;
        else if (objects[id].size != commonSize)
          uniform = false;
      }
    }
    if (uniform)
      return commonSize;
    if (!sizes)
      sizes = t.symbol("sizes", s.mkArraySort(s.mkBVSort(ObjBits), s.mkBVSort(ptrBits)));
    if (unknown && !allSizeRows) {
      allSizeRows = true;
      for (unsigned id = 0; id < objects.size(); ++id)
        pinSize(id);
    }
    if (!allSizeRows)
      for (uint64_t id : ids)
        if (id < objects.size())
          pinSize(id);
    return t.select(sizes, o);
  };
  // Constant leaves fold equal sizes. A single unknown leaf keeps the
  // original one-row lookup for the entire selector.
  DenseMap<const void *, Term> memo;
  auto split = [&](Term o, Term &c, Term &x, Term &y) {
    return t.projectedChoice(o, c, x, y);
  };
  auto leaf = [&](Term o) -> std::optional<Term> {
    if (!t.constant(o))
      return std::nullopt;
    return row(o);
  };
  if (Term result = mapChoiceDAG(t, obj, memo, leaf, split))
    return result;
  return row(obj);
}

Term Memory::fits(Term size) {
  // Several objects near PTRDIFF_MAX on one path cannot all be
  // laid out, which ends that path; a real allocator would return null.
  return t.ule(size, t.lshr(t.bvnot(t.bv(0, ptrBits)),
                                    t.bv(1, ptrBits)));
}

Term Memory::allocate(Term size, uint64_t align, Term exists, bool exposed, Kind kind,
                      State *freed, Term scheduledReuse, bool freshStack, bool guaranteed) {
  rootAddressReads.clear();
  addressScans.clear();
  if (objects.size() >= uint32_t(GarbageProvenance))
    throw Unsupported("object identity space exhausted");
  // A saved integer address can reach a replacement local even when that
  // local never exposes its own address directly.
  if (reuseStack && kind == Kind::Stack && freed) {
    exposeReusedStack |= expiredExposedStack;
    exposed |= exposeReusedStack;
  }
  unsigned id = objects.size();
  Term b = t.symbol("base#" + std::to_string(nextBase++), s.mkBVSort(ptrBits));
  t.layoutBase(b);
  baseToObj[b.id()] = id;
  // Build the endpoint alongside its base, keeping the term order of
  // ordinary layouts independent of the low heap range.
  Term past = t.add(b, size);
  // A fresh block cannot start at a string already live on entry to main.
  // Constrain the base even if the first read of the string pointer is later.
  if (kind == Kind::Heap && runtimeStarts)
    t.addLayout(t.implies(exists, t.lnot(t.select(runtimeStarts, b))));
  if (kind != Kind::Code)
    for (Term a : codeAddresses)
      t.addConstraint(t.implies(exists,
          t.land(t.lnot(t.eq(a, b)), t.lnot(t.ult(t.sub(a, b), size)))));
  // Ordered with a gap, aligned, not wrapping: objects never overlap, and a
  // one-past-the-end address belongs to its own object only. A constant-size
  // object allocated on every path that fits within a quarter of the address
  // space alongside earlier objects may have its layout deferred until its
  // base is observed. Every other object binds layout only where exists
  // holds: a conditional object placed on every path would take space on
  // paths without it, and another path whose own objects fill the rest of
  // the address space (malloc takes sizes up to PTRDIFF_MAX) would vanish.
  // Conditional objects still count towards reserved. It bounds the space
  // needed by a packed placement, even if every allocation exists.
  bool unconditional = t.isTrue(exists);
  // An object no layout can hold would make the paths it exists on
  // infeasible and hide their failures: refuse it, and refuse a static or
  // stack object that, with those allocated before, cannot all fit (counted
  // whether or not they share a path). The room, the space between the
  // first and last pages less a gap and alignment per object, is below what
  // a layout can hold, so a refusal may be spurious but a vacuous path is
  // not. Heap objects count alone: a freed block's space may be reused, and
  // one that may not exist is the allocator returning null.
  if (const APInt *sz = t.constant(size);
      sz && !t.isFalse(exists) && kind != Kind::Code && (kind != Kind::Heap || unconditional)) {
    using U = unsigned __int128;
    U room = (U(1) << (ptrBits - lowerHalf)) - 2 * FirstPage;
    U need = sz->getActiveBits() <= 64 ? U(sz->getZExtValue()) + 2 + std::max<uint64_t>(align, 1)
                                       : room + 1;
    bool counted = kind != Kind::Heap;
    if ((counted ? U(certainBytes) : U(0)) + need > room)
      throw Unsupported("objects too large for the address space");
    if (counted)
      certainBytes += static_cast<uint64_t>(need);
  }
  bool defer = false;
  if (!t.isFalse(exists)) {
    using U = unsigned __int128;
    U limit = U(1) << (ptrBits - lowerHalf - 2);
    if (const APInt *sz = t.constant(size); sz && sz->getActiveBits() <= 64) {
      U need = U(sz->getZExtValue()) + std::max<uint64_t>(align, 1);
      if (endBounded && U(reserved) + need <= limit) {
        reserved += static_cast<uint64_t>(need);
        defer = unconditional;
      } else {
        endBounded = false;
      }
    } else {
      endBounded = false;
    }
  }
  if (!endBounded || (align && !isPowerOf2_64(align)))
    t.publishLayout();
  if (kind == Kind::Heap)
    firstHeap = std::min<size_t>(firstHeap, id);
  Term obj = t.bv(id, ObjBits);
  // An allocator may split a freed block, join it with its neighbours or
  // round requests up, so neither its start nor its size bounds what can
  // follow. Once this path has freed a block, a new one may go anywhere that
  // misses the live objects, which place checks pair by pair.
  bool reuse = reuseFreed && kind == Kind::Heap && !t.isFalse(exists) && !scheduledReuse;
  if (reuse && !freed)
    throw Unsupported("address-reusing allocation without a lifetime state");
  // A returned frame can be replaced at a different offset and size, not
  // only at an earlier object's start. Choose any aligned nonwrapping stack
  // extent disjoint from non-stack storage and live stack objects; place
  // checks every laid-out pair.
  bool stackReuse = reuseStack && !freshStack && kind == Kind::Stack && freed && !t.isFalse(exists);
  Term reused = scheduledReuse ? scheduledReuse : t.boolean(stackReuse);
  // Preserve solver order for fresh allocations that succeed whenever
  // reached. An independent allocation choice couples the placement chain
  // to path feasibility, so defer those rows as well as potential reuses.
  bool freshChain = reuse && guaranteed && reusedObjects.empty() && t.isFalse(freed->heapFreed);
  if (freshChain) t.flushLayoutRows();
  if (scheduledReuse || reuse) {
    // The threaded walker supplies its own placement constraints.
    if (scheduledReuse) t.publishLayout();
    defer = false;
  }
  if (reuse)
    reused = freed->heapFreed;
  if (!t.isFalse(reused))
    reusedObjects.push_back(id);
  if (defer && (!allBaseRows || !exposed)) {
    // ensureLayout records this object's place in the chain when its
    // address is first constructed. Terms can still withhold the chain if
    // the finished query and its model reads are independent of every base.
    objects.push_back({b, size, exists, align, exposed, false, kind});
    if (exposed)
      exposedObjects.push_back(id);
    objects.back().observed = std::exchange(observing, false);
    anyObserved |= objects.back().observed;
    if (!t.isFalse(reused)) objects.back().reused = reused;
    if (kind == Kind::Stack && freed) {
      objects.back().allocationDead = freed->dead;
      objects.back().allocationDeadThrough = freed->deadThrough;
    }
    if (allSizeRows)
      pinSize(id);
    return ptr(obj, t.bv(0, ptrBits));
  }
  objects.push_back({b, size, exists, align, exposed, true, kind});
  if (exposed)
    exposedObjects.push_back(id);
  objects.back().observed = std::exchange(observing, false);
  anyObserved |= objects.back().observed;
  if (!t.isFalse(reused)) objects.back().reused = reused;
  if (kind == Kind::Stack && freed) {
    objects.back().allocationDead = freed->dead;
    objects.back().allocationDeadThrough = freed->deadThrough;
  }
  place(objects.back(), past, scheduledReuse ? nullptr : freed);
  if (freshChain) t.flushLayoutRows();
  if (allBaseRows)
    pinBase(id);
  if (allSizeRows)
    pinSize(id);
  return ptr(obj, t.bv(0, ptrBits));
}

Memory::LayoutMark Memory::markLayout() const {
  auto log = layoutJournal.lock();
  if (!log)
    layoutJournal = log = std::make_shared<LayoutJournal>();
  return {end, lowEnd, firstHigh, emptyHigh, bases, sizes,
          *freeOrder, orderInitialized, flexibleOrder, reserveLastPage,
          allBaseRows, allSizeRows, log, objects.size(),
          log->bases.size(), log->sizes.size(), log->placed.size()};
}

void Memory::rollbackLayout(LayoutMark mark) {
  addressScans.clear();
  assert(objects.size() == mark.objects);
  end = mark.end;
  lowEnd = mark.lowEnd;
  firstHigh = mark.firstHigh;
  emptyHigh = mark.emptyHigh;
  freeOrder = std::make_shared<FreeOrderState>(std::move(mark.freeOrder));
  orderInitialized = mark.orderInitialized;
  flexibleOrder = mark.flexibleOrder;
  reserveLastPage = mark.reserveLastPage;
  if (freeOrder->chainOrder && !freeOrder->emitted) {
    auto st = freeOrder;
    unsigned bits = ptrBits;
    t.setChainOrder(
        freeOrder->chainOrder,
        [&t = this->t, bits, st] { emitFreeOrder(t, bits, *st); },
        [bits, st] { return preferChain(*st, bits); });
  } else {
    t.setChainOrder({}, {});
  }
  bases = mark.bases;
  sizes = mark.sizes;
  // rollbackObjects already dropped new allocations. Rows and placements
  // published for older objects need to be undone as well.
  auto undo = [](auto &changes, size_t count, auto remove) {
    assert(changes.size() >= count);
    while (changes.size() > count) {
      remove(changes.back());
      changes.pop_back();
    }
  };
  undo(mark.journal->bases, mark.baseCount, [&](uint64_t id) { baseRows.erase(id); });
  undo(mark.journal->sizes, mark.sizeCount, [&](uint64_t id) { sizeRows.erase(id); });
  undo(mark.journal->placed, mark.placedCount, [&](uint64_t id) {
    if (id < objects.size())
      objects[id].laidOut = false;
  });
  allBaseRows = mark.allBaseRows;
  allSizeRows = mark.allSizeRows;
  nullEq.clear();
  garbageOf.clear();
}

void Memory::rollbackObjects(const ObjectMark &mark) {
  surelyDeadSets.clear(); // Rolled-back ids may acquire different existence guards.
  rootAddressReads.clear();
  addressScans.clear();
  decodedAddresses.clear();
  mixedAddresses.clear();
  tableByteCache.clear(); // Release byte maps retained by discarded table roots.
  addressTables.clear(); // base identities removed by rollback must be reclassified
  // Every map keyed by object id must be reset here: a later allocation
  // reuses the ids rolled back, and would otherwise find the old object's
  // entries. Add any new per-object map to this loop.
  for (size_t id = mark.objects; id < objects.size(); ++id) {
    baseToObj.erase(objects[id].base.id());
    baseRows.erase(id);
    sizeRows.erase(id);
    owned.erase(id);
    unresolvedWrites.erase(id);
    shifts.erase(id);
    fieldStorage.erase(id);
    fieldOwners.erase(id);
  }
  if (firstHeap >= mark.objects)
    firstHeap = SIZE_MAX;
  while (!history.empty() && history.back() >= mark.objects)
    history.pop_back();
  objects.resize(mark.objects);
  while (!reusedObjects.empty() && reusedObjects.back() >= mark.objects)
    reusedObjects.pop_back();
  while (!exposedObjects.empty() && exposedObjects.back() >= mark.objects)
    exposedObjects.pop_back();
  codeAddresses.resize(mark.codeAddresses);
  reserved = mark.reserved;
  endBounded = mark.endBounded;
  certainBytes = mark.certainBytes;
}

void Memory::allocateGlobals(const Module &m,
                             const std::function<bool(const GlobalValue *)> &exposed,
                             const std::function<bool(const GlobalValue *)> &observed) {
  for (const GlobalVariable &g : m.globals()) {
    uint64_t size = dl.getTypeAllocSize(g.getValueType());
    observing = observed && observed(&g);
    globals[&g] = allocate(t.bv(size, ptrBits), g.getPointerAlignment(dl).value(),
                           t.boolean(true), exposed(&g), Kind::Static);
    objects.back().scalar = !g.getValueType()->isArrayTy();
    bool model = g.getMetadata("vereda.linked.model") != nullptr;
    // Use the source type when available and the IR storage type otherwise.
    // Model storage keeps every stored pointer. Rescanning its typed slots
    // on each leak check made open_memstream take 39 s instead of 0.8 s.
    if (!model) {
      llvm::SmallVector<llvm::DIGlobalVariableExpression *, 1> vars;
      g.getDebugInfo(vars);
      setRootType(globals[&g], g.getValueType(),
                  vars.empty() ? nullptr : vars.front()->getVariable()->getType());
    }
    objects.back().unchecked = (size == 0 && g.isDeclaration()) ||
                               (model && !g.hasGlobalUnnamedAddr());
    if (g.isConstant())
      objects.back().constant = &g;
  }
  // A function whose address is taken is an object of one byte, so that a
  // pointer to it is an ordinary pointer: stored, compared and called.
  for (const Function &f : m)
    if (f.hasAddressTaken(nullptr, false, true, false, false, /*IgnoreCastedDirectCall=*/true)) {
      observing = observed && observed(&f);
      globals[&f] = allocate(t.bv(1, ptrBits), f.getAlign().valueOrOne().value(),
                             t.boolean(true), exposed(&f), Kind::Code);
      objects.back().constant = &f;
    }
}

std::optional<APInt> Memory::knownGlobal(
    const CellMap &known, const GlobalVariable &g,
    function_ref<const APInt *(Term)> value) const {
  auto *type = dyn_cast<IntegerType>(g.getValueType());
  if (!type || type->getBitWidth() > 64 || g.isConstant())
    return std::nullopt;
  Term p = globalIfAny(&g);
  if (!p)
    return std::nullopt;
  auto start = key(p);
  if (!start)
    return std::nullopt;
  unsigned w = type->getBitWidth();
  SmallVector<Term, 8> bytes;
  for (unsigned i = 0; i < w; i += 8) {
    const auto *cell = known.find({start->first, start->second + i / 8});
    if (!cell || !cell->data || !cell->data.isBV() || cell->data.width() != 8)
      return std::nullopt;
    bytes.push_back(cell->data);
  }
  // Memory accepts little-endian targets only. Discard any high
  // padding bits just as an integer load would.
  uint64_t bits = 0;
  for (unsigned i = 0; i < bytes.size(); ++i) {
    const APInt *byte = value(bytes[i]);
    if (!byte || byte->getBitWidth() != 8)
      return std::nullopt;
    bits |= byte->getZExtValue() << (8 * i);
  }
  return APInt(64, bits).zextOrTrunc(w);
}

Term Memory::global(const GlobalValue *g) const {
  auto it = globals.find(g);
  if (it == globals.end())
    throw Unsupported("address of " + g->getName().str());
  return it->second;
}

Term Memory::globalIfAny(const GlobalValue *g) const {
  auto it = globals.find(g);
  return it == globals.end() ? Term() : it->second;
}

Term Memory::integerAddress(Term p) {
  if (auto it = mixedAddresses.find(p.id()); it != mixedAddresses.end()) {
    // Preserve the base publication and layout effects of address().
    base(object(p));
    return it->second.second;
  }
  return address(p);
}

Term Memory::settlePointerAddress(Term p) {
  auto it = pointerAddresses.find(p.id());
  if (it == pointerAddresses.end())
    return {};
  Term address = it->second.address;
  if (!address)
    pointerAddresses.erase(it);
  return address;
}

Term Memory::address(Term p) {
  if (auto it = pointerAddresses.find(p.id()); it != pointerAddresses.end()) {
    auto &named = it->second;
    if (!named.address) {
      named.address = t.symbol(named.name, s.mkBVSort(ptrBits));
      addressedPointers[named.address.id()] = p;
    }
    return named.address;
  }
  if (auto it = decodedAddresses.find(p.id()); it != decodedAddresses.end()) {
    // Keep row publication and lazy-layout effects of observing this base.
    base(object(p));
    return it->second.second;
  }
  return t.add(base(object(p)), offset(p));
}

// Use path bounds only for the current access. Array miss predicates
// outlive this path and must query Terms without these facts.
std::optional<encode::Terms::Range> Memory::pathRange(Term x, bool reuse) {
  auto bounds = known ? encode::Terms::Known(known) : encode::Terms::Known{};
  return reuse ? t.rangeReuse(x, bounds) : t.range(x, bounds);
}

bool Memory::offsetsPreserveOrder(Term p, Term q) {
  Term owner = object(p);
  const APInt *id = t.constant(owner);
  if (!id || id->isZero() || id->uge(objects.size()) || object(q) != owner ||
      decodedAddresses.count(p.id()) || decodedAddresses.count(q.id()))
    return false;
  // Layout forbids wrap through one past the end, but only when the
  // object exists. Outside that interval addition can reverse the order.
  const Object &o = objects[id->getZExtValue()];
  if (!t.isTrue(o.exists) && !(context && t.entails(context, o.exists)))
    return false;
  auto size = pathRange(o.size);
  auto within = [&](Term x) {
    auto off = pathRange(offset(x));
    return off && off->hi <= size->lo;
  };
  if (!size || !within(p) || !within(q))
    return false;
  ensureLayout(id->getZExtValue());
  return true;
}

Term Memory::alignedMemo(Term p, uint64_t align, DenseMap<const void *, Term> &memo) {
  auto leaf = [&](Term at) {
    const APInt *id = t.constant(object(at));
    bool own = id && !id->isZero() && id->ult(objects.size()) &&
               objects[id->getZExtValue()].align >= align;
    return alignedAddress(t, own ? offset(at) : address(at), align);
  };
  Term c, x, y;
  if (!t.choice(p, c, x, y))
    return leaf(p);
  return mapChoiceDAG(t, p, memo, leaf);
}

Term Memory::aligned(Term p, uint64_t align) {
  DenseMap<const void *, Term> memo;
  return alignedMemo(p, align, memo);
}

Term Memory::isNullMemo(Term root, DenseMap<const void *, Term> &memo) {
  auto known = [&](Term p) { return nullEq.lookup(p.id()).second; };
  auto join = [&](Term c, Term x, Term y) {
    Term lx = memo.lookup(x.id()), ly = memo.lookup(y.id());
    if (!lx && !ly)
      return Term();
    return t.ite(c, lx ? lx : t.eq(x, null()), ly ? ly : t.eq(y, null()));
  };
  return mapChoiceDAG(t, root, memo, [](Term) { return Term(); }, nullptr, known, join);
}

Term Memory::isNull(Term p) {
  DenseMap<const void *, Term> memo;
  return isNull(p, memo);
}

Term Memory::isNull(Term p, DenseMap<const void *, Term> &memo) {
  if (!nullEq.empty()) {
    if (auto it = nullEq.find(p.id()); it != nullEq.end())
      return it->second.second;
    Term c, x, y;
    if (t.choice(p, c, x, y)) {
      if (Term r = isNullMemo(p, memo))
        return r;
    }
  }
  return t.eq(p, null());
}

bool Memory::separatedBy(Term distance, Term bytes) {
  const APInt *n = t.constant(bytes);
  if (!n || n->getBitWidth() != ptrBits)
    return false;
  // place() reserves disjoint, nonwrapping ranges for fresh objects.
  // Thus even modular a - b cannot be smaller than b's size. A wrapped
  // difference includes the whole suffix from b to the address limit.
  auto apart = [&](Term d) {
    Term a, b;
    if (!t.isSub(d, a, b))
      return false;
    auto i = baseToObj.find(a.id()), j = baseToObj.find(b.id());
    if (i == baseToObj.end() || j == baseToObj.end() || i == j)
      return false;
    for (auto id : {i->second, j->second}) {
      const Object &o = objects[id];
      const APInt *size = t.constant(o.size);
      if (!o.laidOut || o.reused || !size || size->ult(*n) ||
          (!t.isTrue(o.exists) && side(o.exists, /*useFacts=*/true) != 1))
        return false;
    }
    return true;
  };
  // An absolute difference selects between two directed differences.
  Term c, x, y;
  return t.choice(distance, c, x, y) ? apart(x) && apart(y) : apart(distance);
}

Term Memory::equal(Term p, Term q) {
  if (p == q)
    return t.boolean(true);
  // Null is equal by both measures: no allocated object holds address 0, and
  // an outside pointer in object 0 has nonzero offset (address != 0). One of
  // bytes nothing wrote is compared by address too.
  Term z = null();
  if (p == z)
    return isNull(q);
  if (q == z)
    return isNull(p);
  auto out = [&](Term x) {
    Term o = object(x), r = t.boolean(false);
    // Keep choices of ordinary objects off the numeric address path.
    // An unresolved provenance still needs the exact comparison.
    if (mayBe(o, 0))
      r = t.land(t.eq(o, t.bv(0, ObjBits)), t.lnot(t.eq(offset(x), t.bv(0, ptrBits))));
    if (trackGarbage && mayBe(o, GarbageProvenance))
      r = t.lor(r, t.eq(o, t.bv(GarbageProvenance, ObjBits)));
    return r;
  };
  Term outside = t.lor(out(p), out(q));
  // One past an observed object may be the base of another observed object
  // (C17 6.5.9p6): compare addresses there, keeping both provenances.
  // Every other object keeps a gap, so no other boundary is shared.
  // A provenance tag (an integer's, garbage, ...) names no object.
  auto observed = [&](uint64_t id) { return id < objects.size() && objects[id].observed; };
  auto observedAt = [&](Term x) {
    if (!anyObserved)
      return false;
    if (const APInt *id = t.constant(object(x)))
      return observed(id->getZExtValue());
    return any_of(candidates(x), observed);
  };
  if (observedAt(p) && observedAt(q) && object(p) != object(q)) {
    auto boundary = [&](Term x, Term y) {
      Term atBase = t.eq(offset(y), t.bv(0, ptrBits));
      return t.isFalse(atBase) ? atBase : t.land(atBase, t.eq(offset(x), size(object(x))));
    };
    outside = t.lor(outside, t.lor(boundary(p, q), boundary(q, p)));
  }
  if (t.isFalse(outside))
    return t.eq(p, q);
  return t.lor(t.land(outside, t.eq(address(p), address(q))),
               t.land(t.lnot(outside), t.eq(p, q)));
}

std::optional<uint64_t> Memory::directBase(Term a, unsigned depth) const {
  if (auto it = baseToObj.find(a.id()); it != baseToObj.end())
    return objects[it->second].exposed ? std::optional<uint64_t>(it->second) : std::nullopt;
  if (depth >= 4)
    return std::nullopt;
  Term x, y;
  if (t.isAdd(a, x, y)) {
    if (auto id = directBase(x, depth + 1))
      return id;
    return directBase(y, depth + 1);
  }
  if (t.isSub(a, x, y))
    return directBase(x, depth + 1);
  return std::nullopt;
}

bool Memory::hasFoldableAddress(Term a, unsigned &budget,
                                llvm::DenseSet<const void *> &seen) const {
  if (const APInt *v = t.constant(a); v && v->isZero())
    return true;
  if (directBase(a))
    return true;
  if (!budget || !seen.insert(a.id()).second)
    return false;
  --budget;
  Term c, x, y;
  if (t.choice(a, c, x, y))
    return hasFoldableAddress(x, budget, seen) || hasFoldableAddress(y, budget, seen);
  if (t.isAdd(a, x, y))
    return hasFoldableAddress(x, budget, seen) || hasFoldableAddress(y, budget, seen);
  return false;
}

bool Memory::addressEntails(const Term &condition) {
  bool answer = context && t.entails(context, condition);
  if (recordingAddress)
    recordingAddress->entails.push_back({condition, answer});
  return answer;
}

int Memory::addressSide(const Term &condition) {
  int answer = side(condition);
  if (recordingAddress)
    recordingAddress->decisions.push_back({condition, answer});
  return answer;
}

Term Memory::outsideAddress(Term a) {
  // A constraint on the fresh address, not ite(a < FirstPage, 0, a): the
  // choice made the driver formulas twice as slow to solve.
  t.addConstraint(t.lor(t.eq(a, t.bv(0, ptrBits)), t.uge(a, t.bv(FirstPage, ptrBits))));
  Term r = convertAddress(a);
  if (trackGarbage && !t.constant(r))
    firstPageOf.try_emplace(r.id(), r, t.boolean(false));
  return r;
}

Term Memory::fromCodeAddress(Term a) {
  if (llvm::is_contained(codeAddresses, a))
    return fromAddress(a);
  for (uint64_t id = 1; id < objects.size(); ++id) {
    if (objects[id].kind == Kind::Code)
      continue;
    Term b = base(t.bv(id, ObjBits));
    const Object &o = objects[id];
    t.addConstraint(t.implies(o.exists,
        t.land(t.lnot(t.eq(a, b)), t.lnot(t.ult(t.sub(a, b), o.size)))));
  }
  codeAddresses.push_back(a);
  return fromAddress(a);
}

const Memory::AddressTable &Memory::addressTable(Term array) {
  auto [it, inserted] = addressTables.try_emplace(array.id());
  if (!inserted)
    return *it->second;
  auto table = std::make_unique<AddressTable>();
  table->array = array; // keep the identity alive, including an empty store chain
  // A read of a table with no direct bases always uses the generic search.
  // Reuse that fact for a later store onto the same array. Retain just its
  // identity until a version needs the full list for distribution.
  Term below, at, value;
  while (t.stored(array, below, at, value)) {
    if (directBase(value)) {
      table->foldable = true;
      break;
    }
    array = below;
    if (auto cached = addressTables.find(array.id()); cached != addressTables.end()) {
      table->foldable = cached->second->foldable;
      break;
    }
  }
  if (!table->foldable) {
    it->second = std::move(table);
    return *it->second;
  }
  array = table->array;
  SmallVector<uint64_t, 16> indices;
  bool constantIndices = true;
  while (t.stored(array, below, at, value)) {
    table->entries.push_back({at, value});
    bool isBase = bool(directBase(value));
    const APInt *literal = t.constant(value);
    table->allBases &= isBase || (literal && literal->isZero());
    if (isBase)
      table->direct.push_back({at, value});
    if (const APInt *k = t.constant(at); k && k->getActiveBits() <= 64)
      indices.push_back(k->getZExtValue());
    else
      constantIndices = false;
    array = below;
  }
  table->below = array;
  if (constantIndices && !indices.empty()) {
    llvm::sort(indices);
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    table->distinct = indices.size() == table->entries.size();
    if (table->distinct && table->allBases)
      for (const auto &entry : table->entries)
        if (entry.second != table->entries.back().second)
          table->choices.push_back(entry);
    // Sorting makes subtraction safe; this span has no holes exactly when
    // it has one fewer steps than distinct stored indices.
    if (indices.back() - indices.front() == indices.size() - 1)
      table->interval = {indices.front(), indices.back()};
  }
  it->second = std::move(table);
  return *it->second;
}

Term Memory::fromAddress(Term a) {
  Term r = convertAddress(a);
  if (trackGarbage) {
    // Decoding searches the exposed objects that exist. Its object-zero arm
    // is an address the program supplied without an object, independently of
    // whether the integer was a literal, arithmetic, a choice, or copied bytes.
    Term none = t.land(t.eq(object(r), t.bv(0, ObjBits)),
                       t.lnot(t.eq(a, t.bv(0, ptrBits))));
    hasNoObjectAddresses |= !t.isFalse(none);
    if (!t.constant(r)) {
      firstPageOf.try_emplace(r.id(), r, none);
      noObjectOf.try_emplace(r.id(), r, none);
    }
  }
  return r;
}

Term Memory::fromProgramAddress(Term a) {
  // Addressing a pointer with a symbolic object may have read its base
  // from the layout table. Recover that object only if every possible
  // row identifies a live, exposed allocation containing the result.
  Term r;
  if (bases && !deferAddress && !addressExists && !hasHistory()) {
    auto recover = [&](Term b, Term off) -> Term {
      Term table, obj;
      if (!t.selected(b, table, obj) || table != bases)
        return {};
      bool unknown;
      auto ids = candidates(obj, true, &unknown);
      if (unknown || ids.empty() || ids.front() == 0 || ids.back() >= objects.size())
        return {};
      for (uint64_t id : ids) {
        const Object &o = objects[id];
        if (!o.exposed || !baseRows.contains(id) || o.possiblyFreed || o.reused)
          return {};
        // Keep one-past addresses in the general search. Another observed
        // object may start there. Check the actual pointer-width offset,
        // including any wrapping in the integer arithmetic.
        Term inside = t.land(o.exists, t.ult(off, o.size));
        if (!t.isTrue(inside) && !(known && t.decide(inside, known) == 1) &&
            !addressEntails(inside))
          return {};
      }
      return ptr(obj, off);
    };
    Term x, y;
    if (t.isAdd(a, x, y)) {
      r = recover(x, y);
      if (!r)
        r = recover(y, x);
    } else {
      r = recover(a, t.bv(0, ptrBits));
    }
  }
  bool recovered = bool(r);
  if (!r) {
    llvm::SaveAndRestore castScope(programCast, true);
    r = fromAddress(a);
  }
  if (Term o = object(r); recovered || fromInteger.count(o.id()))
    programConverted.try_emplace(o.id(), o);
  return r;
}

Term Memory::convertAddress(Term a) {
  if (deferAddress) return deferAddress(a);
  if (hasHistory()) {
    // An integer can encode a previous generation no longer represented
    // by a concrete layout row. Keep the normal decode as an alternative.
    unsigned budget = 32;
    DenseMap<const void *, Term> memo;
    Term p = fromAddress(a, budget, memo);
    // Address decoding selects the newest existing match, including
    // one-past. A concrete allocation after the cut therefore wins over
    // every older generation, even at a reused address. With captured stack
    // generations a decoded prefix object can also be an expired frame's
    // address. Include that uncertainty, but never reinterpret address zero.
    Term selected = object(p);
    Term outside = t.eq(selected, t.bv(0, ObjBits));
    Term maybeEarlier = t.land(t.ule(t.bv(exposeReusedStack ? 1 : firstHeap, ObjBits), selected),
                            t.ult(selected, t.bv(history.back(), ObjBits)));
    Term unknown = t.land(t.lnot(t.eq(a, t.bv(0, ptrBits))), t.lor(outside, maybeEarlier));
    if (t.isFalse(unknown))
      return p;
    Term concrete = p;
    for (uint64_t id : history) {
      Term take = t.symbol("history.address#" + std::to_string(fresh++), s.mkBoolSort());
      Term obj = t.bv(id, ObjBits);
      p = t.ite(take, ptr(obj, t.sub(a, base(obj))), p);
    }
    return t.ite(unknown, p, concrete);
  }
  if (!slotAddresses || addressExists) {
    unsigned budget = 32;
    llvm::DenseMap<const void *, Term> memo;
    return fromAddress(a, budget, memo);
  }
  auto rememberSelectors = [&](const AddressRead &read) {
    if (slotHeapSelectors)
      for (const auto &[selector, heaps] : read.heapSelectors)
        (*slotHeapSelectors)[selector.id()] = heaps;
  };
  if (Term cached = slotAddresses->lookup(a.id())) {
    if (auto found = rootAddressReads.find(a.id()); found != rootAddressReads.end())
      rememberSelectors(found->second);
    return cached;
  }
  AddressRead &read = rootAddressReads[a.id()];
  bool valid = read.result && read.hasKnown == bool(known);
  if (valid)
    for (const auto &[term, answer] : read.bounds)
      if (known(term) != answer) {
        valid = false;
        break;
      }
  if (valid)
    for (const auto &[condition, answer] : read.decisions)
      if (side(condition) != answer) {
        valid = false;
        break;
      }
  if (valid)
    for (const auto &[condition, answer] : read.entails)
      if (bool(context && t.entails(context, condition)) != answer) {
        valid = false;
        break;
      }
  if (!valid) {
    read = {};
    read.hasKnown = bool(known);
    auto originalKnown = known;
    llvm::DenseSet<const void *> asked;
    auto recordKnown = [&](const Term &term) {
      auto answer = originalKnown(term);
      if (asked.insert(term.id()).second)
        read.bounds.push_back({term, answer});
      return answer;
    };
    llvm::SaveAndRestore factsScope(known, originalKnown ? decltype(known)(recordKnown)
                                                        : decltype(known){});
    llvm::SaveAndRestore decisionScope(recordingAddress, &read);
    unsigned budget = 32;
    llvm::DenseMap<const void *, Term> memo;
    read.result = fromAddress(a, budget, memo);
  }
  (*slotAddresses)[a.id()] = read.result;
  rememberSelectors(read);
  return read.result;
}

Term Memory::fromAddress(Term root, unsigned &budget,
                         llvm::DenseMap<const void *, Term> &memo, bool splitTables) {
  struct Frame {
    Term a, cond, left, right;
    bool ready;
    bool picked;
  };
  // A matched object wins over all earlier objects, even if it reused
  // their start. Until a possible free, its live count blocks every later
  // taker. Once freed, keep searching for the newest matching allocation.
  auto wins = [&](uint64_t id) { return !objects[id].possiblyFreed; };
  SmallVector<Frame, 16> work;
  work.push_back({root, {}, {}, {}, false, false});
  while (!work.empty()) {
    Frame f = work.pop_back_val();
    Term a = f.a;
    if (memo.contains(a.id()))
      continue;
    if (f.ready) {
      memo[a.id()] = f.picked ? memo.lookup(f.left.id())
                              : t.ite(f.cond, memo.lookup(f.left.id()), memo.lookup(f.right.id()));
      continue;
    }
    // Address 0 is null: objects start above 0, so no
    // allocated object can hold 0.
    if (const APInt *v = t.constant(a); v && v->isZero()) {
      memo[a.id()] = null();
      continue;
    }
    // Fast path: an address built directly from an exposed object's base often
    // folds to that object without scanning every exposed object.
    if (std::optional<uint64_t> id = directBase(a)) {
      ensureLayout(*id);
      const Object &o = objects[*id];
      Term x = t.sub(a, o.base);
      // Another observed object may start one past an observed one.
      Term within = o.observed ? t.lor(t.ult(x, o.size), t.eq(x, t.bv(0, ptrBits)))
                               : t.ule(x, o.size);
      if (known) {
        int d = t.decide(within, known);
        if (d >= 0)
          within = t.boolean(d);
      }
      Term exists = addressExists ? addressExists(*id, o.exists) : o.exists;
      Term inside = t.land(exists, within);
      if (wins(*id) && (t.isTrue(inside) || addressEntails(inside))) {
        memo[a.id()] = ptr(t.bv(*id, ObjBits), x);
        continue;
      }
    }
    // Distribute a table read over its stores before interpreting its integer
    // entries as addresses. Keep the original range search for the underlying
    // array unless constant stores cover every possible index of this read.
    Term array, index;
    if (splitTables && t.selected(a, array, index)) {
      const AddressTable &table = addressTable(array);
      if (table.foldable) {
        // At distinct constant indices, base entries can be peeled off while
        // every other entry keeps one range test of the original select.
        if (table.distinct && !table.allBases) {
          Term result = fromAddress(a, budget, memo, false);
          for (auto [at, value] : llvm::reverse(table.direct))
            result = t.ite(t.eq(index, at), fromAddress(value, budget, memo), result);
          memo[a.id()] = result;
          continue;
        }
        bool covered = false;
        if (table.interval) {
          auto [lo, hi] = *table.interval;
          Term within = t.land(t.ule(t.bv(lo, index.width()), index),
                               t.ule(index, t.bv(hi, index.width())));
          auto facts = [&](const Term &term) { return known ? known(term) : std::nullopt; };
          covered = t.isTrue(within) || t.decide(within, facts) == 1 || addressEntails(within);
        }
        // An unreachable default may reuse an entry, avoiding a spurious null
        // arm in later pointer checks. It is never selected by a covered read.
        Term result = fromAddress(covered ? table.entries.back().second : t.select(table.below, index),
                                  budget, memo);
        // Disjoint guards whose values equal the covered default add nothing.
        // Otherwise preserve every store, oldest first, so the newest wins.
        const auto &entries = covered && table.distinct ? table.choices : table.entries;
        for (auto [at, value] : llvm::reverse(entries))
          result = t.ite(t.eq(index, at), fromAddress(value, budget, memo), result);
        memo[a.id()] = result;
        continue;
      }
    }
    // Only split an ite address when at least one branch can fold (to null or a
    // known base); splitting purely symbolic branches would duplicate the
    // exposed-object scan for every leaf.
    {
      Term c, left, right;
      // A chain with a direct-base (or null) arm at each step needs only
      // linear work. Keep splitting it after the speculative budget runs out;
      // each leaf still has to pass the exact containment check above.
      auto direct = [&](Term arm) {
        const APInt *v = t.constant(arm);
        return (v && v->isZero()) || bool(directBase(arm));
      };
      if (t.sumChoice(a, c, left, right) &&
          (direct(left) || direct(right) || [&] {
            if (!budget)
              return false;
            unsigned probe = budget;
            llvm::DenseSet<const void *> seen;
            return hasFoldableAddress(a, probe, seen);
          }())) {
        if (int pick = addressSide(c); pick >= 0) {
          Term chosen = pick ? left : right;
          work.push_back({a, {}, chosen, {}, true, true});
          if (!memo.contains(chosen.id()))
            work.push_back({chosen, {}, {}, {}, false, false});
          continue;
        }
        if (budget)
          --budget;
        work.push_back({a, c, left, right, true, false});
        if (!memo.contains(right.id()))
          work.push_back({right, {}, {}, {}, false, false});
        if (!memo.contains(left.id()))
          work.push_back({left, {}, {}, {}, false, false});
        continue;
      }
    }
    // Deferred conversions have their own event clock. A slot read
    // records its own dependencies and heap selectors.
    bool reusable = !addressExists && !recordingAddress;
    bool prune = reusable && programCast && !t.constant(a);
    AddressScan scan;
    if (reusable) {
      auto found = addressScans.find(a.id());
      if (found != addressScans.end()) {
        const AddressScan &old = found->second;
        // A program cast must recheck which allocations to omit. A
        // general load may reuse a cast only if it omitted nothing.
        if ((!prune || old.program) && llvm::all_of(old.guards, [&](auto guard) {
              auto [id, omitted] = guard;
              return omitted == (prune && side(objects[id].exists, /*useFacts=*/true) == 0);
            })) {
          memo[a.id()] = old.result;
          continue;
        }
      }
    }
    // Test each exposed object created so far. Keep the object selector
    // separate from the offset, so object() remains a choice of constants.
    Term obj = t.bv(0, ObjBits), selectedBase = t.bv(0, ptrBits); // outside the program
    Term heaps = obj, observedBase = t.boolean(false);
    // Expand the starting-base lookup at this address directly. A store
    // array introduces unnecessary array reasoning for the same finite choice.
    Term baseOwner = obj;
    // A run of one-byte objects needs only one update to selectedBase.
    // On a one-past match the base is always a - 1, even modulo ptrBits.
    Term pastByte = t.boolean(false);
    auto flushPast = [&] {
      if (!t.isFalse(pastByte)) {
        selectedBase = t.ite(pastByte, t.sub(a, t.bv(1, ptrBits)), selectedBase);
        pastByte = t.boolean(false);
      }
    };
    size_t observedCount = 0;
    bool matched = false;
    if (known)
      t.beginDecideBatch();
    Term tmpA, tmpB, tmpC;
    bool mayCancelBase = t.constant(a) || t.isAdd(a, tmpA, tmpB) || t.isSub(a, tmpA, tmpB) ||
                         t.choice(a, tmpC, tmpA, tmpB);
    // Only a heap object can start below the first page (see place()), and an
    // object that exists does not wrap, so no other one holds such an address:
    // a small integer kept in a pointer, say a thread's result.
    bool low = t.isTrue(t.ult(a, t.bv(FirstPage, ptrBits)));
    for (uint64_t id : ArrayRef(exposedObjects).drop_front()) {
      if (low && objects[id].kind != Kind::Heap)
        continue;
      if (objects[id].observed && !t.isFalse(objects[id].exists))
        ++observedCount;
      ensureLayout(id);
      const Object &o = objects[id];
      if (prune && !t.isTrue(o.exists)) {
        bool omitted = side(o.exists, /*useFacts=*/true) == 0;
        if (reusable)
          scan.guards.emplace_back(id, omitted);
        if (omitted)
          continue;
      }
      const APInt *size = t.constant(o.size);
      // Once the final baseOwner lookup is guaranteed, it already handles
      // every exact start of a winning observed object. A one-byte static
      // object (including a function) has only its one-past address left
      // to test. Keep the usual order in obj at shared boundaries.
      bool preferred = anyObserved && !addressExists && o.observed && wins(id);
      if (preferred)
        baseOwner = t.ite(t.land(o.exists, t.eq(a, o.base)), t.bv(id, ObjBits), baseOwner);
      if (preferred && observedCount >= 2 && size && size->isOne() &&
          (o.kind == Kind::Code || o.kind == Kind::Static)) {
        Term key = t.bv(id, ObjBits);
        Term past = t.land(o.exists, t.eq(a, t.add(o.base, o.size)));
        obj = t.ite(past, key, obj);
        pastByte = t.lor(pastByte, past);
        continue;
      }
      bool smallAligned = size && o.align > 1 && llvm::isPowerOf2_64(o.align) &&
                          size->ult(o.align) && llvm::Log2_64(o.align) < ptrBits;
      bool freshEndpoints = !reuseFreed || o.kind != Kind::Heap;
      Term x, within, matchedWithin;
      if (!mayCancelBase && a != o.base && (smallAligned || freshEndpoints)) {
        // Avoid allocating throwaway (a - o.base) and ule(a - o.base, o.size)
        // terms when a cannot cancel o.base and the containment test will be
        // replaced by aligned-block or fresh-endpoint comparisons anyway.
        if (smallAligned) {
          unsigned low = llvm::Log2_64(o.align);
          within = t.land(t.eq(t.extract(a, ptrBits - 1, low), t.extract(o.base, ptrBits - 1, low)),
                          t.ule(t.extract(a, low - 1, 0), t.bv(size->getZExtValue(), low)));
        } else {
          within = t.land(t.ule(o.base, a), t.ule(a, t.add(o.base, o.size)));
        }
        if (known && !t.isTrue(within) && !t.isFalse(within)) {
          int d = t.decideReuse(within, known);
          if (d >= 0) {
            reusable = false;
            within = t.boolean(d);
          }
        }
        matchedWithin = within;
      } else {
        // One past the end still belongs to the object: the gap keeps it unique,
        // but for objects sharing a start, where the latest one wins.
        // Only an object the path allocated holds an address: elsewhere its base
        // is free, and address 0 could land in it as a non-null pointer. Where
        // it exists its end does not wrap, so a is in it iff a - base <= size,
        // which folds for a base plus a bounded offset; where that is true
        // no other object holds a.
        x = t.sub(a, o.base);
        within = t.ule(x, o.size);
        if (known) {
          int d = t.decideReuse(within, known);
          if (d >= 0) {
            reusable = false;
            within = t.boolean(d);
          }
        }
        // Preserve the original shortcut's condition and lazy layout order.
        matchedWithin = within;
        // Fresh layouts guarantee a nonwrapping end whenever the object
        // exists. Compare their shared endpoints instead of subtracting at
        // every address/object pair. Reused heaps have a disjunctive layout;
        // leave their modular containment test intact.
        if (freshEndpoints && !t.isTrue(within) && !t.isFalse(within))
          within = t.land(t.ule(o.base, a), t.ule(a, t.add(o.base, o.size)));
        // An object smaller than its alignment stays in one block, including one past.
        // Compare that block and its low bits instead of range-testing a full subtraction.
        if (smallAligned && !t.isTrue(matchedWithin) && !t.isFalse(matchedWithin)) {
          unsigned low = llvm::Log2_64(o.align);
          within = t.land(t.eq(t.extract(a, ptrBits - 1, low), t.extract(o.base, ptrBits - 1, low)),
                          t.ule(t.extract(a, low - 1, 0), t.bv(size->getZExtValue(), low)));
          matchedWithin = within;
        }
      }
      Term exists = addressExists ? addressExists(id, o.exists) : o.exists;
      Term inside = t.land(exists, within);
      Term matchedInside = t.land(exists, matchedWithin);
      // One past an observed object, where another observed object may
      // start. The integer carries no provenance (PNVI-ae-udi), so that
      // object wins whatever the IDs or the order deferred layout placed
      // them in; a possibly freed start does not, as the later object may
      // be the live one.
      if (wins(id) && (t.isTrue(matchedInside) || addressEntails(matchedInside))) {
        Term ok = matchedInside;
        if (o.observed) {
          Term onePast = t.land(t.eq(a, t.add(o.base, o.size)),
                                t.lnot(t.eq(o.size, t.bv(0, ptrBits))));
          ok = t.land(matchedInside, t.lnot(onePast));
        }
        if (t.isTrue(ok) || addressEntails(ok)) {
          memo[a.id()] = ptr(t.bv(id, ObjBits), x ? x : t.sub(a, o.base));
          matched = true;
          break;
        }
      }
      Term choose = inside;
      if (addressExists && anyObserved) {
        Term onePast = o.observed
            ? t.land(t.eq(a, t.add(o.base, o.size)), t.lnot(t.eq(o.size, t.bv(0, ptrBits))))
            : t.boolean(false);
        choose = t.land(inside, t.lnot(t.land(onePast, observedBase)));
        if (o.observed && wins(id))
          observedBase = t.lor(observedBase, t.land(inside, t.eq(a, o.base)));
      }
      // Memtrack reachability: one past a heap block still refers to it.
      if (recordingAddress && o.kind == Kind::Heap)
        heaps = t.ite(inside, t.bv(id, ObjBits), heaps);
      obj = t.ite(choose, t.bv(id, ObjBits), obj);
      flushPast();
      selectedBase = t.ite(choose, o.base, selectedBase);
    }
    if (matched)
      continue;
    flushPast();
    if (anyObserved && !addressExists && observedCount >= 2) {
      // PNVI-ae-udi: if a winning observed object starts at a, it beats any
      // earlier or later observed object whose one-past address also equals a.
      Term hasBase = t.lnot(t.eq(baseOwner, t.bv(0, ObjBits)));
      if (!t.isFalse(hasBase)) {
        obj = t.ite(hasBase, baseOwner, obj);
        selectedBase = t.ite(hasBase, a, selectedBase);
      }
    }
    // Subtraction distributes over the same choices. Select a base first,
    // then subtract once, rather than selecting one subtraction per object.
    Term r = ptr(obj, t.sub(a, selectedBase));
    if (Term o = object(r); !t.constant(o)) {
      if (fromInteger.try_emplace(o.id(), o).second) {
        arrayCandidates[false].clear();
        pointerCandidates[false].clear();
      }
      // Heap and non-heap layouts are disjoint. For heap targets, this
      // smaller selector therefore gives the same object, retaining heap
      // order so allocations reusing an address still select the latest.
      if (recordingAddress)
        recordingAddress->heapSelectors.push_back({o, heaps});
    }
    // Every selected object has offset a - base(object); the outside arm
    // has base zero and offset a. Re-encoding this complete decode therefore
    // returns a, including wraparound arithmetic and conditional allocations.
    // Record only the full search, never a path-specialized direct-base fold.
    if (!t.constant(r))
      decodedAddresses[r.id()] = {r, a};
    // No allocated object holds address 0, so fromAddress(a) == null() iff a == 0.
    if (!t.constant(r))
      nullEq[r.id()] = {r, t.eq(a, t.bv(0, ptrBits))};
    if (reusable) {
      scan.address = a;
      scan.result = r;
      scan.program = prune;
      addressScans[a.id()] = std::move(scan);
    }
    memo[a.id()] = r;
  }
  return memo.lookup(root.id());
}

State Memory::initial(bool environment) {
  SMTSortRef index = pointerSort();
  std::string n = std::to_string(fresh++);
  State st{t.symbol("memory#" + n, s.mkArraySort(index, s.mkBVSort(8))),
           t.constArray(index, t.bv(environment ? EnvProvenance : IntProvenance, ObjBits))};
  if (trackInit)
    st.init = t.constArray(index, t.boolean(true));
  st.dead = t.constArray(s.mkBVSort(ObjBits), t.boolean(false));
  st.trackedDead = st.dead;
  st.heapFreed = t.boolean(false);
  return st;
}

Memory::InvalidFree Memory::invalidFree(const State &st, Term p) {
  Term no = t.boolean(false);
  InvalidFree r{no, no, no, no};
  Term obj = object(p), atStart = t.eq(offset(p), t.bv(0, ptrBits));
  for (uint64_t o : candidates(p)) {
    Term in = t.eq(obj, t.bv(o, ObjBits));
    if (o >= objects.size())
      r.integer = t.lor(r.integer, in);
    else if (o == 0) // null is valid; any other address in object 0 is outside
      r.integer = t.lor(r.integer, t.land(in, t.lnot(atStart)));
    else if (objects[o].kind != Kind::Heap)
      r.nonHeap = t.lor(r.nonHeap, in);
  }
  r.dead = freed(st, p);
  // Checked for every object, as ESBMC does: one not from the heap fails
  // nonHeap too.
  r.offset = t.land(t.lnot(t.eq(obj, t.bv(0, ObjBits))), t.lnot(atStart));
  return r;
}

Memory::InvalidCode Memory::invalidCode(Term p) {
  Term obj = object(p), no = t.boolean(false);
  InvalidCode bad{no, no, no};
  Term offsetBad = t.lnot(t.eq(offset(p), t.bv(0, ptrBits)));
  for (uint64_t o : candidates(p)) {
    if (o == 0)
      continue;
    Term in = t.eq(obj, t.bv(o, ObjBits));
    if (o >= objects.size()) {
      bad.invalid = t.lor(bad.invalid, in);
      continue;
    }
    if (isa_and_nonnull<Function>(objects[o].constant))
      bad.offset = t.lor(bad.offset, t.land(in, offsetBad));
    else
      bad.data = t.lor(bad.data, in);
  }
  // A raw address can land in an object allocated since its conversion.
  // Compare its address where object 0 is selected, without changing the
  // open-world alternative outside the program's exposed objects.
  Term raw = t.land(t.eq(obj, t.bv(0, ObjBits)), t.lnot(isNull(p)));
  if (!t.isFalse(raw)) {
    for (uint64_t o : ArrayRef(exposedObjects).drop_front()) {
      ensureLayout(o);
      Term off = t.sub(offset(p), objects[o].base);
      Term in = t.land(raw, t.land(objects[o].exists, t.ule(off, objects[o].size)));
      if (isa_and_nonnull<Function>(objects[o].constant))
        bad.offset = t.lor(bad.offset, t.land(in, t.lnot(t.eq(off, t.bv(0, ptrBits)))));
      else
        bad.data = t.lor(bad.data, in);
    }
  }
  return bad;
}

Term Memory::garbage(Term p) {
  if (!trackGarbage)
    return t.boolean(false);
  Term low = firstPage(p);
  // Through every choice, also one under a pointer's object bits (atoi's
  // p + 1 past a sign), down to constants and loaded objects; an unknown
  // leaf may be garbage.
  Term id = t.bv(GarbageProvenance, ObjBits), root = object(p);
  auto known = [&](Term o) {
    if (t.constant(o))
      return t.boolean(o == id);
    return garbageOf.lookup(o.id()).second;
  };
  if (Term value = known(root))
    return t.lor(low, value);
  auto split = [&](Term o, Term &c, Term &x, Term &y) {
    return t.projectedChoice(o, c, x, y);
  };
  auto leaf = [&](Term o) { return t.eq(o, id); };
  Term rc, rx, ry;
  if (!split(root, rc, rx, ry))
    return t.lor(low, leaf(root));
  llvm::SmallDenseMap<const void *, Term, 16> memo;
  return t.lor(low, mapChoiceDAG(t, root, memo, leaf, split, known));
}

Term Memory::firstPage(Term root, bool noObjectOnly) {
  auto &loaded = noObjectOnly ? noObjectOf : firstPageOf;
  auto leaf = [&](Term p) -> Term {
    // An object that is a choice of objects in the program, as one under
    // a pointer's object bits (atoi's p + 1 past a sign), is never 0.
    Term obj = object(p);
    bool program = true;
    SmallVector<Term, 8> objs{obj};
    SmallPtrSet<const void *, 16> seen;
    while (program && !objs.empty()) {
      Term o = objs.pop_back_val(), oc, ox, oy;
      if (!seen.insert(o.id()).second)
        continue;
      if (t.projectedChoice(o, oc, ox, oy))
        objs.append({ox, oy});
      else if (const APInt *id = t.constant(o); !id || id->isZero())
        program = false;
    }
    // A literal address in object 0 names none of the program's objects
    // (fromAddress would have picked one), wherever it lies: no
    // environment gave it, as its pointers have symbolic addresses.
    const APInt *off = t.constant(offset(p));
    if (program)
      return t.boolean(false);
    if (off && !off->isZero() && (!noObjectOnly || off->uge(FirstPage)))
      return t.eq(obj, t.bv(0, ObjBits));
    if (noObjectOnly)
      return t.boolean(false);
    return t.land(t.eq(obj, t.bv(0, ObjBits)),
                  t.ult(t.sub(offset(p), t.bv(1, ptrBits)), t.bv(FirstPage - 1, ptrBits)));
  };
  auto known = [&](Term p) { return loaded.lookup(p.id()).second; };
  if (Term value = known(root))
    return value;
  Term rc, rx, ry;
  if (!t.choice(root, rc, rx, ry))
    return leaf(root);
  llvm::SmallDenseMap<const void *, Term, 16> memo;
  return mapChoiceDAG(t, root, memo, leaf, nullptr, known);
}

void Memory::rewritten(Term from, Term to) {
  for (bool noObjectOnly : {false, true}) {
    auto &loaded = noObjectOnly ? noObjectOf : firstPageOf;
    auto it = loaded.find(from.id());
    if (it == loaded.end() || t.isFalse(it->second.second) || loaded.count(to.id()))
      continue;
    // What from's entry says holds of to where the two are equal, which is
    // where the facts that rewrote one into the other hold.
    Term known = t.land(it->second.second, t.eq(from, to));
    Term own = firstPage(to, noObjectOnly);
    loaded.try_emplace(to.id(), to, t.lor(own, known));
  }
}

bool Memory::mayBe(Term root, int64_t v) {
  if ((v == NoObjectProvenance && !noObjectStored) || (v == AddressProvenance && !addressStored))
    return false; // only a store writes it
  Term value = t.bv(v, ObjBits);
  if (t.constant(root))
    return root == value;
  SmallVector<Term, 16> work{root};
  SmallPtrSet<const void *, 32> seen;
  while (!work.empty()) {
    Term e = work.pop_back_val(), c, x, y, a, i;
    if (!seen.insert(e.id()).second)
      continue;
    if (t.constant(e)) {
      if (e == value)
        return true;
    } else if (t.projectedChoice(e, c, x, y)) {
      work.append({x, y});
    } else if (t.selected(e, a, i)) {
      if (arrayMayBe(a, v))
        return true;
    } else {
      return true;
    }
  }
  return false;
}

bool Memory::arrayMayBe(Term root, int64_t v) {
  // Each array is answered after the arrays under its store or choice and
  // keeps its answer, so the loads of one memory walk each store once. An
  // explicit stack, not recursion: choices nest once per unrolled iteration,
  // deeper than the call stack allows.
  auto known = [&](Term e) -> std::optional<bool> {
    if (auto it = arrayMayBeCache.find({e.id(), v}); it != arrayMayBeCache.end())
      return it->second.second;
    return std::nullopt;
  };
  SmallVector<std::pair<Term, bool>, 32> work{{root, false}};
  while (!work.empty()) {
    auto [e, ready] = work.back();
    if (known(e)) {
      work.pop_back();
      continue;
    }
    Term a, i, x, c, y, f;
    bool stored = t.stored(e, a, i, x);
    bool choice = !stored && !(f = t.filledWith(e)) && t.choice(e, c, x, y);
    if (!ready && (stored || choice)) {
      work.back().second = true;
      work.push_back({stored ? a : x, false});
      if (choice)
        work.push_back({y, false});
      continue;
    }
    work.pop_back();
    bool r = stored   ? *known(a) || mayBe(x, v)
             : choice ? *known(x) || *known(y)
             : f      ? mayBe(f, v)
                      : true; // a symbol or lambda: unknown
    arrayMayBeCache[{e.id(), v}] = {e, r};
  }
  return *known(root);
}

Term Memory::matchesObjects(Term p, ArrayRef<uint64_t> kept, ArrayRef<uint64_t> complete) {
  Term obj = object(p);
  // Candidate IDs are sorted. Compress each consecutive run separately
  // so an excluded object between runs can never match.
  auto member = [&](ArrayRef<uint64_t> ids, bool negate) {
    Term result = t.boolean(negate);
    while (!ids.empty()) {
      uint64_t lo = ids.front(), hi = lo;
      ids = ids.drop_front();
      while (!ids.empty() && ids.front() == hi + 1) {
        hi = ids.front();
        ids = ids.drop_front();
      }
      Term start = t.bv(lo, ObjBits);
      Term match = lo == hi ? t.eq(obj, start)
                            : t.ule(t.sub(obj, start), t.bv(hi - lo, ObjBits));
      result = negate ? t.land(result, t.lnot(match)) : t.lor(result, match);
    }
    return result;
  };
  if (kept.size() > 1) {
    // An unresolved read may also yield an id outside the candidate list.
    bool read = false;
    SmallVector<uint64_t, 4> all;
    if (complete.empty()) {
      all = candidates(p, /*integers=*/true, &read);
      complete = all;
    }
    if (!read && complete.size() < 2 * kept.size()) {
      SmallVector<uint64_t, 8> skipped;
      std::set_difference(complete.begin(), complete.end(), kept.begin(), kept.end(),
                          std::back_inserter(skipped));
      if (skipped.size() < kept.size())
        return member(skipped, true);
    }
  }
  return member(kept, false);
}

// For a fixed offset and access length, fitting is monotone in the size.
// Use one representative only when the whole envelope agrees.
Term Memory::decisiveSize(Term p, uint64_t n, ArrayRef<uint64_t> ids) {
  if (ptrBits < 64 && n >= (uint64_t(1) << ptrBits))
    return {};
  uint64_t lo = UINT64_MAX, hi = 0;
  bool started = false;
  for (auto id : ids) {
    Term size = objects[id].size;
    if (auto *c = t.constant(size)) {
      lo = std::min(lo, c->getZExtValue());
      hi = std::max(hi, c->getZExtValue());
      continue;
    }
    // All sizes and the offset use the same path facts for this query.
    auto r = pathRange(size, started);
    started = true;
    if (!r)
      return {};
    lo = std::min(lo, r->lo);
    hi = std::max(hi, r->hi);
  }
  if (n > hi)
    return t.bv(hi, ptrBits);
  auto range = pathRange(offset(p), started);
  if (range && range->lo > hi - n)
    return t.bv(hi, ptrBits);
  if (range && n <= lo && range->hi <= lo - n)
    return t.bv(lo, ptrBits);
  return {};
}

Term Memory::accessFits(Term p, Term len, ArrayRef<uint64_t> kept) {
  std::optional<uint64_t> n;
  if (const APInt *c = t.constant(len))
    n = c->getZExtValue();
  Term size = objects[kept.front()].size;
  if (any_of(kept, [&](uint64_t o) { return objects[o].size != size; })) {
    size = n ? decisiveSize(p, *n, kept) : Term();
    if (!size)
      size = this->size(object(p));
  }
  if (n == 1)
    return t.ult(offset(p), size);
  return t.land(t.ule(len, size), t.ule(offset(p), t.sub(size, len)));
}

Term Memory::outOfBounds(Term p, uint64_t n, bool &heap, bool &scalar) {
  Term obj = object(p);
  heap = scalar = true;
  bool any = false;
  // An object read from memory with no known provenance could be any
  // exposed one: only the objects p is known to point into are checked.
  // A pointer the program converted from an integer may be one past the
  // object it names (#2259): check its objects too, but not those of the
  // integer arm every pointer load carries, which would cost each load, nor
  // those of a pointer from outside the program.
  bool read = false;
  bool converted = programConverted.count(obj.id());
  llvm::SmallVector<uint64_t, 8> kept;
  auto ids = candidates(p, /*integers=*/converted, &read);
  for (uint64_t o : ids) {
    if (o == 0 || o >= objects.size() || objects[o].unchecked)
      continue;
    kept.push_back(o);
    const APInt *size = t.constant(objects[o].size);
    heap &= objects[o].kind == Kind::Heap;
    scalar &= objects[o].kind == Kind::Heap ? size && size->getZExtValue() == n
                                            : objects[o].scalar;
    any = true;
  }
  if (!any) {
    heap = scalar = false;
    return t.boolean(false);
  }
  Term real = matchesObjects(p, kept, converted && !read ? ArrayRef(ids) : ArrayRef<uint64_t>());
  return t.land(real, t.lnot(accessFits(p, t.bv(n, ptrBits), kept)));
}

Term Memory::checked(Term p) {
  SmallVector<uint64_t, 8> kept;
  for (uint64_t o : candidates(p, /*integers=*/false))
    if (o != 0 && o < objects.size() && !objects[o].unchecked)
      kept.push_back(o);
  return matchesObjects(p, kept);
}

Term Memory::objectUnknown(Term p) {
  return t.land(t.lnot(isNull(p)), t.lor(t.eq(object(p), t.bv(0, ObjBits)), garbage(p)));
}

Term Memory::allocated(const State &st, Term p, Term len, Term unknown) {
  // As in outOfBounds, a pointer the program converted from an integer points
  // into the object at its address. So does one whose object is known.
  bool all = t.constant(object(p)) || programConverted.count(object(p).id());
  auto ids = candidates(p, /*integers=*/all);
  Term yes = within(st, p, len, ids);
  Term no = t.lor(t.lor(isNull(p), garbage(p)), matchesObjects(p, ids));
  SmallVector<uint64_t, 4> unsure;
  llvm::copy_if(ids, std::back_inserter(unsure),
                [&](uint64_t o) { return objects[o].mayHaveEnded; });
  yes = t.land(yes, t.lor(unknown, t.lnot(matchesObjects(p, unsure))));
  return t.lor(yes, t.land(t.lnot(no), unknown));
}

Term Memory::readable(const State &st, Term p, uint64_t n) {
  if (ptrBits < 64 && n >= (uint64_t(1) << ptrBits))
    return t.boolean(false);
  auto ids = candidates(p, /*integers=*/false);
  return within(st, p, t.bv(n, ptrBits), ids);
}

Term Memory::within(const State &st, Term p, Term len, SmallVectorImpl<uint64_t> &ids) {
  llvm::erase_if(ids, [&](uint64_t o) {
    return !o || o >= objects.size() || objects[o].unchecked ||
           isa_and_nonnull<Function>(objects[o].constant);
  });
  if (ids.empty())
    return t.boolean(false);
  Term known = t.boolean(false), exists = objects[ids.front()].exists;
  if (all_of(ids, [&](uint64_t o) { return objects[o].exists == exists; }))
    known = t.land(matchesObjects(p, ids), exists);
  else
    for (uint64_t o : ids)
      known = t.lor(known, t.land(t.eq(object(p), t.bv(o, ObjBits)), objects[o].exists));
  known = t.land(known, accessFits(p, len, ids));
  std::vector<uint64_t> locals;
  return t.land(known, t.lnot(t.lor(freed(st, p), expired(st, p, locals))));
}

void Memory::setMayHaveEnded(Term p) {
  if (const APInt *id = t.constant(object(p)); id && id->ult(objects.size()))
    objects[id->getZExtValue()].mayHaveEnded = true;
}

void Memory::setLibraryHeld(Term p) {
  for (uint64_t o : candidates(p))
    if (o < objects.size() && objects[o].kind == Kind::Heap)
      objects[o].libraryHeld = true;
}

bool Memory::isLibraryHeld(uint64_t object) const {
  return object < objects.size() && objects[object].libraryHeld;
}

void Memory::setScalar(Term p) {
  if (const APInt *id = t.constant(object(p)); id && id->ult(objects.size()))
    objects[id->getZExtValue()].scalar = true;
}

void Memory::setRootType(Term p, Type *type, const DIType *debugType) {
  if (auto k = key(p)) {
    objects[k->first].rootType = type;
    objects[k->first].rootDebugType = debugType;
  }
}

static bool hasRootPointers(Type *ty, const DIType *debug) {
  if (debug) {
    debug = ir::stripTypedefs(debug);
    if (!debug)
      return false;
    if (debug->getTag() == dwarf::DW_TAG_pointer_type ||
        debug->getTag() == dwarf::DW_TAG_reference_type ||
        debug->getTag() == dwarf::DW_TAG_rvalue_reference_type)
      return true;
    if (auto *c = dyn_cast<DICompositeType>(debug)) {
      if (c->getTag() == dwarf::DW_TAG_array_type)
        return hasRootPointers(nullptr, c->getBaseType());
      for (DINode *n : c->getElements())
        if (auto *d = dyn_cast<DIDerivedType>(n);
            d && d->getTag() == dwarf::DW_TAG_member &&
            hasRootPointers(nullptr, d->getBaseType()))
          return true;
    }
    return false;
  }
  if (!ty)
    return false;
  if (ty->isPointerTy())
    return true;
  for (Type *sub : ty->subtypes())
    if (hasRootPointers(sub, nullptr))
      return true;
  return false;
}

// Visit pointer slots, not pointer representations in character or integer
// subobjects. Array dimensions are traversed with their actual source strides;
// a union permits the pointer slots of every member.
static void pointerSlots(Type *ty, const DIType *debug, const DataLayout &dl,
                         uint64_t base, uint64_t extent,
                         const std::function<void(uint64_t)> &visit) {
  if (!hasRootPointers(ty, debug))
    return;
  if (debug) {
    debug = ir::stripTypedefs(debug);
    if (!debug)
      return;
    if (debug->getTag() == dwarf::DW_TAG_pointer_type ||
        debug->getTag() == dwarf::DW_TAG_reference_type ||
        debug->getTag() == dwarf::DW_TAG_rvalue_reference_type) {
      visit(base);
      return;
    }
    auto *compound = dyn_cast<DICompositeType>(debug);
    if (!compound)
      return;
    if (compound->getTag() == dwarf::DW_TAG_array_type) {
      const DIType *elem = compound->getBaseType();
      uint64_t stride = elem ? elem->getSizeInBits() / 8 : 0;
      if (!stride)
        return;
      uint64_t bytes = compound->getSizeInBits() / 8;
      if (!bytes)
        bytes = extent;
      for (uint64_t off = 0; off < bytes; off += stride)
        pointerSlots(nullptr, elem, dl, base + off, stride, visit);
    } else {
      for (DINode *node : compound->getElements())
        if (auto *field = dyn_cast<DIDerivedType>(node);
            field && field->getTag() == dwarf::DW_TAG_member)
          pointerSlots(nullptr, field->getBaseType(), dl,
                       base + field->getOffsetInBits() / 8,
                       field->getSizeInBits() / 8, visit);
    }
    return;
  }
  if (!ty)
    return;
  if (ty->isPointerTy()) {
    visit(base);
  } else if (auto *array = dyn_cast<ArrayType>(ty)) {
    uint64_t stride = dl.getTypeAllocSize(array->getElementType());
    for (uint64_t i = 0; i < array->getNumElements(); ++i)
      pointerSlots(array->getElementType(), nullptr, dl, base + i * stride, stride, visit);
  } else if (auto *str = dyn_cast<StructType>(ty)) {
    const StructLayout *layout = dl.getStructLayout(str);
    for (unsigned i = 0; i < str->getNumElements(); ++i)
      pointerSlots(str->getElementType(i), nullptr, dl, base + layout->getElementOffset(i),
                   dl.getTypeAllocSize(str->getElementType(i)), visit);
  }
}

// LLVM packs SSA aggregates without memory padding and encodes pointer fields
// with provenance. Reconstruct only their memory bytes before applying the
// declared return layout; an ABI integer holding a pointer then counts too.
std::vector<Term> Memory::valueRoots(Term value, Type *type, const DIType *debugType,
                                     bool addressWords) {
  std::vector<Term> roots;
  bool slots = hasRootPointers(type, debugType);
  if (!addressWords && !slots)
    return roots;
  DenseMap<uint64_t, Term> bytes, pointers;
  std::function<unsigned(Type *)> width = [&](Type *ty) -> unsigned {
    if (ty->isPointerTy())
      return ptrBits + ObjBits;
    if (auto *st = dyn_cast<StructType>(ty)) {
      unsigned n = 0;
      for (Type *field : st->elements())
        n += width(field);
      return n;
    }
    if (auto *array = dyn_cast<ArrayType>(ty))
      return array->getNumElements() * width(array->getElementType());
    return ty->getPrimitiveSizeInBits();
  };
  std::function<void(Term, Type *, uint64_t)> unpack = [&](Term v, Type *ty, uint64_t off) {
    if (auto *st = dyn_cast<StructType>(ty)) {
      unsigned lo = 0;
      const StructLayout *layout = dl.getStructLayout(st);
      for (unsigned i = 0; i < st->getNumElements(); ++i) {
        Type *field = st->getElementType(i);
        unsigned n = width(field);
        if (!n)
          throw Unsupported("memtrack return with an unsupported ABI field");
        unpack(t.extract(v, lo + n - 1, lo), field, off + layout->getElementOffset(i));
        lo += n;
      }
      return;
    }
    if (ty->isPointerTy()) {
      pointers[off] = v;
      v = address(v);
    } else if (!ty->isIntegerTy()) {
      // No C pointer slot can be recovered from a native FP/vector value.
      return;
    } else if (ty->isIntegerTy(1)) {
      // Extracting an i1 from a packed aggregate (such as the success
      // flag of cmpxchg) yields a one-bit vector. Only scalar i1 is Bool.
      v = v.isBool() ? t.ite(v, t.bv(1, 8), t.bv(0, 8)) : t.zext(v, 7);
    }
    if (addressWords && ty->isIntegerTy())
      for (unsigned lo = 0; lo + ptrBits <= v.width(); lo += ptrBits)
        roots.push_back(fromAddress(t.extract(v, lo + ptrBits - 1, lo)));
    if (!slots)
      return;
    unsigned n = dl.getTypeStoreSize(ty);
    for (unsigned i = 0; i < n; ++i)
      bytes[off + i] = t.extract(v, 8 * i + 7, 8 * i);
  };
  unpack(value, type, 0);
  if (!slots)
    return roots;
  uint64_t extent = dl.getTypeAllocSize(type);
  pointerSlots(type, debugType, dl, 0, extent, [&](uint64_t off) {
    if (Term p = pointers.lookup(off)) {
      roots.push_back(p);
      return;
    }
    Term bits;
    for (unsigned i = 0; i < ptrBits / 8; ++i) {
      Term byte = bytes.lookup(off + i);
      if (!byte)
        throw Unsupported("memtrack return with an unsupported ABI pointer slot");
      bits = bits ? t.concat(byte, bits) : byte;
    }
    roots.push_back(fromAddress(bits));
  });
  return roots;
}

Term Memory::deadAt(const State &st, uint64_t id) {
  return id > st.deadThrough ? t.boolean(false)
                             : t.select(st.dead, t.bv(id, ObjBits));
}

Term Memory::deadMatch(const State &st, Term p, Kind kind, std::vector<uint64_t> *locals) {
  SmallVector<uint64_t, 8> kept;
  Term common;
  bool uniform = true;
  for (uint64_t o : candidates(p)) {
    if (!o || o >= objects.size() || objects[o].kind != kind || o > st.deadThrough ||
        (!objects[o].everDead && st.trackedDead == st.dead))
      continue;
    if (locals)
      locals->push_back(o); // Preserve the original diagnostic candidate set.
    Term dead = deadAt(st, o);
    if (t.isFalse(dead))
      continue;
    if (kept.empty())
      common = dead;
    uniform &= common == dead;
    kept.push_back(o);
  }
  if (kept.empty())
    return t.boolean(false);
  Term any = matchesObjects(p, kept);
  // An unresolved array read still costs a select. Keep its original
  // object index shared with the other reads from the same pointer.
  Term array, index;
  if (uniform && !t.selected(common, array, index))
    return t.land(any, common);
  return t.land(any, t.select(st.dead, object(p)));
}

Term Memory::freed(const State &st, Term p) {
  return deadMatch(st, p, Kind::Heap, nullptr);
}

Term Memory::leaked(const State &st) {
  Term any = t.boolean(false);
  for (uint64_t o = 1; o < objects.size(); ++o)
    if (objects[o].kind == Kind::Heap)
      any = t.lor(any, t.land(objects[o].exists, t.lnot(deadAt(st, o))));
  return any;
}

std::vector<Term> Memory::rootSlots(Term base, Type *fallback) {
  std::vector<Term> slots;
  auto k = key(base);
  if (!k || k->second)
    throw Unsupported("memtrack root with unresolved storage");
  const Object &obj = objects[k->first];
  Type *type = obj.rootType ? obj.rootType : fallback;
  if (!hasRootPointers(type, obj.rootDebugType))
    return slots;
  const APInt *size = t.constant(obj.size);
  if (!size)
    throw Unsupported("memtrack root with a symbolic storage extent");
  uint64_t n = size->getZExtValue();
  DenseSet<uint64_t> seen;
  pointerSlots(type, obj.rootDebugType, dl, 0, n, [&](uint64_t off) {
    if (seen.insert(off).second && off <= n && ptrBits / 8 <= n - off)
      slots.push_back(advance(base, t.bv(off, ptrBits)));
  });
  return slots;
}

bool Memory::offHeap(const Term &prov) const {
  const APInt *id = prov ? t.constant(prov) : nullptr;
  return id && *id != uint32_t(AddressProvenance) &&
         (id->uge(objects.size()) || objects[id->getZExtValue()].kind != Kind::Heap);
}

bool Memory::wholePointers(const State &st, uint64_t o) {
  auto [it, inserted] = leakWhole.try_emplace(o, true);
  if (!inserted)
    return it->second;
  bool &whole = it->second;
  const unsigned n = ptrBits / 8;
  unsigned have = 0;
  uint64_t next = 0;
  Term obj, bits;
  auto into = [&] {
    if (base(obj) == bits || matchingBases(obj, bits))
      return true;
    const APInt *off = t.constant(t.sub(bits, base(obj)));
    bool read = false;
    auto ids = candidates(obj, true, &read);
    return off && !read && llvm::all_of(ids, [&](uint64_t x) {
      if (x >= objects.size() || objects[x].kind != Kind::Heap)
        return true;
      const APInt *size = t.constant(objects[x].size);
      return size && off->ult(*size);
    });
  };
  st.known.forObject(o, [&](Key k, const State::Cell &c) {
    if (!whole)
      return;
    if (offHeap(c.prov)) {
      whole = !have;
      return;
    }
    if (have ? k.second != next || c.prov != obj : k.second % n != 0) {
      whole = false;
      return;
    }
    obj = c.prov;
    bits = have ? t.concat(c.data, bits) : c.data;
    next = k.second + 1;
    if (++have == n) {
      whole = !mayBe(obj, AddressProvenance) && into();
      have = 0;
    }
  });
  whole &= !have;
  return whole;
}

// Every word tested needs a byte with a provenance, which some store wrote,
// perhaps before a copy moved it. The word starts at that byte, or at an
// earlier one: the byte before is listed too, or the caller gets the start of
// the word around it. It reads the bytes now at each offset, so an
// overwritten store or an untaken branch only costs that read.
bool Memory::provenanceOffsets(Term array, uint64_t o, SmallVectorImpl<Term> &offsets) {
  struct Source {
    Term array;
    uint64_t object;
    Term moved;
  };
  SmallVector<Source, 8> pending{{array, o, t.bv(0, ptrBits)}};
  DenseSet<std::pair<std::pair<const void *, const void *>, uint64_t>> done;
  while (!pending.empty()) {
    Source at = pending.pop_back_val();
    if (!done.insert({{at.array.id(), at.moved.id()}, at.object}).second)
      continue;
    Term below, index, value;
    if (t.stored(at.array, below, index, value)) {
      pending.push_back({below, at.object, at.moved});
      bool byOffset = index.width() == ptrBits;
      if (value != t.bv(IntProvenance, ObjBits) && (byOffset || mayBe(object(index), at.object)))
        offsets.push_back(t.add(byOffset ? index : offset(index), at.moved));
    } else if (t.choice(at.array, index, below, value)) {
      pending.push_back({below, at.object, at.moved});
      pending.push_back({value, at.object, at.moved});
    } else if (Term fill = t.filledWith(at.array)) {
      if (!offHeap(fill))
        return false;
    } else if (auto it = provBelow.find(at.array.id()); it != provBelow.end()) {
      auto follow = [&](const ProvEdge &edge) {
        if (edge.speculative)
          return true;
        if (edge.fromObject && !edge.moved)
          return false;
        pending.push_back({edge.array, edge.fromObject.value_or(at.object),
                           edge.fromObject ? t.add(at.moved, edge.moved) : at.moved});
        return true;
      };
      if (!llvm::all_of(it->second.edges, follow))
        return false;
      for (const ProvCopy &copy : it->second.copies)
        if (!llvm::all_of(copy.sources, follow))
          return false;
    } else {
      return false;
    }
  }
  DenseSet<const void *> listed;
  for (const Term &off : offsets)
    listed.insert(off.id());
  for (Term &off : offsets)
    if (!listed.contains(t.sub(off, t.bv(1, ptrBits)).id()))
      off = t.sub(off, t.bvand(off, t.bv(ptrBits / 8 - 1, ptrBits)));
  return true;
}

bool Memory::trackLeaks(LeakGraph &graph, Term guard, const State &st,
                         llvm::ArrayRef<Term> roots, llvm::ArrayRef<Term> stackRoots, bool ends) {
  // Only the copy captured by this exit is simplified. The stored root
  // keeps its history for paths on which this exit does not occur.
  encode::Terms::Assumed memo;
  auto captured = [&](Term p) {
    auto truth = [&](Term c) {
      if (t.entails(guard, c))
        return 1;
      return t.entailsNot(guard, c) ? 0 : -1;
    };
    return t.assuming(p, {}, 256, truth, &memo);
  };
  // Each stack root normally names just its local or null. Index its
  // exact active condition once for every possible target at this exit.
  DenseMap<uint64_t, Term> stackActive;
  for (Term p : stackRoots) {
    Term obj = object(captured(p));
    for (uint64_t id : candidates(p)) {
      if (id >= objects.size() || objects[id].kind != Kind::Stack)
        continue;
      Term here = t.eq(obj, t.bv(id, ObjBits));
      auto [it, inserted] = stackActive.try_emplace(id, here);
      if (!inserted)
        it->second = t.lor(it->second, here);
    }
  }
  // Inactive stack sources are discarded below, irrespective of their
  // bytes. Avoid traversing those bytes when constructing the graph.
  auto includeSource = [&](uint64_t o) {
    uint64_t owner = fieldOwners.count(o) ? fieldOwners.lookup(o) : o;
    return owner >= objects.size() || objects[owner].kind != Kind::Stack ||
           stackActive.contains(owner);
  };
  auto live = [&](uint64_t o) {
    return t.land(objects[o].exists, t.lnot(deadAt(st, o)));
  };
  // A pointer to a block of no bytes still refers to it.
  auto inside = [&](Term off, uint64_t x) {
    return t.lor(t.eq(off, t.bv(0, ptrBits)), t.ult(off, objects[x].size));
  };
  // Whether address a lies in x where x exists. Unless the difference
  // folds, with the comparisons of fromAddress(), which need no subtraction
  // and share the end of x with its layout.
  auto covers = [&](const Term &a, uint64_t x) {
    const Object &o = objects[x];
    Term b = base(t.bv(x, ObjBits)), in = inside(t.sub(a, b), x);
    const APInt *size = t.constant(o.size);
    if (t.isTrue(in) || t.isFalse(in) || !size || size->isZero())
      return in;
    unsigned low = isPowerOf2_64(o.align) ? Log2_64(o.align) : 0;
    if (low && low < ptrBits && size->ule(o.align)) {
      Term block = t.eq(t.extract(a, ptrBits - 1, low), t.extract(b, ptrBits - 1, low));
      return *size == o.align
                 ? block
                 : t.land(block, t.ult(t.extract(a, low - 1, 0), t.bv(size->getZExtValue(), low)));
    }
    // The end of a block does not wrap, except where it may reuse another.
    return reuseFreed ? in : t.land(t.ule(b, a), t.ult(a, t.add(b, o.size)));
  };
  SmallVector<std::pair<uint64_t, Term>, 4> missed; // edges that may not be there
  llvm::DenseMap<uint64_t, llvm::DenseMap<uint64_t, Term>> to;
  try {
    to = pointers(st, true, true, includeSource);
  } catch (const Unsupported &) {
    return false;
  }
  {
    // For declared variables, read source-level pointer slots from this
    // snapshot, and other words only where every byte keeps one heap
    // object's provenance (#2428).
    State snapshot = st;
    // The scan does not execute instructions or change context or facts.
    // Its local memo bypasses even certificate validation for repeated bytes.
    llvm::DenseMap<const void *, Term> addresses;
    llvm::SaveAndRestore addressScope(slotAddresses, &addresses);
    // The same for a 64-bit word where one of the top two bytes, at least,
    // comes from no address. User addresses have zeros there, but the layout
    // may put x higher: such a zero stands for the byte x has.
    auto written = [&](const State::Cell &byte) {
      bool read = false;
      auto ids = candidates(byte.prov, true, &read);
      return !read && llvm::none_of(ids, [&](uint64_t id) {
        return id == uint32_t(AddressProvenance) ||
               (id < objects.size() && objects[id].kind == Kind::Heap);
      });
    };
    auto coversLow = [&](const Term &a, uint64_t x, ArrayRef<State::Cell> bytes) {
      Term b = base(t.bv(x, ObjBits));
      Term off = t.zext(t.sub(t.extract(a, 47, 0), t.extract(b, 47, 0)), 16);
      Term same = inside(off, x), at = t.add(b, off);
      for (unsigned i : {6, 7}) {
        Term byte = bytes[i].data, is = t.eq(byte, t.extract(at, 8 * i + 7, 8 * i));
        same = t.land(same, written(bytes[i]) ? t.lor(is, t.eq(byte, t.bv(0, 8))) : is);
      }
      return same;
    };
    // Whether the address a word's bytes form lies in a block, given where
    // some byte came from it.
    auto holds = [&](ArrayRef<State::Cell> bytes) {
      Term bits, one = bytes.front().prov;
      for (const auto &byte : bytes)
        bits = bits ? t.concat(byte.data, bits) : byte.data;
      // One whole pointer, at an offset known without the bases of its
      // possible targets, points into the block it was made from.
      const APInt *within = nullptr;
      if (!mayBe(one, AddressProvenance) &&
          llvm::all_of(bytes, [&](const auto &byte) { return byte.prov == one; }))
        within = t.constant(base(one) == bits || matchingBases(one, bits)
                                ? t.bv(0, ptrBits)
                                : t.sub(bits, base(one)));
      bool low = !within && bytes.size() == 8 && (written(bytes[6]) || written(bytes[7]));
      return [&, bytes, bits, within, low](uint64_t x, const Term &from) {
        return within ? t.land(from, inside(t.bv(within->getZExtValue(), ptrBits), x))
               : low  ? coversLow(bits, x, bytes)
                      : covers(bits, x);
      };
    };
    for (uint64_t o = 1; o < objects.size(); ++o) {
      if (objects[o].kind == Kind::Stack && !stackActive.contains(o))
        continue;
      const Object &obj = objects[o];
      auto found = to.find(o);
      if (found == to.end() || found->second.empty())
        continue; // no byte points anywhere, so no slot does
      auto &edges = found->second;
      if (!ends)
        if (Term any = edges.lookup(uint32_t(AddressProvenance)))
          for (uint64_t x = 1; x < objects.size(); ++x)
            if (objects[x].kind == Kind::Heap) {
              Term &cond = edges[x];
              cond = cond ? t.lor(cond, any) : any;
            }
      if (!ends && obj.kind == Kind::Heap)
        continue;
      if (obj.kind != Kind::Heap && !obj.rootType && !obj.rootDebugType)
        continue; // ABI-created storage (varargs, argv), without a declared C variable
      const auto *own = st.separate.find({o, 0});
      Term backing = own ? own->prov : st.prov;
      Term uniform = own && shifts.lookup(o) ? backing : t.filledWith(backing);
      // The words of a block the library holds are not the program's to
      // lay out: its models and calls without a body fill them.
      if (obj.libraryHeld ||
          (obj.kind == Kind::Heap && offHeap(uniform) && wholePointers(st, o)))
        continue;
      const APInt *size = t.constant(obj.size);
      if (!size && obj.kind != Kind::Heap && hasRootPointers(obj.rootType, obj.rootDebugType))
        throw Unsupported("memtrack root with a symbolic storage extent");
      SmallVector<uint64_t, 4> targets;
      bool converted = edges.contains(uint32_t(AddressProvenance));
      if (converted) {
        for (uint64_t x = 1; x < objects.size(); ++x)
          if (objects[x].kind == Kind::Heap)
            targets.push_back(x);
      } else {
        for (const auto &[x, cond] : edges)
          if (x < objects.size() && objects[x].kind == Kind::Heap)
            targets.push_back(x);
      }
      auto summary = edges;
      if (ends)
        edges.clear();
      uint64_t n = ptrBits / 8;
      DenseSet<uint64_t> seen;
      auto scanSlot = [&](uint64_t off) {
        if (!seen.insert(off).second || off > size->getZExtValue() ||
            n > size->getZExtValue() - off)
          return;
        llvm::DenseMap<const void *, Term> heapSelectors;
        llvm::SaveAndRestore selectorScope(slotHeapSelectors, &heapSelectors);
        Term slot = ptr(t.bv(o, ObjBits), t.bv(off, ptrBits));
        Term p = load(snapshot, slot, PointerType::get(obj.rootType->getContext(), 0));
        SmallVector<State::Cell, 8> bytes;
        for (uint64_t i = 0; i < n; ++i)
          bytes.push_back(readByte(snapshot, bytePtr(slot, i)));
        auto in = holds(bytes);
        for (uint64_t x : candidates(p, true))
          // Only heap targets are consumed below; do not expand selectors
          // for static and stack targets that would immediately be discarded.
          if (x && x < objects.size() && objects[x].kind == Kind::Heap) {
            Term cond = into(p, x, true, &heapSelectors);
            if (ends)
              cond = t.land(cond, in(x, cond));
            auto [it, inserted] = edges.try_emplace(x, cond);
            if (!inserted)
              it->second = t.lor(it->second, cond);
          }
      };
      if (obj.kind != Kind::Heap && size)
        pointerSlots(obj.rootType, obj.rootDebugType, dl, 0, size->getZExtValue(), scanSlot);
      // As LeakSanitizer, any other aligned word of the root or block holds
      // a pointer to x, whatever the declared type of the storage, when the
      // address its bytes form lies in x. Only a word with a byte that may
      // come from x, or from an integer that held an address, is tested. The
      // provenance decides no more than that: a byte written over a pointer
      // can leave it in x or move it out, and reordered or shifted bytes form
      // another address. An address that only some layouts put in x still
      // leaves the leak on the others.
      // Before the end, the edges for any byte that may come from an address
      // stay instead.
      uint64_t step = dl.getPointerABIAlignment(0).value();
      if (targets.empty() || !ends)
        continue;
      Term marker = t.bv(AddressProvenance, ObjBits);
      DenseSet<const void *> visited;
      auto scan = [&](Term off) {
        if (!visited.insert(off.id()).second)
          return;
        if (auto *c = t.constant(off); c && seen.contains(c->getZExtValue()))
          return;
        Term fits = t.land(t.ule(t.bv(n, ptrBits), obj.size),
                           t.ule(off, t.sub(obj.size, t.bv(n, ptrBits))));
        fits = t.land(fits, t.eq(t.bvand(off, t.bv(step - 1, ptrBits)), t.bv(0, ptrBits)));
        if (t.isFalse(fits))
          return;
        Term first = ptr(t.bv(o, ObjBits), off);
        if (!t.constant(off))
          prepare(snapshot, first);
        SmallVector<State::Cell, 8> bytes;
        for (uint64_t i = 0; i < n; ++i)
          bytes.push_back(readByte(snapshot, bytePtr(first, i)));
        // Only IDs named by some byte of this word can pass the test
        // below. A partial copy may contribute several, and a nullable
        // pointer may name one heap object even though its ID is symbolic.
        // Keep the full summary for unknown bytes and integer addresses.
        SmallSetVector<uint64_t, 8> ids;
        SmallVector<Term, 8> origins;
        bool unknown = false;
        for (const auto &byte : bytes) {
          if (is_contained(origins, byte.prov))
            continue;
          origins.push_back(byte.prov);
          auto values = candidates(byte.prov, true, &unknown);
          if (unknown || (converted && mayBe(byte.prov, AddressProvenance))) {
            unknown = true;
            break;
          }
          for (uint64_t x : values)
            if (x < objects.size() && objects[x].kind == Kind::Heap &&
                (converted || summary.contains(x)))
              ids.insert(x);
        }
        ArrayRef<uint64_t> possible = unknown ? ArrayRef<uint64_t>(targets) : ids.getArrayRef();
        if (possible.empty())
          return;
        auto in = holds(bytes);
        for (uint64_t x : possible) {
          Term id = t.bv(x, ObjBits), from = t.boolean(false);
          for (const auto &byte : bytes) {
            from = t.lor(from, t.eq(byte.prov, id));
            if (converted)
              from = t.lor(from, t.eq(byte.prov, marker));
          }
          if (t.isFalse(from))
            continue;
          Term cond = t.land(fits, in(x, from));
          if (t.isFalse(cond))
            continue;
          auto [it, inserted] = edges.try_emplace(x, cond);
          if (!inserted)
            it->second = t.lor(it->second, cond);
        }
      };
      // With non-pointer backing, the first byte of every possible heap
      // word must be in the overlay. Projected fields have their own keys.
      bool sparse = !fieldStorage.count(o);
      SmallVector<Term, 8> offsets;
      if (sparse && !offHeap(uniform))
        sparse = provenanceOffsets(backing, o, offsets);
      // Both lists are complete: read the shorter one. A word at an offset
      // the walk could not resolve reads as every word it may be.
      if (sparse && size) {
        DenseSet<const void *> listed;
        for (Term off : offsets)
          listed.insert(off.id());
        sparse = listed.size() < size->getZExtValue() / step;
      }
      if (sparse) {
        snapshot.known.forObject(o, [&](Key k, const State::Cell &) {
          scan(t.bv(k.second - k.second % step, ptrBits));
        });
        for (Term off : offsets)
          scan(off);
      } else if (!size) {
        // An edge from a root that may not be there would hide a leak.
        if (obj.kind != Kind::Heap)
          throw Unsupported("memtrack root with a symbolic storage extent");
        // The words cannot be listed. An edge wherever any byte may belong
        // to an address leaves every leak found real, but proves nothing
        // where both blocks are live and no root refers to the target.
        Term any = converted ? summary.lookup(uint32_t(AddressProvenance)) : t.boolean(false);
        for (uint64_t x : targets) {
          Term cond = summary.lookup(x);
          cond = cond ? t.lor(cond, any) : any;
          edges[x] = cond;
          if (x != o && !objects[x].libraryHeld)
            missed.push_back({x, t.land(t.land(guard, cond), t.land(live(o), live(x)))});
        }
      } else {
        for (uint64_t off = 0; n <= size->getZExtValue() - off; off += step)
          scan(t.bv(off, ptrBits));
      }
    }
  }
  // Where something off the heap (a static object, a local when stack is
  // active, a root) points to each heap object, and which heap objects may.
  llvm::DenseMap<uint64_t, Term> rooted;
  llvm::DenseMap<uint64_t, llvm::SmallVector<std::pair<uint64_t, Term>, 2>> from;
  auto heap = [&](uint64_t x) { return x < objects.size() && objects[x].kind == Kind::Heap; };
  auto root = [&](uint64_t x, const Term &where) {
    auto [it, inserted] = rooted.try_emplace(x, where);
    if (!inserted)
      it->second = t.lor(it->second, where);
  };
  for (const auto &[o, xs] : to) {
    Kind kind = o < objects.size() ? objects[o].kind : Kind::Static;
    Term active;
    if (kind == Kind::Stack) {
      active = stackActive.lookup(o);
      if (!active)
        continue;
      active = t.land(active, live(o));
      if (t.isFalse(active))
        continue;
    }
    for (const auto &[x, cond] : xs)
      if (x != o && heap(x)) {
        if (kind != Kind::Heap)
          root(x, active ? t.land(active, cond) : cond);
        else if (objects[o].libraryHeld)
          root(x, t.land(live(o), cond));
        else
          from[x].push_back({o, cond});
      }
  }
  for (Term r : roots) {
    // Candidates over-approximate every value of r, including after capture.
    auto xs = candidates(r);
    if (llvm::none_of(xs, heap))
      continue;
    r = captured(r);
    // Before the end, a pointer moved out of its block can still move back.
    auto refers = [&](uint64_t x) {
      return !ends                    ? t.boolean(true)
             : t.constant(offset(r)) ? inside(offset(r), x)
                                      : covers(address(r), x);
    };
    for (uint64_t x : candidates(r))
      if (heap(x))
        root(x, t.land(t.eq(object(r), t.bv(x, ObjBits)), refers(x)));
  }
  for (const auto &[x, where] : missed) {
    Term root = rooted.lookup(x);
    leakWordsMissed = t.lor(leakWordsMissed, root ? t.land(where, t.lnot(root)) : where);
  }
  // A root and a chain of live edges known at this exit certify reachability
  // without any fixpoint variables. Never seed a cycle from its own edges.
  {
    DenseSet<uint64_t> reached;
    SmallVector<uint64_t, 16> pending;
    auto visit = [&](uint64_t o) {
      if (reached.insert(o).second)
        pending.push_back(o);
    };
    for (const auto &[x, where] : rooted)
      if (t.isTrue(captured(where)))
        visit(x);
    DenseMap<uint64_t, SmallVector<uint64_t, 2>> outgoing;
    for (const auto &[x, ys] : from)
      for (const auto &[y, where] : ys)
        if (t.isTrue(captured(where)))
          outgoing[y].push_back(x);
    while (!pending.empty()) {
      uint64_t o = pending.pop_back_val();
      if (auto it = outgoing.find(o); it != outgoing.end() && t.isTrue(captured(live(o))))
        for (uint64_t target : it->second)
          visit(target);
    }
    bool covered = true;
    for (uint64_t o = 1; o < objects.size(); ++o)
      if (heap(o) && !objects[o].libraryHeld && !reached.contains(o) &&
          !t.isFalse(captured(live(o)))) {
        covered = false;
        break;
      }
    if (covered)
      return true;
  }
  Term before = graph.prefix ? graph.prefix : t.boolean(false);
  graph.prefix = t.lor(before, guard);
  ++graph.arrivals;
  // Disjoint exit guards make an interval's OR equal to its last prefix
  // minus the prefix before its first arrival. A gap or changed predicate
  // closes the run; its earlier arrivals remain in finished. For one arrival,
  // keep its guard directly: subtracting prefixes obscures that guard to the
  // solver without sharing anything. Extending the run enables prefix sharing.
  auto add = [&](LeakGraph::Entry &into, Term value) {
    if (into.predicate == value && into.last + 1 == graph.arrivals) {
      into.after = graph.prefix;
      into.singleGuard = {};
    } else {
      if (into.predicate) {
        Term where = into.singleGuard ? into.singleGuard
                                      : t.land(into.after, t.lnot(into.before));
        Term run = t.land(where, into.predicate);
        into.finished = into.finished ? t.lor(into.finished, run) : run;
      }
      into.singleGuard = guard;
      into.predicate = value;
      into.before = before;
      into.after = graph.prefix;
    }
    into.last = graph.arrivals;
  };
  for (uint64_t o = 1; o < objects.size(); ++o)
    if (heap(o)) {
      Term alive = live(o);
      add(graph.live[o], alive);
      if (!objects[o].libraryHeld)
        add(graph.lost[o], alive);
    }
  for (const auto &[x, where] : rooted)
    add(graph.rooted[x], where);
  // Fold only this arrival's edge predicate under its guard, just as for
  // roots. Other exits keep their captured predicates and memory states.
  for (const auto &[x, ys] : from)
    for (const auto &[y, where] : ys)
      add(graph.from[x][y], captured(where));
  return true;
}

Term Memory::untracked(const State &st, llvm::ArrayRef<Term> roots,
                       llvm::ArrayRef<Term> stackRoots, Term guard, bool ends) {
  LeakGraph graph;
  if (!trackLeaks(graph, guard ? guard : t.boolean(true), st, roots, stackRoots, ends))
    return t.boolean(false);
  // A check's equations belong to its positive violation query. Keeping
  // unrelated return-state equations at solver level zero makes every
  // query pay for them, although their fresh auxiliaries always have a model.
  return untracked(graph);
}

Term Memory::untracked(const LeakGraph &graph, LeakQuery query) {
  const auto &from = graph.from;
  auto predicate = [&](const LeakGraph::Entry &run) {
    if (!run.predicate)
      return t.boolean(false);
    Term where = run.singleGuard ? run.singleGuard : t.land(run.after, t.lnot(run.before));
    Term open = t.land(where, run.predicate);
    return run.finished ? t.lor(run.finished, open) : open;
  };
  Term constraints = t.boolean(true);
  auto constrain = [&](Term c) { constraints = t.land(constraints, c); };
  // Where each heap object is reachable from a root: with heap objects
  // pointing to others, the least fixpoint, so that a cycle or a chain of
  // lost objects is lost too (#764). A fresh reach and rank per object
  // with, for each object x,
  //   rooted(x) or some reach(y) and live(y) and y points to x => reach(x),
  //   reach(x) => rooted(x) or some reach(y) and ... and rank(y) < rank(x),
  // hold exactly for the objects a chain from a root reaches.
  // A positive leak query only needs a closed set containing the roots
  // and missing a live reportable node. Every such set includes all
  // reachable nodes. Conversely the reachable set itself witnesses any
  // leak, even a lost cycle. Only exact membership needs the reverse
  // implication with a strictly lower predecessor rank.
  const bool exact = query == LeakQuery::ExactReachability;
  llvm::DenseMap<uint64_t, Term> reach;
  auto rootedAt = [&](uint64_t x) {
    return predicate(graph.rooted.lookup(x));
  };
  if (!from.empty()) {
    llvm::SmallVector<uint64_t, 16> nodes;
    for (const auto &[x, ys] : from) {
      nodes.push_back(x);
      for (const auto &[y, cond] : ys)
        nodes.push_back(y);
    }
    llvm::sort(nodes);
    nodes.erase(std::unique(nodes.begin(), nodes.end()), nodes.end());
    unsigned bits = std::max(1u, llvm::Log2_64_Ceil(nodes.size() + 1));
    llvm::DenseMap<uint64_t, Term> rank;
    for (uint64_t x : nodes) {
      std::string n = std::to_string(fresh++);
      reach[x] = t.symbol("reach#" + n, s.mkBoolSort());
      if (exact)
        rank[x] = t.symbol("rank#" + n, s.mkBVSort(bits));
    }
    // Each predecessor contributes the same guarded liveness predicate
    // to every outgoing edge. Build it in first-use order.
    llvm::DenseMap<uint64_t, Term> live;
    for (uint64_t x : nodes) {
      Term some = rootedAt(x), lower = some;
      auto incoming = from.find(x);
      if (incoming != from.end())
        for (const auto &[y, cond] : incoming->second) {
          auto [it, inserted] = live.try_emplace(y);
          if (inserted)
            it->second = predicate(graph.live.lookup(y));
          Term step = t.land(reach[y], t.land(it->second, predicate(cond)));
          some = t.lor(some, step);
          if (exact)
            lower = t.lor(lower, t.land(step, t.ult(rank[y], rank[x])));
        }
      constrain(t.implies(some, reach[x]));
      if (exact)
        constrain(t.implies(reach[x], lower));
    }
  }
  Term any = t.boolean(false);
  for (const auto &[o, alive] : graph.lost) {
    Term where = reach.lookup(o);
    any = t.lor(any, t.land(predicate(alive), t.lnot(where ? where : rootedAt(o))));
  }
  return t.land(constraints, any);
}

Term Memory::expired(const State &st, Term p, std::vector<uint64_t> &locals) {
  return deadMatch(st, p, Kind::Stack, &locals);
}

void Memory::setLive(State &st, Term p, bool live, bool stackLifetime) {
  invalidateSCForwarding(st, p);
  Term obj = object(p);
  uint64_t through = st.deadThrough;
  bool read;
  auto ids = candidates(p, /*integers=*/true, &read);
  if (read)
    ids = candidates(p);
  for (uint64_t id : ids) {
    // Provenance markers neither raise the bound nor name heap objects.
    if (id >= objects.size())
      continue;
    through = std::max(through, id);
    if (!live)
      objects[id].everDead = true;
    if (!live && objects[id].kind == Kind::Stack) {
      markPossiblyFreed(id);
      if (stackLifetime) {
        expiredStack = true;
        expiredExposedStack |= objects[id].exposed;
      }
    }
    if (live || !reuseFreed || objects[id].kind != Kind::Heap)
      continue;
    Term chosen = t.eq(obj, t.bv(id, ObjBits));
    if (t.isFalse(chosen))
      continue;
    markPossiblyFreed(id);
    st.heapFreed = t.lor(st.heapFreed, t.land(chosen, objects[id].exists));
  }
  st.deadThrough = through;
  bool tracked = st.trackedDead == st.dead && (live || !read);
  st.dead = t.store(st.dead, obj, t.boolean(!live));
  st.trackedDead = tracked ? st.dead : Term();
}

void Memory::free(State &st, Term p) {
  // free(NULL) does nothing; object 0 stays live, the array constant.
  Term obj = object(p);
  if (const APInt *id = t.constant(obj); id && id->isZero())
    return;
  // An abstract invalid free can include stack candidates, but it cannot
  // end an automatic lifetime or create reusable stack storage. Keep the
  // existing dead-state abstraction without enabling physical stack reuse.
  setLive(st, p, false, false);
}

void Memory::markInitialisedObject(State &st, uint64_t o) {
  if (!trackInit)
    return;
  st.knownInit.eraseObject(o);
  st.initFlushed.eraseObject(o);
  st.objInit.set({o, 0}, t.boolean(true));
}

void Memory::markGarbage(State &st, Term p) {
  invalidateSCForwarding(st, p);
  std::optional<Key> k = key(p);
  if (trackGarbage && k && !st.separate.find({k->first, 0}))
    st.separate.set({k->first, 0},
                    {st.data, t.constArray(pointerSort(), t.bv(GarbageProvenance, ObjBits))});
}

void Memory::markUninitialised(State &st, Term p) {
  if (!trackInit)
    return;
  if (std::optional<Key> k = key(p)) {
    st.knownInit.eraseObject(k->first);
    st.initFlushed.eraseObject(k->first);
    st.objInit.set({k->first, 0}, t.boolean(false));
  }
}

void Memory::markInitialised(State &st, Term p) {
  if (!trackInit)
    return;
  if (std::optional<Key> k = key(p))
    markInitialisedObject(st, k->first);
}

void Memory::flushInitObject(State &st, uint64_t o) {
  if (!st.initFlushed.find({o, 0})) {
    if (const Term *def = st.objInit.find({o, 0}); def && *def != t.filledWith(st.init)) {
      Term prev = st.init, val = *def, objId = t.bv(o, ObjBits);
      st.init = t.lambda(s.mkArraySort(pointerSort(), s.mkBoolSort()),
                         "init#" + std::to_string(fresh++),
                         [this, objId, val, prev](const Term &j) {
                           Term in = t.eq(object(j), objId);
                           return t.isTrue(in) ? val : t.isFalse(in) ? t.select(prev, j)
                                                                   : t.ite(in, val, t.select(prev, j));
                         }, prev, [this, objId](const Term &j) {
                           return t.isFalse(t.eq(object(j), objId));
                         });
    }
    st.objInit.eraseObject(o);
    st.initFlushed.set({o, 0}, true);
  }
  st.knownInit.forObject(o, [&](Key k, const Term &v) {
    st.init = t.store(st.init, ptr(k), v);
  });
  st.knownInit.eraseObject(o);
}

void Memory::flushInitFor(State &st, Term p) {
  if (const APInt *obj = t.constant(object(p))) {
    flushInitObject(st, obj->getZExtValue());
    return;
  }
  std::set<uint64_t> objs;
  st.objInit.forEach([&](Key k, const Term &) { objs.insert(k.first); });
  st.knownInit.forEach([&](Key k, const Term &) { objs.insert(k.first); });
  for (uint64_t o : objs)
    flushInitObject(st, o);
}

// A symbolic offset cannot distinguish bytes of an untouched object.
static Term uniformInit(const State &st, Term obj, encode::Terms &t) {
  const APInt *id = t.constant(obj);
  if (!id)
    return {};
  uint64_t o = id->getZExtValue();
  if (st.knownInit.hasObject(o))
    return {};
  if (st.initFlushed.find({o, 0}))
    return t.filledWith(st.init);
  if (const Term *def = st.objInit.find({o, 0}))
    return *def;
  return {};
}

Term Memory::readInitByte(State &st, Term p) {
  if (!trackInit)
    return t.boolean(true);
  if (std::optional<Key> k = key(p)) {
    if (const Term *v = st.knownInit.find(*k))
      return *v;
    if (!st.initFlushed.find({k->first, 0})) {
      if (const Term *def = st.objInit.find({k->first, 0}))
        return *def;
      return t.boolean(true);
    }
    return t.select(st.init, p);
  }
  if (Term val = uniformInit(st, object(p), t))
    return val;
  flushInitFor(st, p);
  return t.select(st.init, p);
}

void Memory::writeInitBytes(State &st, Term p, uint64_t n, Term val) {
  if (!trackInit || !n)
    return;
  if (uniformInit(st, object(p), t) != val)
    storeInitBytes(st, p, n, [&](uint64_t) { return val; });
}

void Memory::storeInitBytes(State &st, Term p, uint64_t n, function_ref<Term(uint64_t)> byte) {
  if (std::optional<Key> k = key(p)) {
    uint64_t mask = ptrBits >= 64 ? ~uint64_t(0) : (uint64_t(1) << ptrBits) - 1;
    for (uint64_t i = 0; i < n; ++i)
      st.knownInit.set({k->first, (k->second + i) & mask}, byte(i));
    return;
  }
  flushInitFor(st, p);
  for (uint64_t i = 0; i < n; ++i)
    st.init = t.store(st.init, bytePtr(p, i), byte(i));
}

void Memory::writeInitRange(State &st, Term p, uint64_t n, Term val) {
  if (!trackInit || !n)
    return;
  if (std::optional<Key> k = key(p); k && k->second == 0 && k->first < objects.size())
    if (const APInt *sz = t.constant(objects[k->first].size); sz && *sz == n && t.isTrue(val)) {
      markInitialisedObject(st, k->first);
      return;
    }
  if (n < MinSeparate) {
    writeInitBytes(st, p, n, val);
    return;
  }
  initRange(st, p, t.bv(n, ptrBits), val);
}

void Memory::initRange(State &st, Term p, Term len, Term val, Term src) {
  if (!src && uniformInit(st, object(p), t) == val)
    return;
  flushInitFor(st, p);
  Term prev = st.init, obj = object(p), off = offset(p);
  auto inRange = [this, obj, off, len](Term j) {
    Term d = t.sub(offset(j), off);
    return std::pair{t.land(t.eq(object(j), obj), t.ult(d, len)), d};
  };
  // A copy reads the pre-write array even for overlapping ranges.
  st.init = t.lambda(s.mkArraySort(pointerSort(), s.mkBoolSort()),
                     "init#" + std::to_string(fresh++),
                     [this, inRange, src, val, prev](const Term &j) {
                       auto [in, d] = inRange(j);
                       if (t.isFalse(in))
                         return t.select(prev, j);
                       Term value = src ? t.select(prev, advance(src, d)) : val;
                       return t.isTrue(in) ? value : t.ite(in, value, t.select(prev, j));
                     }, prev, [this, inRange](const Term &j) {
                       return t.isFalse(inRange(j).first);
                     });
}

void Memory::copyInitBytes(State &st, Term dst, Term src, uint64_t n) {
  if (!trackInit || !n || dst == src)
    return;
  if (n < MinSeparate) {
    setInitBytes(st, dst, initBytes(st, src, n));
    return;
  }
  copyInitRange(st, dst, src, t.bv(n, ptrBits));
}

void Memory::copyInitRange(State &st, Term dst, Term src, Term len) {
  flushInitFor(st, src);
  initRange(st, dst, len, {}, src);
}

std::vector<Term> Memory::initBytes(State &st, Term p, uint64_t n) {
  std::vector<Term> vals;
  vals.reserve(n);
  for (uint64_t i = 0; i < n; ++i)
    vals.push_back(readInitByte(st, bytePtr(p, i)));
  return vals;
}

void Memory::setInitBytes(State &st, Term p, ArrayRef<Term> init) {
  if (trackInit)
    storeInitBytes(st, p, init.size(), [&](uint64_t i) { return init[i]; });
}

Term Memory::isInitialised(State &st, Term p, uint64_t n) {
  if (!trackInit || !n)
    return t.boolean(true);
  Term ok = t.boolean(true);
  for (uint64_t i = 0; i < n; ++i) {
    ok = t.land(ok, readInitByte(st, bytePtr(p, i)));
    if (t.isFalse(ok))
      return ok;
  }
  return ok;
}

void Memory::mergeInit(Term c, const State &a0, const State &b0, State &out) {
  if (!trackInit)
    return;
  if (a0.init == b0.init && a0.knownInit.same(b0.knownInit) &&
      a0.objInit.same(b0.objInit) && a0.initFlushed.same(b0.initFlushed)) {
    out.init = a0.init;
    out.knownInit = a0.knownInit;
    out.objInit = a0.objInit;
    out.initFlushed = a0.initFlushed;
    return;
  }
  State a = a0, b = b0;
  std::set<uint64_t> syncFlush;
  Trie<bool>::diff(a.initFlushed, b.initFlushed, [&](Key k, const bool *, const bool *) {
    syncFlush.insert(k.first);
  });
  for (uint64_t o : syncFlush) {
    flushInitObject(a, o);
    flushInitObject(b, o);
  }
  out.init = t.ite(c, a.init, b.init);
  out.initFlushed = a.initFlushed;
  out.objInit = a.objInit;
  Trie<Term>::diff(a.objInit, b.objInit, [&](Key k, const Term *x, const Term *y) {
    Term xa = x ? *x : t.boolean(true);
    Term yb = y ? *y : t.boolean(true);
    out.objInit.set(k, t.ite(c, xa, yb));
  });
  out.knownInit = a.knownInit;
  Trie<Term>::diff(a.knownInit, b.knownInit, [&](Key k, const Term *x, const Term *y) {
    Term xa = x ? *x : readInitByte(a, ptr(k));
    Term yb = y ? *y : readInitByte(b, ptr(k));
    out.knownInit.set(k, t.ite(c, xa, yb));
  });
}

// Past this many known bytes in a state, all go to the arrays. 1 MiB keeps
// known the bytes a loop writes at constant indices into a large array, so
// that a read at a constant index finds its byte instead of walking a chain
// of stores.
static const size_t MaxKnown = 1 << 20;
// Past this many bytes of an object that differ at a join, it goes to the
// arrays on both sides.
static const size_t MaxChoices = 1024;

std::optional<Memory::Key> Memory::key(Term p) const {
  const APInt *v = t.constant(p);
  if (!v)
    return std::nullopt;
  return Key{v->extractBitsAsZExtValue(ObjBits, ptrBits), v->extractBitsAsZExtValue(ptrBits, 0)};
}

Term Memory::ptr(const Key &k) {
  // One constant, not two and a concat: a flush builds one per byte.
  return t.bv((APInt(ObjBits + ptrBits, k.first) << ptrBits) | APInt(ObjBits + ptrBits, k.second));
}

void Memory::flushObject(State &st, uint64_t o) {
  uint64_t knownCount = st.known.objectSize(o);
  if (knownCount == 0)
    return;
  unsigned shift = shifts.lookup(o);
  unsigned elemBytes = 1u << shift;
  bool byOffset = owned.count(o);
  const APInt *size = o > 0 && o < objects.size() ? t.constant(objects[o].size) : nullptr;
  // When every byte of an object's constant size is in st.known, the prior
  // array is never read: use its dominant value or an exact compact function
  // of the index instead of a store chain over the nondet initial array.
  if (size && !size->isZero() && size->ule(MaxKnown) &&
      knownCount == size->getZExtValue() &&
      (size->getZExtValue() & (elemBytes - 1)) == 0 &&
      (st.separate.find({o, 0}) || size->getZExtValue() >= MinSeparate)) {
    uint64_t n = size->getZExtValue();
    std::vector<State::Cell> bytes;
    bytes.reserve(n);
    uint64_t expected = 0;
    bool allKnown = true;
    st.known.forObject(o, [&](Key k, const State::Cell &c) {
      if (!allKnown || k.second != expected) {
        allKnown = false;
        return;
      }
      bytes.push_back(c);
      ++expected;
    });
    if (allKnown && expected == n) {
      uint64_t numElems = n >> shift;
      std::vector<Term> elems;
      elems.reserve(numElems);
      for (uint64_t e = 0; e < numElems; ++e) {
        if (elemBytes == 1) {
          elems.push_back(bytes[e].data);
          continue;
        }
        uint64_t val = 0;
        bool allConst = true;
        for (unsigned j = 0; j < elemBytes; ++j) {
          if (const APInt *c = t.constant(bytes[(e << shift) + j].data))
            val |= c->getZExtValue() << (8 * j);
          else
            allConst = false;
        }
        if (allConst) {
          elems.push_back(t.bv(APInt(8 * elemBytes, val)));
        } else {
          Term elem = bytes[e << shift].data;
          for (unsigned j = 1; j < elemBytes; ++j)
            elem = t.concat(bytes[(e << shift) + j].data, elem);
          elems.push_back(elem);
        }
      }
      struct Run {
        uint64_t lo, hi;
        Term val;
      };
      std::vector<Run> runs;
      llvm::DenseMap<const void *, std::pair<Term, uint64_t>> counts;
      Term dom = elems[0];
      uint64_t domCount = 0;
      for (uint64_t e = 0; e < numElems; ++e) {
        auto &entry = counts[elems[e].id()];
        if (!entry.first)
          entry.first = elems[e];
        if (++entry.second > domCount) {
          domCount = entry.second;
          dom = elems[e];
        }
        if (!runs.empty() && runs.back().val == elems[e])
          runs.back().hi = e + 1;
        else
          runs.push_back({e, e + 1, elems[e]});
      }
      SMTSortRef indexSort = byOffset ? s.mkBVSort(ptrBits - shift) : pointerSort();
      unsigned idxWidth = byOffset ? ptrBits - shift : ptrBits;
      // Each boundary costs one comparison and one choice per symbolic
      // read. Count the final transition back to the default as well.
      uint64_t boundaries = runs.size() - 1 + (runs.back().val != dom);
      uint64_t otherElems = numElems - domCount;
      Term data;
      constexpr uint64_t MinLambdaElems = 8;
      encode::Terms::Def compact;
      if (byOffset && elemBytes <= 8 && numElems >= MinLambdaElems && domCount != numElems)
        compact = tableFunction(t, elems);
      if (compact) {
        // All elements have already been written: compress their exact values,
        // including modular wrap, without relying on a loop summary.
        data = t.lambda(
            s.mkArraySort(indexSort, s.mkBVSort(8u << shift)),
            "flush#" + std::to_string(fresh++),
            [this, compact = std::move(compact), dom, numElems](const Term &j) {
              return t.ite(t.ult(j, t.bv(APInt(j.width(), numElems))), compact(j), dom);
            });
      } else if (otherElems && 2 * boundaries <= otherElems) {
        // The sorted runs cover the entire table. Extend the last one
        // indefinitely if it is the default, or append a default leaf.
        if (runs.back().val != dom)
          runs.push_back({numElems, numElems, dom});
        data = t.lambda(
            s.mkArraySort(indexSort, s.mkBVSort(8u << shift)),
            "flush#" + std::to_string(fresh++),
            [this, byOffset, idxWidth, runs = std::move(runs)](const Term &j) {
              Term off = byOffset ? j : offset(j);
              auto lookup = [&](auto &&self, size_t lo, size_t hi) -> Term {
                if (hi - lo == 1)
                  return runs[lo].val;
                size_t mid = lo + (hi - lo) / 2;
                Term left = t.ult(off, t.bv(APInt(idxWidth, runs[mid].lo)));
                if (t.isTrue(left))
                  return self(self, lo, mid);
                if (t.isFalse(left))
                  return self(self, mid, hi);
                Term lower = self(self, lo, mid);
                return t.ite(left, lower, self(self, mid, hi));
              };
              return lookup(lookup, 0, runs.size());
            });
      } else {
        data = t.constArray(indexSort, dom);
        for (const Run &r : runs) {
          if (r.val == dom)
            continue;
          for (uint64_t e = r.lo; e < r.hi; ++e)
            data = t.store(data, byOffset ? t.bv(APInt(idxWidth, e)) : ptr({o, e << shift}), r.val);
        }
      }
      Term prov = t.bv(IntProvenance, ObjBits);
      if (!shift) {
        Term domProv = bytes[0].prov;
        uint64_t domProvCount = 0;
        llvm::DenseMap<const void *, std::pair<Term, uint64_t>> provCounts;
        for (uint64_t i = 0; i < n; ++i) {
          auto &entry = provCounts[bytes[i].prov.id()];
          if (!entry.first)
            entry.first = bytes[i].prov;
          if (++entry.second > domProvCount) {
            domProvCount = entry.second;
            domProv = bytes[i].prov;
          }
        }
        prov = t.constArray(indexSort, domProv);
        for (uint64_t i = 0; i < n; ++i)
          if (bytes[i].prov != domProv)
            prov = t.store(prov, byOffset ? t.bv(APInt(idxWidth, i)) : ptr({o, i}), bytes[i].prov);
      }
      st.separate.set({o, 0}, {data, prov});
      return;
    }
  }
  if (!shift) {
    // One lookup and one address buffer per object, not per byte: whether
    // the object has its own arrays cannot change while its bytes go there.
    const State::Cell *own = st.separate.find({o, 0});
    State::Cell arrays = own ? *own : State::Cell{st.data, st.prov};
    APInt base = APInt(ObjBits + ptrBits, o) << ptrBits, at = base;
    st.known.forObject(o, [&](Key k, const State::Cell &c) {
      at = base;
      at |= k.second;
      Term p = t.bv(at);
      arrays = storeOwn(o, arrays, p, c);
    });
    updateArrays(st, o, arrays);
    return;
  }
  // An element moves whole, as one store; its bytes not known are the
  // array's. Keys come in order, so an element's known bytes arrive
  // together and are gathered as they pass, and the stores chain on data,
  // which goes into separate once. The array is read only for the bytes not
  // known: an element written whole needs no read.
  std::optional<State::Cell> own; // looked up at the first known byte
  Term data;
  std::optional<uint64_t> at; // the offset of the element being gathered
  const State::Cell *bytes[8] = {};
  auto move = [&] {
    Term i = t.bv(APInt(ptrBits - shift, *at >> shift));
    // Assemble constant elements directly so flush does not intern
    // intermediate 16/24/...-bit concat constants.
    uint64_t val = 0;
    bool allConst = true;
    for (unsigned j = 0; j < elemBytes; ++j) {
      const APInt *c = bytes[j] ? t.constant(bytes[j]->data) : nullptr;
      if (c)
        val |= c->getZExtValue() << (8 * j);
      else
        allConst = false;
    }
    Term elem;
    if (allConst) {
      elem = t.bv(APInt(8 * elemBytes, val));
    } else {
      Term old;
      for (unsigned j = 0; j < elemBytes; ++j) {
        if (!bytes[j] && !old)
          old = t.select(data, i);
        Term byte = bytes[j] ? bytes[j]->data : t.extract(old, 8 * j + 7, 8 * j);
        elem = j ? t.concat(byte, elem) : byte;
      }
    }
    data = t.store(data, i, elem);
  };
  st.known.forObject(o, [&](Key k, const State::Cell &c) {
    uint64_t e = k.second >> shift << shift;
    if (!own) {
      own = *st.separate.find({o, 0});
      data = own->data;
    }
    if (at != e) {
      if (at)
        move();
      at = e;
      std::fill(std::begin(bytes), std::end(bytes), nullptr);
    }
    bytes[k.second - e] = &c;
  });
  if (at) {
    move();
    st.separate.set({o, 0}, {data, own->prov});
  }
}

void Memory::flush(State &st, uint64_t object) {
  if (!st.known.hasObject(object))
    return;
  partition(st, object);
  flushObject(st, object);
  st.known.eraseObject(object);
}

void Memory::trimKnown(State &st) {
  while (st.known.size() > MaxKnown)
    flush(st, *st.known.firstObject());
}

Term Memory::index(uint64_t object, Term at) {
  return owned.count(object) ? t.extract(offset(at), ptrBits - 1, shifts.lookup(object)) : at;
}

// Whether bytes nothing wrote of object o are garbage: those of a stack or
// heap object, or of a field partition of one. A static object's read as an
// integer's, as argv's entries past the modelled ones.
bool Memory::mayHoldGarbage(uint64_t o) const {
  if (auto it = fieldOwners.find(o); it != fieldOwners.end())
    o = it->second;
  return trackGarbage && objects[o].kind != Kind::Static && objects[o].kind != Kind::Code;
}

void Memory::own(State &st, Term p, unsigned bits) {
  invalidateSCForwarding(st, p);
  std::optional<Key> k = key(p);
  if (!k || k->first == 0)
    return;
  uint64_t o = k->first;
  unsigned shift = Log2_32(bits / 8);
  if (shift)
    shifts[o] = shift;
  SMTSortRef offsets = s.mkBVSort(ptrBits - shift);
  std::string n = std::to_string(o) + "#" + std::to_string(fresh++);
  State::Cell initial{t.symbol("object#" + n, s.mkArraySort(offsets, s.mkBVSort(bits))),
                      shift ? t.bv(IntProvenance, ObjBits)
                            : t.constArray(offsets, t.bv(mayHoldGarbage(o) ? GarbageProvenance
                                                                           : IntProvenance,
                                                         ObjBits))};
  owned[o] = initial;
  st.separate.set({o, 0}, initial);
}

void Memory::ownFields(State &st, Term p, uint64_t stride, const std::vector<Field> &fields) {
  invalidateSCForwarding(st, p);
  uint64_t root = key(p)->first;
  unsigned shift = Log2_64(stride);
  Term count = isPowerOf2_64(stride)
      ? t.lshr(objects[root].size, t.bv(shift, ptrBits))
      : t.udiv(objects[root].size, t.bv(stride, ptrBits));
  StructStorage storage{shift, stride, {}};
  for (const Field &field : fields) {
    uint64_t id = objects.size();
    Term size = t.mul(count, t.bv(field.bytes, ptrBits));
    // These are storage partitions, never allocations or program pointers.
    objects.push_back({t.bv(0, ptrBits), size, t.boolean(false), 1, false, true});
    if (allSizeRows)
      pinSize(id);
    Term at = ptr(t.bv(id, ObjBits), t.bv(0, ptrBits));
    fieldOwners[id] = root;
    own(st, at, field.pointer ? 8 : 8 * field.bytes);
    storage.fields.push_back({field, id});
  }
  fieldStorage[root] = std::move(storage);
}

// A strided range proves a common residue only when it does not wrap.
// Otherwise keep the remainder of the actual pointer-width byte offset.
Term Memory::fieldRemainder(Term off, uint64_t stride) {
  if (auto range = t.range(off); range &&
      (range->lo == range->hi || range->stride % stride == 0))
    return t.bv(range->lo % stride, ptrBits);
  return t.urem(off, t.bv(stride, ptrBits));
}

Term Memory::fieldPointer(Term p, unsigned bytes) {
  if (fieldStorage.empty())
    return p;
  const APInt *id = t.constant(object(p));
  if (!id)
    return p;
  auto it = fieldStorage.find(id->getZExtValue());
  if (it == fieldStorage.end())
    return p;
  Term off = offset(p);
  if (!isPowerOf2_64(it->second.stride)) {
    Term divisor = t.bv(it->second.stride, ptrBits);
    const APInt *r = t.constant(fieldRemainder(off, it->second.stride));
    if (!r)
      return p;
    uint64_t residue = r->getZExtValue();
    for (const FieldStorage &storage : it->second.fields) {
      const Field &f = storage.field;
      if (residue >= f.offset && residue - f.offset + bytes <= f.bytes) {
        Term index = t.udiv(t.sub(off, t.bv(residue, ptrBits)), divisor);
        Term mapped = t.add(t.mul(index, t.bv(f.bytes, ptrBits)),
                            t.bv(residue - f.offset, ptrBits));
        return ptr(t.bv(storage.object, ObjBits), mapped);
      }
    }
    return p;
  }
  for (const FieldStorage &storage : it->second.fields) {
    const Field &f = storage.field;
    for (unsigned delta = 0; delta + bytes <= f.bytes; ++delta) {
      Term relative = t.sub(off, t.bv(f.offset + delta, ptrBits));
      const APInt *low = t.constant(t.extract(relative, it->second.shift - 1, 0));
      if (!low || !low->isZero())
        continue;
      Term i = t.lshr(relative, t.bv(it->second.shift, ptrBits));
      Term mapped = t.add(t.mul(i, t.bv(f.bytes, ptrBits)), t.bv(delta, ptrBits));
      return ptr(t.bv(storage.object, ObjBits), mapped);
    }
  }
  return p;
}

// The bits of byte at within its element: (offset mod bytes) * 8, n bits wide.
static Term byteShift(encode::Terms &t, Term off, unsigned shift, unsigned n) {
  return t.shl(t.zext(t.extract(off, shift - 1, 0), n - shift), t.bv(3, n));
}

State::Cell Memory::readOwn(uint64_t object, const State::Cell &own, Term at,
                            ReadPart part) {
  Term i = index(object, at);
  unsigned shift = shifts.lookup(object);
  if (part == ReadPart::Provenance)
    return {{}, shift ? own.prov : t.select(own.prov, i)};
  bool withProvenance = part == ReadPart::Both;
  if (!shift) {
    const APInt *c = t.constant(i);
    auto lookup = [&](const TableBytes &table) {
      Key k = i.width() == ptrBits ? Key{0, c->getZExtValue()} : *key(i);
      if (const auto *cell = table.bytes.find(k))
        return cell->data;
      return table.fill;
    };
    Term elem;
    if (c && !tableByteCache.empty()) {
      auto it = tableByteCache.find(own.data.id());
      if (it != tableByteCache.end())
        elem = lookup(it->second);
    }
    if (!elem) {
      elem = t.select(own.data, i);
      // Only index a long concrete store chain once the bounded walk leaves
      // a select. Key it by the original array so later reads skip the walk.
      Term array, j, below, atIndex, value;
      if (c && t.selected(elem, array, j) && j == i && t.stored(array, below, atIndex, value) &&
          t.constant(atIndex)) {
        Term byte = lookup(tableBytes(own.data));
        // The walk can skip a provably disjoint symbolic store. The index
        // stops there, so keep the residual lookup for that case.
        if (!byte && array != own.data)
          byte = lookup(tableBytes(array));
        if (byte)
          elem = byte;
      }
    }
    return {elem, withProvenance ? t.select(own.prov, i) : Term()};
  }
  Term elem = t.select(own.data, i);
  if (const APInt *j = t.constant(t.extract(offset(at), shift - 1, 0))) {
    unsigned lo = 8 * j->getZExtValue();
    return {t.extract(elem, lo + 7, lo), own.prov};
  }
  unsigned n = elem.width();
  return {t.extract(t.lshr(elem, byteShift(t, offset(at), shift, n)), 7, 0), own.prov};
}

State::Cell Memory::storeOwn(uint64_t object, const State::Cell &own, Term at,
                             const State::Cell &c) {
  Term i = index(object, at);
  unsigned shift = shifts.lookup(object);
  if (!shift)
    return {t.store(own.data, i, c.data), t.store(own.prov, i, c.prov)};
  // Read, mask and write the element back. The byte's provenance goes: a
  // pointer stored here through an unknown pointer reads back as one made
  // from an integer.
  Term elem = t.select(own.data, i);
  unsigned n = elem.width();
  if (const APInt *j = t.constant(t.extract(offset(at), shift - 1, 0))) {
    unsigned lo = 8 * j->getZExtValue();
    Term updated = c.data;
    if (lo > 0)
      updated = t.concat(updated, t.extract(elem, lo - 1, 0));
    if (lo + 8 < n)
      updated = t.concat(t.extract(elem, n - 1, lo + 8), updated);
    return {t.store(own.data, i, updated), own.prov};
  }
  Term sh = byteShift(t, offset(at), shift, n);
  Term kept = t.bvand(elem, t.bvnot(t.shl(t.bv(0xff, n), sh)));
  return {t.store(own.data, i, t.bvor(kept, t.shl(t.zext(c.data, n - 8), sh))), own.prov};
}

bool Memory::canSummariseFields(Term first, uint64_t stride, Term count, unsigned bytes) {
  const StructStorage *storage = nonPowerFields(first);
  if (!storage)
    return true;
  // A wrapped source offset can reach a different column even when the
  // recurrence's stride is a multiple of the layout stride.
  Term mapped = fieldPointer(first, bytes);
  if (stride % storage->stride || mapped == first || ptrBits > 64)
    return false;
  // Summaries replace whole column elements, so partial stores cannot use them.
  uint64_t child = t.constant(object(mapped))->getZExtValue();
  for (const FieldStorage &field : storage->fields)
    if (field.object == child && field.field.bytes != bytes)
      return false;
  auto start = t.range(offset(first)), trips = t.range(count);
  if (!start || !trips)
    return false;
  if (!trips->hi)
    return true;
  using U = unsigned __int128;
  return U(start->hi) + U(trips->hi - 1) * stride + bytes <= (U(1) << ptrBits);
}

void Memory::summarise(State &st, Term first, uint64_t stride, Type *ty, Term count,
                       Iteration iteration, ProvenanceWrites provenance, Touched touched,
                       bool address) {
  addressStored |= address;
  st.predicateCounts.clear();
  invalidateSCForwarding(st, first);
  Term mapped = fieldPointer(first, storeBits(dl, ty) / 8);
  if (mapped == first && fieldStorage.count(t.constant(object(first))->getZExtValue()))
    throw Unsupported("field array loop summary with an unresolved offset");
  if (mapped != first) {
    uint64_t root = t.constant(object(first))->getZExtValue();
    uint64_t child = t.constant(object(mapped))->getZExtValue();
    const StructStorage &storage = fieldStorage.find(root)->second;
    for (const FieldStorage &field : storage.fields)
      if (field.object == child) {
        assert(stride % storage.stride == 0);
        stride = (stride / storage.stride) * field.field.bytes;
        break;
      }
    first = mapped;
  }
  uint64_t o = t.constant(object(first))->getZExtValue();
  flush(st, o);
  State::Cell below = partition(st, o);
  bool byOffset = owned.count(o);
  // An object of elements (#118) is read and written only as whole values
  // of ty, at multiples of their size: an element is a value or none.
  unsigned shift = byOffset ? shifts.lookup(o) : 0, bits = storeBits(dl, ty);
  assert((!shift || bits == 8u << shift) && "the loop's store is an access of an element");
  Term start = offset(first), objectId = t.bv(o, ObjBits),
       intProv = t.bv(address ? AddressProvenance : IntProvenance, ObjBits);
  auto offsetOf = [=, this](const Term &j) {
    return !byOffset ? offset(j) : shift ? t.concat(j, t.bv(0, shift)) : j;
  };
  // Whether the loop wrote none of the elements at the offsets j may take,
  // as Terms::range gives them: below the first, past the last, or between
  // two, the same distance from an element each time.
  const APInt *from = t.constant(start), *iterations = t.constant(count);
  auto misses = [=, this](const Term &j) {
    using U = unsigned __int128;
    std::optional<encode::Terms::Range> v;
    if (!byOffset && t.isFalse(t.eq(object(j), objectId)))
      return true;
    if (!from || !iterations || iterations->isZero() || !(v = t.range(offsetOf(j))))
      return false;
    U lo = from->getZExtValue(), end = lo + U(stride) * (iterations->getZExtValue() - 1) + bits / 8;
    return end <= U(1) << ptrBits &&
           (v->hi < lo || v->lo >= end ||
            (v->stride % stride == 0 && (v->lo + U(stride) - lo % stride) % stride >= bits / 8));
  };
  // The element at index j of the arrays: whether the loop wrote it, and
  // what, unless j is in another object.
  auto at = [=, this](const Term &j, bool needValue = true) -> std::pair<Term, Term> {
    Term in = byOffset ? t.boolean(true) : t.eq(object(j), objectId);
    if (t.isFalse(in))
      return {in, {}};
    Term off = offsetOf(j);
    Term d = t.sub(off, start), n, b;
    if (isPowerOf2_64(stride)) {
      n = t.lshr(d, t.bv(Log2_64(stride), ptrBits));
      b = t.bvand(d, t.bv(stride - 1, ptrBits));
    } else {
      n = t.udiv(d, t.bv(stride, ptrBits));
      b = t.urem(d, t.bv(stride, ptrBits));
    }
    in = t.land(in, t.land(t.ult(n, count), t.ult(b, t.bv(bits / 8, ptrBits))));
    if (t.isFalse(in))
      return {in, {}};
    // Integer self-copies preserve the data but still write integer provenance.
    if (!needValue && provenance == ProvenanceWrites::All)
      return {in, {}};
    if (!needValue && touched)
      return {t.land(in, touched(n)), {}};
    auto [stored, v] = iteration(n);
    if (provenance == ProvenanceWrites::PreserveFirst && !needValue)
      in = t.land(in, t.lnot(t.eq(n, t.bv(0, ptrBits))));
    in = t.land(in, stored);
    if (t.isFalse(in) || !needValue)
      return {in, {}};
    if (ty->isIntegerTy(1))
      v = t.ite(v, t.bv(1, 8), t.bv(0, 8));
    else if (v.width() < bits)
      v = t.zext(v, bits - v.width());
    if (shift)
      return {in, v};
    Term r = t.extract(v, 7, 0);
    for (unsigned i = 1; i < bits / 8; ++i)
      r = t.ite(t.eq(b, t.bv(i, ptrBits)), t.extract(v, 8 * i + 7, 8 * i), r);
    return {in, r};
  };
  SMTSortRef index = !byOffset ? pointerSort() : s.mkBVSort(ptrBits - shift);
  std::string n = std::to_string(fresh++);
  State::Cell after{t.lambda(s.mkArraySort(index, s.mkBVSort(8u << shift)), "summary#" + n,
                             [=, this](const Term &j) {
                               auto [in, v] = at(j);
                               if (t.isTrue(in))
                                 return v;
                               Term old = t.select(below.data, j);
                               return t.isFalse(in) ? old : t.ite(in, v, old);
                             },
                             below.data, misses),
                    below.prov};
  // An object of elements has no provenance array: it holds no pointer.
  // When below.prov already holds only intProv, writing integers keeps
  // it that constant array instead of wrapping it in a lambda.
  if (!shift && t.filledWith(below.prov) != intProv) {
    after.prov = t.lambda(s.mkArraySort(index, s.mkBVSort(ObjBits)), "summary_provenance#" + n,
                          [=, this](const Term &j) {
                            Term in = at(j, false).first;
                            if (t.isTrue(in))
                              return intProv;
                            Term old = t.select(below.prov, j);
                            return t.isFalse(in) || old == intProv ? old : t.ite(in, intProv, old);
                          },
                          below.prov, misses);
    // The pointers it may hold, and that it may hold an address.
    provenanceEdges(after.prov) = {after.prov, {{below.prov, std::nullopt, byOffset}}, {}};
    if (address)
      provenanceEdges(after.prov).edges.push_back({t.constArray(index, intProv), o, byOffset, o});
  }
  updateArrays(st, o, after);
}

bool Memory::prefixObject(State &st, Term p, unsigned bytes) {
  auto k = key(p);
  if (!k || !k->first || k->first >= objects.size() || k->second || fieldStorage.count(k->first))
    return false;
  unsigned shift = shifts.lookup(k->first);
  if (shift && bytes != (1u << shift))
    return false;
  partition(st, k->first);
  return st.separate.find({k->first, 0});
}

Term Memory::prefixData(State &st, State &expected, Term p, Term checkOffset) {
  uint64_t o = key(p)->first;
  flush(st, o);
  flush(expected, o);
  auto actual = partition(st, o);
  Term data = partition(expected, o).data;
  if (checkOffset) {
    Term i = index(o, ptr(object(p), checkOffset));
    return t.eq(t.select(actual.data, i), t.select(data, i));
  }
  assert(st.separate.find({o, 0}));
  actual.data = data;
  updateArrays(st, o, actual);
  return {};
}

void Memory::beginSCForwarding(State &st) {
  auto marked = std::make_shared<State::SCForwarding>(objects.size(), true);
  marked->reset(0);
  st.scForwardable = std::move(marked);
}

void Memory::invalidateSCForwarding(State &st, Term p) {
  if (!st.scForwardable) return;
  const APInt *id = t.constant(object(p));
  if (!id) {
    st.scForwardable.reset(); // An unresolved write may touch any marked object.
  } else if (id->getZExtValue() < st.scForwardable->size() &&
             st.scForwardable->test(id->getZExtValue())) {
    // Preserve marks on sibling paths. A straight-line prefix owns its
    // snapshot exclusively after the first write.
    if (st.scForwardable.use_count() != 1)
      st.scForwardable = std::make_shared<State::SCForwarding>(*st.scForwardable);
    st.scForwardable->reset(id->getZExtValue());
  }
}

bool Memory::scForwarding(const State &st, Term p) {
  const APInt *id = t.constant(object(p));
  return id && st.scForwardable && id->getZExtValue() < st.scForwardable->size() &&
         st.scForwardable->test(id->getZExtValue());
}

static std::shared_ptr<State::SCForwarding> intersectSCForwarding(
    const State &a, const State &b) {
  if (a.scForwardable == b.scForwardable) return a.scForwardable;
  if (!a.scForwardable || !b.scForwardable) return {};
  auto marked = std::make_shared<State::SCForwarding>(*a.scForwardable);
  *marked &= *b.scForwardable;
  return marked;
}

void Memory::noteWrite(State &st, Term p) {
  invalidateSCForwarding(st, p);
  if (!t.constant(object(p)))
    for (uint64_t o : candidates(p))
      unresolvedWrites.insert(o);
}

void Memory::updateArrays(State &st, uint64_t object, const State::Cell &arrays) {
  if (st.separate.find({object, 0}))
    st.separate.set({object, 0}, arrays);
  else
    st.data = arrays.data, st.prov = arrays.prov;
}

State::Cell Memory::partition(State &st, uint64_t object) {
  if (const State::Cell *own = st.separate.find({object, 0}))
    return *own;
  auto initial = owned.find(object);
  // A symbolic write would duplicate its store chain in every new cell.
  // Keep its possible destinations shared. A later symbolic write still
  // dispatches to partitions created before it became a candidate.
  if (initial == owned.end() && unresolvedWrites.count(object))
    return {st.data, st.prov};
  State::Cell arrays = initial == owned.end() ? State::Cell{st.data, st.prov}
                                             : initial->second;
  // Mixing unrelated objects makes every later read inherit their stored
  // arithmetic and lambda preservation equations. The existing partition
  // joins and symbolic-pointer dispatch keep those objects independent.
  st.separate.set({object, 0}, arrays);
  return arrays;
}

void Memory::storeArrays(State &st, uint64_t object, Term at, const State::Cell &c) {
  State::Cell arrays = partition(st, object);
  updateArrays(st, object, storeOwn(object, arrays, at, c));
}

State::Cell Memory::readArrays(const State &st, Term at, ReadPart part, bool projected,
                              ReadDispatch *dispatch) {
  bool withData = part != ReadPart::Provenance;
  bool withProvenance = part != ReadPart::Data;
  if (!projected && nonPowerFields(at))
    return readByte(st, at, withProvenance);
  Term mapped = projected ? at : fieldPointer(at);
  if (mapped != at)
    return readByte(st, mapped, withProvenance);
  auto shared = [&] {
    return State::Cell{withData ? t.select(st.data, at) : Term(),
                       withProvenance ? t.select(st.prov, at) : Term()};
  };
  Term objTerm = object(at);
  if (const APInt *obj = t.constant(objTerm)) {
    if (const State::Cell *own = st.separate.find({obj->getZExtValue(), 0}))
      return readOwn(obj->getZExtValue(), *own, at, part);
    return shared();
  }
  // A dispatch is local to a single read from an unchanged state.
  if (dispatch && dispatch->selector == objTerm && (!withData || dispatch->arrays.data) &&
      (!withProvenance || dispatch->arrays.prov))
    return readOwn(dispatch->object, dispatch->arrays, at, part);
  auto objs = candidates(at);
  bool allSeparate = !objs.empty();
  llvm::SmallVector<std::pair<uint64_t, const State::Cell *>, 4> sep;
  for (uint64_t o : objs) {
    if (const State::Cell *own = st.separate.find({o, 0}))
      sep.push_back({o, own});
    else
      allSeparate = false;
  }
  // Select the arrays once, then project each byte. Whole-pointer
  // partitions can share the backing arrays. Owned partitions require
  // the same element width and offset index on every arm.
  auto compatible = [&] {
    bool local = owned.count(sep.front().first);
    if (local && !allSeparate)
      return false;
    unsigned shift = shifts.lookup(sep.front().first);
    return llvm::all_of(sep, [&](const auto &entry) {
      return owned.count(entry.first) == local && shifts.lookup(entry.first) == shift;
    });
  };
  if (!sep.empty() && compatible()) {
    // A guarded write followed by dispatch on the same selector puts the
    // same stores on each chosen arm. Factor their common suffix out of
    // the choice so select can forward those bytes directly.
    auto choose = [&](Term State::Cell::*member, Term shared) {
      struct Arm { Term guard, array, original, below; };
      SmallVector<Arm, 4> arms;
      if (!allSeparate)
        arms.push_back({{}, shared, {}, {}});
      // Unexplained selectors include object zero. Keep the first
      // partition's default in that case, even if zero is separate.
      bool guarded = allSeparate && sep.front().first != 0;
      for (auto [o, own] : sep) {
        Term is = t.eq(objTerm, t.bv(o, ObjBits));
        Term array = own->*member, guard, yes, no;
        if (guarded && t.choice(array, guard, yes, no) && guard == is)
          arms.push_back({is, yes, no, {}});
        else {
          guarded = false;
          arms.push_back({is, array, {}, {}});
        }
      }
      SmallVector<std::pair<Term, Term>, 8> stores;
      // Stop at the old arrays, even when they share a long store chain.
      while (guarded && arms.size() > 1) {
        Term index, value;
        if (!llvm::all_of(arms, [&](Arm &arm) {
              Term at, v;
              if (arm.array == arm.original || !t.stored(arm.array, arm.below, at, v))
                return false;
              if (!index) {
                index = at;
                value = v;
              }
              return at == index && v == value;
            }))
          break;
        stores.emplace_back(index, value);
        for (auto &arm : arms)
          arm.array = arm.below;
      }
      Term result = arms.front().array;
      for (const Arm &arm : ArrayRef(arms).drop_front())
        result = t.ite(arm.guard, arm.array, result);
      for (auto [index, value] : llvm::reverse(stores))
        result = t.store(result, index, value);
      return result;
    };
    Term data = withData ? choose(&State::Cell::data, st.data) : Term();
    Term prov = withProvenance ? choose(&State::Cell::prov, st.prov) : Term();
    uint64_t representative = sep.front().first;
    if (dispatch)
      *dispatch = {objTerm, representative, {data, prov}};
    return readOwn(representative, {data, prov}, at, part);
  }
  State::Cell r;
  if (!allSeparate)
    r = shared();
  for (const auto &[o, own] : sep) {
    Term is = t.eq(objTerm, t.bv(o, ObjBits));
    if (t.isFalse(is))
      continue;
    State::Cell b = readOwn(o, *own, at, part);
    if (t.isTrue(is))
      return b;
    if (!r.data && !r.prov)
      r = b;
    else
      r = {withData ? t.ite(is, b.data, r.data) : Term(),
           withProvenance ? t.ite(is, b.prov, r.prov) : Term()};
  }
  if (!r.data && !r.prov)
    r = shared();
  return r;
}

std::optional<uint64_t> Memory::element(Term p, Type *ty) {
  Term c, x, y;
  const APInt *obj = t.constant(object(p));
  if (!obj || key(p) || t.split(p, c, x, y))
    return std::nullopt;
  auto it = shifts.find(obj->getZExtValue());
  if (it == shifts.end() || !ty->isIntegerTy(8u << it->second))
    return std::nullopt;
  return obj->getZExtValue();
}

CellMap Memory::mergeSeparate(Term c, const State &a, const State &b) {
  if (a.separate.same(b.separate))
    return a.separate;
  // An object separate on one side only reads the other side's shared
  // arrays, which hold its bytes there under the same index; one given
  // arrays by own() on a path that has not created it yet, its initial ones.
  auto fallback = [this](const State &st, uint64_t o) {
    auto it = owned.find(o);
    return it != owned.end() ? it->second : State::Cell{st.data, st.prov};
  };
  CellMap r = a.separate;
  CellMap::diff(a.separate, b.separate,
                [&](Key k, const State::Cell *x, const State::Cell *y) {
                  State::Cell xa = x ? *x : fallback(a, k.first);
                  State::Cell yb = y ? *y : fallback(b, k.first);
                  r.set(k, {t.ite(c, xa.data, yb.data), t.ite(c, xa.prov, yb.prov)});
                });
  return r;
}

void Memory::prepare(State &st, Term p) {
  if (st.known.size() == 0)
    return;
  Term c, x, y;
  if (key(p) || t.split(p, c, x, y))
    return;
  for (uint64_t o : candidates(p)) {
    flush(st, o);
    if (auto it = fieldStorage.find(o); it != fieldStorage.end() &&
        !isPowerOf2_64(it->second.stride))
      for (const FieldStorage &field : it->second.fields)
        flush(st, field.object);
  }
}

Memory::ProvEntry &Memory::provenanceEdges(Term array) {
  // A new explanation for a previously queried leaf can change every
  // summary above it. Fresh, unseen lambdas leave those summaries valid.
  if (candidateLeaves.contains(array.id())) {
    candidateLeaves.clear();
    for (auto &memo : arrayCandidates)
      memo.clear();
    for (auto &memo : pointerCandidates)
      memo.clear();
  }
  return provBelow[array.id()];
}

void Memory::collectCandidates(ArrayRef<Term> roots, bool integers, bool arrayRoot,
                               CandidateSet &result, ReadGroup *group) {
  llvm::SmallVector<Term, 8> work;
  llvm::SmallVector<Term, 8> arrayWork;
  llvm::SmallPtrSet<const void *, 16> seen;
  llvm::SmallVector<Term, 4> pending;
  if (arrayRoot)
    arrayWork.append(roots.begin(), roots.end());
  else
    work.append(roots.begin(), roots.end());
  while (!work.empty() || !arrayWork.empty()) {
    Term e, c, x, y;
    if (!arrayWork.empty()) {
      e = arrayWork.pop_back_val();
      if (!seen.insert(e.id()).second)
        continue;
      auto &memo = arrayCandidates[integers];
      auto cached = memo.find(e.id());
      if (cached == memo.end() && !arrayRoot) {
        pending.push_back(e);
        continue;
      }
      if (cached != memo.end()) {
        result.ids.append(cached->second->ids);
        result.fromMemory |= cached->second->fromMemory;
        continue;
      }
      // Follow the possible values of a provenance read, independent of
      // its index. Explained lambdas can name private objects, so neither
      // a lambda leaf nor a long explained DAG may use the exposed-only
      // fallback. The visited set bounds traversal without dropping IDs.
      if (Term value = t.filledWith(e)) {
        work.push_back(value);
      } else if (t.stored(e, x, c, y)) {
        // Walk a chain of constant-value stores down to a cached base and
        // memoize each intermediate store node bottom-up to avoid O(M^2)
        // re-traversal across successive array versions.
        llvm::SmallVector<std::pair<Term, uint64_t>, 8> chain;
        Term cur = e, nextA, nextI, nextV;
        while (t.stored(cur, nextA, nextI, nextV)) {
          const APInt *valId = t.constant(nextV);
          if (!valId || (!integers && fromInteger.count(nextV.id())))
            break;
          chain.emplace_back(cur, valId->getZExtValue());
          cur = nextA;
          if (memo.count(cur.id()) || seen.contains(cur.id()))
            break;
        }
        if (chain.size() > 1) {
          // Reserve a slot for the complete root. Repeated byte stores
          // of one pointer can share the same immutable set of object IDs.
          if (auto baseIt = memo.find(cur.id());
              baseIt != memo.end() && chain.size() < CandidateCacheSize - memo.size()) {
            auto running = baseIt->second;
            for (size_t i = chain.size(); i-- > 0;) {
              uint64_t id = chain[i].second;
              auto pos = llvm::lower_bound(running->ids, id);
              if (pos == running->ids.end() || *pos != id) {
                auto next = std::make_shared<CandidateSet>(*running);
                next->ids.insert(next->ids.begin() + (pos - running->ids.begin()), id);
                running = std::move(next);
              }
              memo.try_emplace(chain[i].first.id(), running);
            }
            result.ids.append(running->ids);
            result.fromMemory |= running->fromMemory;
            continue;
          }
          // A missing summary (or a full cache) leaves the whole prefix
          // to this traversal. Collect its constant IDs directly and resume
          // at the first unprocessed array. Advancing only one store here
          // would rescan every suffix of a long uncached chain.
          for (const auto &[array, id] : chain) {
            seen.insert(array.id());
            result.ids.push_back(id);
          }
          arrayWork.push_back(cur);
          continue;
        }
        arrayWork.push_back(x);
        work.push_back(y);
      } else if (t.choice(e, c, x, y)) {
        arrayWork.push_back(x);
        arrayWork.push_back(y);
      } else {
        candidateLeaves.insert(e.id());
        auto it = provBelow.find(e.id());
        if (it == provBelow.end()) {
          result.fromMemory = true;
          continue;
        }
        // The summaries include every pointer the lambda may contain.
        // Ignoring copy-source/destination filters is conservative for a
        // query independent of the selected index.
        for (const ProvEdge &edge : it->second.edges)
          arrayWork.push_back(edge.array);
        for (const ProvCopy &cp : it->second.copies)
          for (const ProvEdge &src : cp.sources)
            arrayWork.push_back(src.array);
        if (it->second.allObjectsUpTo > 0) {
          for (uint64_t id = 0; id < it->second.allObjectsUpTo; ++id)
            if (!fieldOwners.count(id))
              result.ids.push_back(id);
        }
      }
      continue;
    }
    e = work.back();
    work.pop_back();
    // A choice of pointers whose sides are not constant keeps its object
    // inside, out of reach of object(): split the pointer first. A pointer
    // fromAddress made is often such a choice of the exposed objects its
    // address may fall in, so whether it is one is asked before splitting.
    if (e.width() != ObjBits) {
      if (!integers && fromInteger.count(object(e).id()))
        continue;
      if (!t.choice(e, c, x, y))
        e = object(e);
    }
    if (!integers && fromInteger.count(e.id()))
      continue;
    if (const APInt *id = t.constant(e)) {
      result.ids.push_back(id->getZExtValue());
    } else if (auto it = headerTags.find(e.id()); it != headerTags.end()) {
      // Many stores can share a selector naming thousands of objects.
      // Expand its targets only once per traversal, like a pointer choice.
      if (!seen.insert(e.id()).second)
        continue;
      for (uint64_t id = 0; id < it->second.limit; ++id)
        if (!fieldOwners.count(id))
          result.ids.push_back(id);
    } else if (auto it = pointerCandidates[integers].find(e.id());
               it != pointerCandidates[integers].end()) {
      if (!seen.insert(e.id()).second)
        continue;
      result.ids.append(it->second.ids);
      result.fromMemory |= it->second.fromMemory;
    } else if (t.projectedChoice(e, c, x, y)) {
      // Object IDs may be extracts of nested pointer choices. They still
      // name private objects; do not fall back to exposed objects only.
      if (seen.insert(e.id()).second) {
        work.push_back(x);
        work.push_back(y);
      }
    } else if (t.selected(e, x, y)) {
      arrayWork.push_back(x);
    } else {
      result.fromMemory = true;
    }
  }
  if (pending.empty())
    return;
  auto summarize = [&](ArrayRef<Term> arrays, CandidateSet &below) {
    collectCandidates(arrays, integers, true, below);
    llvm::sort(below.ids);
    below.ids.erase(std::unique(below.ids.begin(), below.ids.end()), below.ids.end());
  };
  // A scalar choice can read several arrays sharing the same history.
  // Visit their union once. Only the scalar (or the exact group of
  // sources across successive bytes) may cache that union.
  if (pending.size() > 1) {
    if (!group) {
      collectCandidates(pending, integers, true, result);
      return;
    }
    if (group->arrays != pending) {
      group->arrays = std::move(pending);
      group->targets = {};
      summarize(group->arrays, group->targets);
    }
    result.ids.append(group->targets.ids);
    result.fromMemory |= group->targets.fromMemory;
    return;
  }
  auto &memo = arrayCandidates[integers];
  Term e = pending.front();
  auto cached = memo.find(e.id());
  if (cached == memo.end()) {
    if (memo.size() >= CandidateCacheSize)
      memo.clear();
    auto below = std::make_shared<CandidateSet>();
    summarize(e, *below);
    cached = memo.try_emplace(e.id(), std::move(below)).first;
  }
  result.ids.append(cached->second->ids);
  result.fromMemory |= cached->second->fromMemory;
}

llvm::SmallVector<uint64_t, 4> Memory::candidates(Term p, bool integers, bool *read,
                                                 ReadGroup *group) {
  // Match collectCandidates: only a pointer choice needs both arms.
  // Bytes at different offsets otherwise share the object selector.
  if (p.width() != ObjBits) {
    Term c, x, y;
    if (!t.choice(p, c, x, y))
      p = object(p);
  }
  if (const APInt *id = t.constant(p)) {
    if (read)
      *read = false;
    if (!integers && fromInteger.count(p.id()))
      return {};
    return {id->getZExtValue()};
  }
  auto &pmemo = pointerCandidates[integers];
  auto cached = pmemo.find(p.id());
  if (cached == pmemo.end()) {
    if (pmemo.size() >= CandidateCacheSize)
      pmemo.clear();
    CandidateSet below;
    collectCandidates(p, integers, false, below, group);
    llvm::sort(below.ids);
    below.ids.erase(std::unique(below.ids.begin(), below.ids.end()), below.ids.end());
    cached = pmemo.try_emplace(p.id(), std::move(below)).first;
  }
  const CandidateSet &res = cached->second;
  if (read) {
    *read = res.fromMemory;
    return {res.ids.begin(), res.ids.end()};
  }
  if (!res.fromMemory)
    return {res.ids.begin(), res.ids.end()};
  SmallVector<uint64_t, 4> out;
  out.reserve(res.ids.size() + exposedObjects.size());
  std::set_union(res.ids.begin(), res.ids.end(),
                 exposedObjects.begin(), exposedObjects.end(),
                 std::back_inserter(out));
  return out;
}

int Memory::side(const Term &c, bool useFacts) {
  if (context) {
    if (t.entails(context, c))
      return 1;
    if (t.entailsNot(context, c))
      return 0;
  }
  // Only callers whose decisions stay on this path may use encoder facts.
  return useFacts && decideCondition ? decideCondition(c) : -1;
}

// Compute the symbolic row before reading the backing byte. Visit only
// fields whose columns can contain this residue, in storage order.
void Memory::visitFields(const StructStorage &storage, Term at,
                         function_ref<void(Term, Term)> visit) {
  Term off = offset(at), divisor = t.bv(storage.stride, ptrBits);
  Term residue = fieldRemainder(off, storage.stride);
  Term index = t.udiv(t.sub(off, residue), divisor);
  for (const FieldStorage &field : storage.fields) {
    Term delta = t.sub(residue, t.bv(field.field.offset, ptrBits));
    Term within = t.ult(delta, t.bv(field.field.bytes, ptrBits));
    if (t.isFalse(within))
      continue;
    Term mapped = ptr(t.bv(field.object, ObjBits),
                      t.add(t.mul(index, t.bv(field.field.bytes, ptrBits)), delta));
    visit(mapped, within);
  }
}

const Memory::StructStorage *Memory::nonPowerFields(Term p) {
  const APInt *id = t.constant(object(p));
  if (!id)
    return nullptr;
  auto it = fieldStorage.find(id->getZExtValue());
  return it != fieldStorage.end() && !isPowerOf2_64(it->second.stride) ? &it->second : nullptr;
}

State::Cell Memory::readByte(const State &st, Term at, bool withProvenance, bool projected,
                            ReadDispatch *dispatch) {
  if (!projected)
    if (const StructStorage *storage = nonPowerFields(at)) {
      State::Cell result;
      visitFields(*storage, at, [&](Term mapped, Term within) {
        if (t.isTrue(within)) {
          result = readByte(st, mapped, withProvenance, true);
          return;
        }
        if (!result.data)
          result = readByte(st, at, withProvenance, true);
        State::Cell value = readByte(st, mapped, withProvenance, true);
        result = {t.ite(within, value.data, result.data),
                  withProvenance ? t.ite(within, value.prov, result.prov) : Term()};
      });
      return result.data ? result : readByte(st, at, withProvenance, true);
    }
  if (!projected)
    at = fieldPointer(at);
  Term c, x, y;
  if (t.split(at, c, x, y)) { // one of two constant pointers
    if (int pick = side(c); pick >= 0)
      return readByte(st, pick ? x : y, withProvenance, projected);
    State::Cell a = readByte(st, x, withProvenance, projected),
                b = readByte(st, y, withProvenance, projected);
    return {t.ite(c, a.data, b.data), withProvenance ? t.ite(c, a.prov, b.prov) : Term()};
  }
  if (std::optional<Key> k = key(at))
    if (const State::Cell *c = st.known.find(*k))
      return *c;
  return readArrays(st, at, withProvenance ? ReadPart::Both : ReadPart::Data, projected,
                    dispatch);
}

void Memory::writeByte(State &st, Term at, const State::Cell &c, bool projected) {
  invalidateSCForwarding(st, at);
  if (!projected)
    if (const StructStorage *storage = nonPowerFields(at)) {
      Term backing = t.boolean(true);
      auto store = [&](Term dest, Term guard) {
        prepare(st, dest);
        if (t.isTrue(guard)) {
          writeByte(st, dest, c, true);
          return;
        }
        State::Cell old = readByte(st, dest, true, true);
        writeByte(st, dest, {t.ite(guard, c.data, old.data),
                             t.ite(guard, c.prov, old.prov)}, true);
      };
      visitFields(*storage, at, [&](Term mapped, Term within) {
        store(mapped, within);
        backing = t.land(backing, t.lnot(within));
      });
      if (!t.isFalse(backing))
        store(at, backing);
      return;
    }
  if (!projected)
    at = fieldPointer(at);
  Term cond, x, y;
  if (t.split(at, cond, x, y)) { // each side keeps its old byte unless chosen
    if (int pick = side(cond, /*useFacts=*/true); pick >= 0) {
      writeByte(st, pick ? x : y, c, projected);
      return;
    }
    State::Cell a = readByte(st, x, true, projected), b = readByte(st, y, true, projected);
    writeByte(st, x, {t.ite(cond, c.data, a.data), t.ite(cond, c.prov, a.prov)}, projected);
    writeByte(st, y, {t.ite(cond, b.data, c.data), t.ite(cond, b.prov, c.prov)}, projected);
    return;
  }
  std::optional<Key> k = key(at);
  if (!k) {
    // The shared arrays take every write that may miss the separate
    // objects; reads of a separate object never look there.
    // A field array's own arrays are not what its fields read.
    Term objTerm = object(at);
    if (const APInt *obj = t.constant(objTerm)) {
      if (!projected && fieldStorage.count(obj->getZExtValue()))
        throw Unsupported("field array write with an unresolved offset");
      storeArrays(st, obj->getZExtValue(), at, c);
      return;
    }
    writeSymbolic(st, at, 1, [&](uint64_t) { return c; }, projected);
    return;
  }
  st.known.set(*k, c);
  trimKnown(st);
}

void Memory::writeSpan(State &st, Term p, uint64_t n,
                       llvm::function_ref<State::Cell(uint64_t)> byte) {
  Term c, x, y;
  if (n > 1 && !t.constant(object(p)) && !t.split(p, c, x, y)) {
    invalidateSCForwarding(st, p);
    writeSymbolic(st, p, n, byte, false);
    return;
  }
  for (uint64_t i = 0; i < n; ++i)
    writeByte(st, bytePtr(p, i), byte(i));
}

void Memory::writeSymbolic(State &st, Term p, uint64_t n,
                           llvm::function_ref<State::Cell(uint64_t)> byte, bool projected) {
  // Advancing wraps only the offset. Each candidate therefore takes
  // every byte or none. Resolve the candidates just once per span.
  struct Target {
    uint64_t id;
    Term guard;
    State::Cell original, updated;
  };
  llvm::SmallVector<Target, 4> targets;
  bool shared = false;
  Term obj = object(p);
  auto ids = candidates(p);
  for (uint64_t o : ids) {
    const State::Cell *own = st.separate.find({o, 0});
    if (!own) {
      shared = true;
      continue;
    }
    targets.push_back({o, {}, *own, *own});
  }
  auto choose = [&](Term guard, const State::Cell &stored, const State::Cell &old) {
    return State::Cell{t.ite(guard, stored.data, old.data), t.ite(guard, stored.prov, old.prov)};
  };
  for (uint64_t i = 0; i < n; ++i) {
    Term at = bytePtr(p, i);
    State::Cell c = byte(i);
    for (auto &target : targets) {
      if (!target.guard)
        target.guard = ids.size() == 1 ? t.boolean(true) : t.eq(obj, t.bv(target.id, ObjBits));
      if (t.isFalse(target.guard))
        continue;
      if (!i && !projected && fieldStorage.count(target.id))
        throw Unsupported("field array write with an unresolved offset");
      State::Cell stored = storeOwn(target.id, target.updated, at, c);
      // A shared fallback takes unconditional byte stores. Keep the same
      // byte order on the separate arms so mixed dispatch retains the
      // original array structure. Only a complete dispatch can forward
      // a common suffix of stores on every arm.
      target.updated = shared ? choose(target.guard, stored, target.updated) : stored;
    }
    if (shared) {
      st.data = t.store(st.data, at, c.data);
      st.prov = t.store(st.prov, at, c.prov);
    }
  }
  for (const auto &target : targets)
    if (!t.isFalse(target.guard))
      st.separate.set({target.id, 0}, shared ? target.updated
                                             : choose(target.guard, target.updated, target.original));
}

static void mergePredicateCounts(vereda::encode::Terms &t, Term c,
                                 const State &a, const State &b, State &out) {
  out.predicateCounts.clear();
  for (const auto &x : a.predicateCounts) {
    if (!x.matches(a)) continue;
    for (const auto &y : b.predicateCounts) {
      if (x.id != y.id || !y.matches(b) || x.base != y.base ||
          x.type != y.type || x.stores != y.stores) continue;
      auto g = x;
      g.end = t.ite(c, x.end, y.end);
      g.count = t.ite(c, x.count, y.count);
      g.valid = t.ite(c, x.valid, y.valid);
      g.refresh(out);
      out.predicateCounts.push_back(std::move(g));
    }
  }
}

// Binary and multi-way joins both reject arithmetic outside strides.
// Binary joins also require a simple sibling for an arithmetic byte.
struct ByteStrides {
  bool arithmetic = false, simple = true;

  bool accept(encode::Terms &t, Term data) {
    bool arith;
    bool stride = t.guardStrides(data, false, &arith);
    arithmetic |= arith;
    simple &= stride;
    return !arith || stride;
  }
};

State Memory::ite(Term c, const State &a0, const State &b0) {
  auto finish = [&](const State &a, const State &b, CellMap known, bool trim) {
    State r{t.ite(c, a.data, b.data), t.ite(c, a.prov, b.prov), std::move(known),
            mergeSeparate(c, a, b)};
    mergeInit(c, a, b, r);
    r.scForwardable = intersectSCForwarding(a, b);
    r.dead = t.ite(c, a.dead, b.dead);
    if (a.trackedDead == a.dead && b.trackedDead == b.dead)
      r.trackedDead = r.dead;
    r.heapFreed = t.ite(c, a.heapFreed, b.heapFreed);
    r.deadThrough = std::max(a.deadThrough, b.deadThrough);
    if (trim)
      trimKnown(r);
    mergePredicateCounts(t, c, a0, b0, r);
    return r;
  };
  if (a0.known.same(b0.known))
    return finish(a0, b0, a0.known, false);
  // Arithmetic-bearing byte choices normally go to the arrays on both
  // sides: the solver bit-blasts a stored value only where a read needs it,
  // rather than all values up front (RERS Problem14 ran out of memory).
  // Constant-arm choices may stay when their arithmetic is only strides in
  // shared guards. A new complex value choice flushes at the next join,
  // unless folding reduces it back to a choice of constants. So does one
  // with more than MaxChoices bytes that differ, counted before any byte is
  // read: reading many bytes from a side that flushed the object walks the
  // flush's stores for each, and a choice per byte of a large object copied
  // on both sides solved slower than a choice of arrays.
  State a = a0, b = b0;
  llvm::SmallDenseSet<uint64_t, 8> moved;
  llvm::DenseMap<uint64_t, size_t> differ;
  std::vector<std::tuple<Key, const State::Cell *, const State::Cell *>> diffs;
  CellMap::diffPruned(a.known, b.known, [&](uint64_t o) { return moved.contains(o); },
                      [&](Key k, const State::Cell *x, const State::Cell *y) {
    // When just one arm still has the byte and the shared arrays differ,
    // joining byte by byte reads the other array at every such address.
    // Flush the object first so one array choice retains all intervening
    // writes, including symbolic writes that might alias any of its bytes.
    bool shared = !a.separate.find({k.first, 0}) && !b.separate.find({k.first, 0});
    bool readOther = (!x || !y) && shared && (a.data != b.data || a.prov != b.prov);
    if (readOther || ++differ[k.first] == MaxChoices + 1)
      moved.insert(k.first);
    diffs.emplace_back(k, x, y);
  });
  // Only the bytes whose cells differ need a choice; the rest stay as a has
  // them. A byte known on one side only reads the other side's arrays, which
  // the flushes below change only at other objects.
  std::vector<std::pair<Key, std::pair<State::Cell, State::Cell>>> sides;
  for (auto [k, x, y] : diffs) {
    if (moved.count(k.first))
      continue;
    State::Cell xa = x ? *x : readByte(a, ptr(k)), yb = y ? *y : readByte(b, ptr(k));
    if (xa.data != yb.data) {
      ByteStrides strides;
      if (!strides.accept(t, xa.data) || !strides.accept(t, yb.data) ||
          (strides.arithmetic && (!strides.simple || !t.guardStrides(c, true))))
        moved.insert(k.first);
    }
    sides.push_back({k, {xa, yb}});
  }
  llvm::SmallVector<uint64_t, 8> flushed(moved.begin(), moved.end());
  llvm::sort(flushed); // id order: terms built in another order get other ids
  for (uint64_t object : flushed) {
    flush(a, object);
    flush(b, object);
  }
  CellMap known = a.known;
  for (const auto &[key, xy] : sides)
    if (!moved.count(key.first))
      known.set(key, {t.ite(c, xy.first.data, xy.second.data),
                      t.ite(c, xy.first.prov, xy.second.prov)});
  return finish(a, b, std::move(known), true);
}

State Memory::merge(llvm::ArrayRef<std::pair<Term, const State *>> arms) {
  assert(!arms.empty());
  if (arms.size() == 1)
    return *arms[0].second;
  auto fallbackPairwise = [&]() -> State {
    State st = *arms[0].second;
    for (size_t i = 1; i < arms.size(); ++i)
      st = ite(arms[i].first, *arms[i].second, st);
    return st;
  };
  if (llvm::any_of(arms, [](const auto &a) { return !a.second->predicateCounts.empty(); }))
    return fallbackPairwise();
  if (arms.size() == 2)
    return ite(arms[1].first, *arms[1].second, *arms[0].second);

  // Only group multi-way joins when all arms share the same backing arrays:
  // scalar state-machine joins stay in known with one shared array fallback,
  // while array-modifying joins keep pairwise ite's array structure.
  // trackedDead need not agree: it says something of the array dead alone, so
  // what base knows of the one the arms share holds on every arm.
  const State &base = *arms[0].second;
  for (size_t i = 1; i < arms.size(); ++i) {
    const State &s = *arms[i].second;
    if (s.scForwardable != base.scForwardable ||
        s.data != base.data || s.prov != base.prov || s.dead != base.dead ||
        s.deadThrough != base.deadThrough ||
        s.heapFreed != base.heapFreed ||
        !s.separate.same(base.separate))
      return fallbackPairwise();
  }
  if (trackInit)
    return fallbackPairwise();

  bool allSameKnown = true;
  for (size_t i = 1; i < arms.size(); ++i)
    if (!arms[i].second->known.same(base.known)) {
      allSameKnown = false;
      break;
    }
  if (allSameKnown)
    return base;

  llvm::DenseMap<uint64_t, size_t> differ;
  llvm::DenseSet<Key> seenKeys;
  std::vector<Key> diffKeys;
  bool overflow = false;
  for (size_t i = 1; i < arms.size(); ++i) {
    if (arms[i].second->known.same(base.known))
      continue;
    CellMap::diffPruned(base.known, arms[i].second->known, [&](uint64_t) { return overflow; },
                  [&](Key k, const State::Cell *, const State::Cell *) {
                    if (seenKeys.insert(k).second) {
                      if (++differ[k.first] == MaxChoices + 1) {
                        overflow = true;
                        return;
                      }
                      diffKeys.push_back(k);
                    }
                  });
    if (overflow)
      return fallbackPairwise();
  }
  llvm::sort(diffKeys);

  struct KeyCells {
    Key key;
    std::vector<const State::Cell *> cells;
    State::Cell missingCell;
    bool hasMissing = false;
  };
  std::vector<KeyCells> saved;
  saved.reserve(diffKeys.size());
  llvm::SmallDenseSet<const void *, 8> checkedData;
  std::optional<bool> condsStride;
  auto allCondsStride = [&]() {
    if (condsStride)
      return *condsStride;
    bool ok = true;
    for (size_t i = 1; i < arms.size(); ++i)
      if (!t.guardStrides(arms[i].first, true)) {
        ok = false;
        break;
      }
    condsStride = ok;
    return ok;
  };
  for (Key k : diffKeys) {
    std::vector<const State::Cell *> cells;
    cells.reserve(arms.size());
    bool hasMissing = false;
    for (const auto &[cond, st] : arms) {
      const State::Cell *c = st->known.find(k);
      if (!c)
        hasMissing = true;
      cells.push_back(c);
    }
    State::Cell missingCell;
    // An arm without the cell reads the shared arrays; base may hold the
    // cell itself, so readByte would give base's byte.
    if (hasMissing)
      missingCell = readArrays(base, ptr(k));
    checkedData.clear();
    ByteStrides strides;
    auto accept = [&](Term data) {
      return !checkedData.insert(data.id()).second || strides.accept(t, data);
    };
    for (const State::Cell *c : cells)
      if (c && !accept(c->data))
        return fallbackPairwise();
    if (hasMissing && !accept(missingCell.data))
      return fallbackPairwise();
    if (checkedData.size() > 1 && strides.arithmetic && !allCondsStride())
      return fallbackPairwise();
    saved.push_back({k, std::move(cells), missingCell, hasMissing});
  }

  State r = base;
  llvm::SmallVector<std::pair<Term, Term>, 8> dArms, pArms;
  dArms.reserve(arms.size());
  pArms.reserve(arms.size());
  for (const KeyCells &kc : saved) {
    dArms.clear();
    pArms.clear();
    for (size_t i = 0; i < arms.size(); ++i) {
      const State::Cell &cell = kc.cells[i] ? *kc.cells[i] : kc.missingCell;
      dArms.emplace_back(arms[i].first, cell.data);
      pArms.emplace_back(arms[i].first, cell.prov);
    }
    r.known.set(kc.key, {t.choose(dArms), t.choose(pArms)});
  }
  trimKnown(r);
  return r;
}

// Once per term: the choices of a pointer's joins share their sides. A
// worklist, as isNullMemo: the choices can chain once per loop iteration,
// too deep to recurse through (#852). A choice is visited first to pick the
// sides it keeps, then again once they are done.
Term Memory::nonNull(Term root) {
  Term rc, rx, ry;
  if (!t.choice(root, rc, rx, ry))
    return root;
  enum Step { New, Both, OnlyX, OnlyY };
  // Null identities are stable during this traversal. Keep empty results in
  // the memo too: an absent special identity is distinct from Boolean false.
  // The next access needs a fresh memo because loads may install nullEq entries.
  llvm::SmallDenseMap<const void *, Term, 16> memo;
  DenseMap<const void *, Term> nullMemo;
  SmallVector<std::pair<Term, Step>, 16> work{{root, New}};
  while (!work.empty()) {
    auto [p, step] = work.pop_back_val();
    if (memo.contains(p.id()))
      continue;
    Term c, x, y;
    if (!t.choice(p, c, x, y)) {
      memo[p.id()] = p;
      continue;
    }
    if (step == New) {
      step = t.isTrue(isNull(y, nullMemo)) ? OnlyX : t.isTrue(isNull(x, nullMemo)) ? OnlyY : Both;
      work.push_back({p, step});
      if (step != OnlyX)
        work.push_back({y, New});
      if (step != OnlyY)
        work.push_back({x, New});
      continue;
    }
    Term a = memo.lookup(x.id()), b = memo.lookup(y.id());
    memo[p.id()] = step == OnlyX ? a
                   : step == OnlyY ? b
                   : a == x && b == y ? p
                                      : t.ite(c, a, b);
  }
  return memo.lookup(root.id());
}

// Bits in memory order: byte i of the store is bits [8i+7, 8i].
void Memory::storeBytes(State &st, Term p, Term bits, Term prov) {
  invalidateSCForwarding(st, p);
  unsigned n = bits.width() / 8;
  if (std::optional<Key> k = key(p)) {
    // A constant address: the bytes' keys are integers, so no address term
    // is built until a flush needs one. Offsets wrap at the pointer width.
    uint64_t mask = ptrBits >= 64 ? ~uint64_t(0) : (uint64_t(1) << ptrBits) - 1;
    bool hasFields = fieldStorage.count(k->first);
    for (unsigned i = 0; i < n; ++i) {
      Key byteKey{k->first, (k->second + i) & mask};
      st.known.set(hasFields ? *key(fieldPointer(ptr(byteKey))) : byteKey,
                   {t.extract(bits, 8 * i + 7, 8 * i), prov});
    }
    trimKnown(st);
    return;
  }
  prepare(st, p);
  writeSpan(st, p, n, [&](uint64_t i) {
    return State::Cell{t.extract(bits, 8 * i + 7, 8 * i), prov};
  });
}

void Memory::store(State &st, Term p, Term v, Type *ty, uint64_t owner,
                   bool mayBeAddress) {
  std::vector<State::PredicateCount> counts;
  auto pending = std::exchange(st.predicateCounts, {});
  for (auto g : pending) {
    if (!g.matches(st) || !owner || g.type != ty ||
        !llvm::is_contained(g.stores, owner)) continue;
    unsigned bytes = dl.getTypeStoreSize(ty).getFixedValue();
    Term off = t.sub(offset(p), offset(g.base));
    Term step = t.bv(bytes, ptrBits);
    Term extends = t.eq(off, g.end);
    Term aligned = t.eq(t.urem(off, step), t.bv(0, ptrBits));
    Term next = t.add(g.end, step);
    g.valid = t.land(g.valid, t.land(t.eq(object(p), object(g.base)),
                t.land(aligned, t.land(t.ule(off, g.end),
                       t.lor(t.lnot(extends), t.ugt(next, g.end))))));
    Term old = load(st, p, ty);
    auto predicate = [&](Term x) {
      return t.ite(t.eq(x, t.bv(0, x.width())), t.bv(1, g.count.width()),
                   t.bv(0, g.count.width()));
    };
    g.count = t.add(t.sub(g.count, t.ite(extends, t.bv(0, g.count.width()),
                                        predicate(old))), predicate(v));
    g.end = t.ite(extends, next, g.end);
    counts.push_back(std::move(g));
  }
  st.predicateCounts.clear();
  llvm::scope_exit restoreCounts([&] {
    for (auto &g : counts) g.refresh(st);
    st.predicateCounts = std::move(counts);
  });
  p = nonNull(p);
  noteWrite(st, p);
  addressStored |= mayBeAddress;
  // A vector of i1 is its bits, element i in bit i, stored as an integer of
  // its store size, as a bitcast to an integer has it.
  if (auto *vt = dyn_cast<FixedVectorType>(ty); vt && vt->getElementType()->isIntegerTy(1)) {
    Type *it = IntegerType::get(ty->getContext(), storeBits(dl, ty));
    store(st, p, t.zext(v, storeBits(dl, ty) - v.width()), it);
    return;
  }
  if (trackInit)
    writeInitBytes(st, p, storeBits(dl, ty) / 8, t.boolean(true));
  Term mapped = fieldPointer(p, storeBits(dl, ty) / 8);
  if (mapped == p && !initialising && !nonPowerFields(p))
    if (const APInt *id = t.constant(object(p)); id && fieldStorage.count(id->getZExtValue()))
      throw Unsupported("field array store with an unresolved offset");
  p = mapped;
  unsigned bits = storeBits(dl, ty);
  if (ty->isPointerTy()) {
    // A pointer with no object but an offset, outside the program, was
    // made from an integer, so it is stored as one and a load converts it
    // again (#75). Null keeps object 0 and is never converted. The test is
    // on the offset, which, unlike the address, folds on each side of
    // ite(ok, p, null).
    // If the store guard picks the object, use it for both the address and
    // the provenance. A discarded null arm with a nonzero offset would
    // otherwise introduce an unreachable integer provenance on every load.
    Term obj = object(v), guard, yes, no;
    if (t.split(obj, guard, yes, no)) {
      if (int pick = side(guard); pick >= 0)
        obj = pick ? yes : no;
    }
    Term made = t.land(t.eq(obj, t.bv(0, ObjBits)), t.lnot(t.eq(offset(v), t.bv(0, ptrBits))));
    Term madeProv = t.bv(IntProvenance, ObjBits);
    if (trackGarbage && !t.isFalse(made)) {
      // An integer address that names no object keeps
      // that mark, on the paths where it is one: where an object may lie at
      // that address, the mark is the condition that none does. One in the
      // first page needs no mark, as a load decodes it again.
      Term none = firstPage(v, true);
      madeProv = t.ite(none, t.bv(NoObjectProvenance, ObjBits), madeProv);
      noObjectStored |= !t.isFalse(t.land(made, none));
    }
    Term bits = obj == object(v) ? address(v) : t.add(base(obj), offset(v));
    storeBytes(st, p, bits, t.ite(made, madeProv, obj));
    return;
  }
  if (!ty->isIntegerTy() && !ty->isFloatingPointTy()) // a float is its bits
    throw Unsupported("store of a non-integer value");
  // An unresolved source offset must route its bytes, even if the backing
  // itself has whole-word arrays.
  if (std::optional<uint64_t> o = nonPowerFields(p) ? std::nullopt : element(p, ty)) {
    prepare(st, p);
    const State::Cell &own = *st.separate.find({*o, 0});
    st.separate.set({*o, 0}, {t.store(own.data, index(*o, p), v), own.prov});
    return;
  }
  if (ty->isIntegerTy(1))
    v = t.ite(v, t.bv(1, 8), t.bv(0, 8));
  else if (v.width() < bits)
    v = t.zext(v, bits - v.width());
  storeBytes(st, p, v, t.bv(mayBeAddress ? AddressProvenance : IntProvenance, ObjBits));
}

bool Memory::mayHoldAddress(State st, Term p, uint64_t n) {
  p = nonNull(p);
  prepare(st, p); // a load that found equal bytes at every slot left them known
  for (uint64_t i = 0; i < n; i += ptrBits / 8) {
    bool read = false;
    auto ids = candidates(readByte(st, bytePtr(p, i)).prov, true, &read);
    if (read || llvm::any_of(ids, [&](uint64_t id) {
          return id == uint32_t(AddressProvenance) ||
                 (id < objects.size() && objects[id].kind == Kind::Heap);
        }))
      return true;
  }
  return false;
}

Memory::TableBytes Memory::tableBytes(Term root) {
  struct Store {
    Key key;
    Term value;
  };
  SmallVector<Store, 16> stores;
  Term array = root;
  TableBytes result;
  while (true) {
    if (auto it = tableByteCache.find(array.id()); it != tableByteCache.end()) {
      result = it->second;
      break;
    }
    Term below, at, value;
    if (!t.stored(array, below, at, value)) {
      result.fill = t.filledWith(array);
      break;
    }
    std::optional<Key> k;
    if (at.width() == ptrBits) {
      if (const APInt *off = t.constant(at))
        k = Key{0, off->getZExtValue()};
    } else {
      k = key(at);
    }
    if (!k)
      break;
    stores.push_back({*k, value});
    array = below;
  }
  // Replay oldest first so the newest store wins. A symbolic store is a
  // barrier, not a reason to discard the constant stores above it.
  for (const Store &store : llvm::reverse(stores))
    result.bytes.set(store.key, {store.value, {}});
  result.array = root;
  tableByteCache.try_emplace(root.id(), result);
  return result;
}

bool Memory::stablePointerSource(const State &st, Term slot, Term value, Term guard) {
  // Integer bytes are decoded against the allocation table at load time.
  // Zero remains null. Otherwise require stored pointer provenance matching
  // the loaded object, which the closure has checked is a real object.
  if (t.isTrue(isNull(value)))
    return true;
  // load() may have selected the non-null arm of a stored allocation
  // result. Compare its tag under the same header guard.
  for (unsigned i = 0; i < ptrBits / 8; ++i) {
    Term tag = readByte(st, bytePtr(slot, i)).prov, c, x, y;
    while (!t.isTrue(t.eq(tag, object(value)))) {
      if (!guard || !t.projectedChoice(tag, c, x, y))
        return false;
      if (t.entails(guard, c))
        tag = x;
      else if (t.entailsNot(guard, c))
        tag = y;
      else
        return false;
    }
  }
  return true;
}

bool Memory::possibleStores(Term slot, ArrayRef<HeaderStore> stores,
                            SmallVectorImpl<unsigned> &indices) {
  auto src = key(slot);
  if (!src || fieldOwners.count(src->first))
    return false;
  for (auto [index, store] : enumerate(stores)) {
    auto dst = key(store.slot);
    if (!dst || fieldOwners.count(dst->first))
      return false;
    if (dst->first != src->first)
      continue;
    if (fieldStorage.count(dst->first) || shifts.lookup(dst->first))
      return false;
    auto [lo, hi] = std::minmax(src->second, dst->second);
    if (hi - lo >= ptrBits / 8)
      continue;
    if (hi != lo)
      return false;
    indices.push_back(index);
  }
  return true;
}

Term Memory::load(State &st, Term p, Type *ty) {
  llvm::erase_if(st.predicateCounts, [&](const auto &g) { return !g.matches(st); });
  llvm::scope_exit refreshCounts([&] {
    for (auto &g : st.predicateCounts) g.refresh(st);
  });
  p = nonNull(p);
  // Distribute only choices of slots in fixed objects. Other leaves can be
  // pointers reconstructed from a previous load: distributing those again
  // expands the address-decoding choices on every traversal of a list.
  // Preflight the shared DAG before loading anything, leaving such loads
  // to the byte-array join below. Fixed-object slots retain stored provenance
  // even after their known bytes have been flushed.
  Term c, x, y;
  if (ty->isPointerTy() && t.choice(p, c, x, y)) {
    // Entailment is a bounded search with a cache. Keep the decision that
    // admitted each arm so scheduling and joining agree even after a load.
    DenseMap<const void *, int> decisions;
    SmallVector<Term, 16> pending{p};
    bool concrete = true;
    while (!pending.empty()) {
      Term at = pending.pop_back_val();
      auto [it, fresh] = decisions.try_emplace(at.id(), -1);
      if (!fresh)
        continue;
      if (t.choice(at, c, x, y)) {
        int pick = it->second = side(c);
        if (pick != 0)
          pending.push_back(x);
        if (pick != 1)
          pending.push_back(y);
      } else if (!t.constant(object(at))) {
        concrete = false;
        break;
      }
    }
    if (concrete) {
      DenseMap<const void *, Term> memo;
      SmallVector<std::pair<Term, bool>, 16> work{{p, false}};
      while (!work.empty()) {
        auto [at, ready] = work.pop_back_val();
        if (memo.contains(at.id()))
          continue;
        if (!t.choice(at, c, x, y)) {
          memo[at.id()] = load(st, at, ty);
        } else {
          int pick = decisions.at(at.id());
          if (!ready) {
            work.push_back({at, true});
            if (pick != 1)
              work.push_back({y, false});
            if (pick != 0)
              work.push_back({x, false});
          } else {
            memo[at.id()] = pick == 1 ? memo.lookup(x.id())
                           : pick == 0 ? memo.lookup(y.id())
                                       : t.ite(c, memo.lookup(x.id()), memo.lookup(y.id()));
          }
        }
      }
      return memo.lookup(p.id());
    }
  }
  if (auto *vt = dyn_cast<FixedVectorType>(ty); vt && vt->getElementType()->isIntegerTy(1)) {
    Term v = load(st, p, IntegerType::get(ty->getContext(), storeBits(dl, ty)));
    return t.extract(v, vt->getNumElements() - 1, 0);
  }
  if (!ty->isIntegerTy() && !ty->isPointerTy() && !ty->isFloatingPointTy())
    throw Unsupported("load of a non-integer value");
  Term mapped = fieldPointer(p, storeBits(dl, ty) / 8);
  if (mapped == p && !nonPowerFields(p))
    if (const APInt *id = t.constant(object(p)); id && fieldStorage.count(id->getZExtValue()))
      throw Unsupported("field array access with an unresolved offset");
  p = mapped;
  unsigned n = storeBits(dl, ty) / 8;
  uint64_t mask = ptrBits >= 64 ? ~uint64_t(0) : (uint64_t(1) << ptrBits) - 1;
  auto finishLoad = [&](const State::Cell &first, Term bits) -> Term {
    if (ty->isPointerTy()) {
      // The provenance of the first byte stands for the pointer.
      Term obj = first.prov;
      Term c, x, y;
      if (context && !t.isTrue(context) && t.projectedChoice(obj, c, x, y)) {
        // Recover nullable pointers, preserving joins between different objects.
        Term owner, chosen = obj;
        auto leaf = [&](Term v) {
          const APInt *id = t.constant(v);
          if (!id)
            return false;
          if (id->isZero() || id->isAllOnes())
            return true;
          if (owner && owner != v)
            return false;
          owner = v;
          return true;
        };
        llvm::SmallDenseMap<const void *, int, 4> choices;
        for (unsigned n = 0; n < 2; ++n) {
          if (!t.projectedChoice(chosen, c, x, y))
            break;
          int pick = side(c);
          if (pick < 0 || !leaf(pick ? y : x))
            break;
          choices[c.id()] = pick;
          choices[t.lnot(c).id()] = !pick;
          chosen = pick ? x : y;
        }
        if (chosen != obj && leaf(chosen)) {
          obj = chosen;
          bits = t.assuming(bits, {}, 32, [&](const Term &g) {
            auto it = choices.find(g.id());
            return it == choices.end() ? -1 : it->second;
          });
        }
      }
      // Bytes nothing wrote, of a heap or stack object: a pointer of them
      // that is not null points to no object. Elsewhere they are an integer's.
      // Its address is its bits (base), so ptr(obj, bits - base(obj)) below
      // is that pointer.
      Term garbageId = t.bv(GarbageProvenance, ObjBits),
           wild = (trackGarbage && mayBe(obj, GarbageProvenance)) ? t.eq(obj, garbageId)
                                                                  : t.boolean(false),
           tame = wild;
      if (!t.isFalse(wild)) {
        Term own = t.boolean(false), at = object(p);
        for (uint64_t o : candidates(p))
          if (o && o < objects.size() && mayHoldGarbage(o))
            own = t.lor(own, t.eq(at, t.bv(o, ObjBits)));
        wild = t.land(wild, t.land(own, t.lnot(t.eq(bits, t.bv(0, ptrBits)))));
        tame = t.land(tame, t.lnot(wild));
      }
      // Bytes of an integer, among them a pointer made from one (see store),
      // which an object allocated since may now cover: the address is
      // converted now, as a fresh conversion would be (#75).
      // The environment's bytes read as the integer they hold, so that a
      // union's two views agree: a low one may name a heap object.
      // Only the provenances the bytes may hold are tested, so that a
      // program that never writes one pays nothing for it.
      auto is = [&](int64_t v) {
        return mayBe(obj, v) ? t.eq(obj, t.bv(v, ObjBits)) : t.boolean(false);
      };
      Term intProv = t.lor(is(IntProvenance), is(AddressProvenance));
      Term env = is(EnvProvenance), a = bits;
      Term noObject = trackGarbage ? is(NoObjectProvenance) : t.boolean(false);
      Term isInt = t.lor(t.lor(t.lor(intProv, env), noObject),
                         t.lor(is(RuntimeProvenance), tame));
      Term conv = t.isFalse(isInt) ? Term() : convertAddress(a);
      Term r = conv;
      if (!t.isTrue(isInt)) {
        if (auto it = addressedPointers.find(bits.id());
            it != addressedPointers.end() && object(it->second) == obj) {
          r = it->second;
        } else {
          Term b = base(obj);
          Term off = b == bits || matchingBases(obj, bits) ? t.bv(0, ptrBits) : t.sub(bits, b);
          r = ptr(obj, off);
        }
        if (conv) {
          Term typed = r;
          r = t.ite(isInt, conv, typed);
          // The typed arm adds back the base just subtracted. If the
          // integer arm also re-encodes to these bits, ptrtoint of the
          // whole choice can use them without choosing a base again.
          auto it = decodedAddresses.find(conv.id());
          if (it != decodedAddresses.end() && it->second.second == bits &&
              t.choice(r, c, x, y) && c == isInt && x == conv && y == typed)
            mixedAddresses.try_emplace(r.id(), r, bits);
        }
      }
      // r == null() iff a == 0 and isInt, or bits == 0 and obj == 0: avoids
      // both fromAddress(a) and select(bases, obj), while still
      // distinguishing a wild out-of-bounds pointer (obj != 0, bits == 0)
      // from null.
      if (!t.isTrue(isInt) && !t.constant(r) && !nullEq.count(r.id()))
        nullEq[r.id()] = {r, t.land(t.eq(a, t.bv(0, ptrBits)),
                                    t.lor(isInt, t.eq(obj, t.bv(0, ObjBits))))};
      if (Term o = object(r); trackGarbage && !t.constant(o))
        garbageOf.try_emplace(o.id(), o, wild);
      // A low address read from integer or environment bytes is invalid
      // only when it decodes to no object. A stored heap pointer already
      // carries its provenance.
      if (trackGarbage && !t.constant(r)) {
        bool hasInt = !t.isFalse(intProv);
        Term low = t.boolean(false);
        if (hasInt || !t.isFalse(env) || !t.isFalse(tame))
          low = t.land(t.lor(t.lor(intProv, env), tame),
                       t.ult(t.sub(bits, t.bv(1, ptrBits)), t.bv(FirstPage - 1, ptrBits)));
        // A stored address that named no object names one now if an object
        // allocated since covers it, as a fresh conversion would (#75).
        Term none = noObject, decoded;
        if (conv)
          decoded = t.land(t.eq(object(conv), t.bv(0, ObjBits)),
                           t.lnot(t.eq(bits, t.bv(0, ptrBits))));
        if (decoded && anyHeap())
          low = t.land(low, decoded);
        if (!t.isFalse(noObject))
          none = noObject = t.land(noObject, decoded);
        // Integer bytes, as a byte-wise copy of a pointer, decode against the
        // objects present, as an inttoptr does (#1836). The low-address
        // check already covers unmatched addresses in the first page. Only the dereference sees it: stored again, the
        // bytes stay an integer's and decode again, and keeping it out of
        // noObjectOf keeps the stored provenance of programs with none of
        // them constant. Environment and runtime bytes stay open-world.
        if (conv && hasInt)
          none = t.lor(none, t.land(t.land(intProv,
                                           t.uge(bits, t.bv(FirstPage, ptrBits))),
                                    decoded));
        firstPageOf.try_emplace(r.id(), r, t.lor(low, none));
        noObjectOf.try_emplace(r.id(), r, noObject);
      }
      return r;
    }
    if (ty->isIntegerTy(1))
      return t.eq(t.extract(bits, 0, 0), t.bv(1, 1));
    unsigned width = ty->getPrimitiveSizeInBits();
    return width < bits.width() ? t.extract(bits, width - 1, 0) : bits;
  };
  // Read a finite choice of fully known constant pointers before prepare()
  // flushes their bytes. Joining whole values preserves the pointer guards;
  // dispatching each byte over separate object arrays loses that sharing.
  auto readChoice = [&](Term at, Term &c, Term &x, Term &y) {
    if (t.choice(at, c, x, y))
      return true;
    // A field GEP can leave the object choice under an extract while its
    // offset is constant. Project that choice without distributing a
    // symbolic offset or separating correlated object/offset choices.
    Term off = offset(at), obj = object(at);
    if (t.constant(off) && t.projectedChoice(obj, c, x, y)) {
      x = ptr(x, off);
      y = ptr(y, off);
      return true;
    }
    return false;
  };
  Term choiceCond, choiceLeft, choiceRight;
  if (!ty->isPointerTy() && readChoice(p, choiceCond, choiceLeft, choiceRight)) {
    auto leaf = [&](Term at) -> std::optional<Term> {
      auto k = key(at);
      if (!k || nonPowerFields(at) || fieldPointer(at, n) != at)
        return std::nullopt;
      Term bits;
      for (unsigned i = 0; i < n; ++i) {
        const State::Cell *cell = st.known.find({k->first, (k->second + i) & mask});
        if (!cell)
          return std::nullopt;
        bits = i ? t.concat(cell->data, bits) : cell->data;
      }
      return bits;
    };
    llvm::DenseMap<const void *, Term> values;
    if (Term bits = mapChoiceDAG(t, p, values, leaf, readChoice))
      return finishLoad({}, bits);
  }
  // Fold loads from a known object whose symbolic offset is bounded to a
  // finite domain of known bytes (before prepare() flushes st.known): when all
  // candidates hold the same value (e.g. a pointer table pointing to one
  // object), return it directly; for a small table of distinct pointers, keep
  // their known object IDs via an ite chain instead of flattening into memory.
  if (!key(p)) {
    if (const APInt *id = t.constant(object(p))) {
      uint64_t objId = id->getZExtValue();
      if (st.known.hasObject(objId)) {
        Term off = offset(p);
        if (auto r = pathRange(off)) {
          constexpr uint64_t MaxFoldDomain = 16;
          // Bound both uniform scans and pointer choice trees by the bytes read.
          constexpr uint64_t MaxFoldBytes = MinSeparate;
          constexpr unsigned InlinePtrChoices = 8;
          uint64_t count = r->lo == r->hi ? 1 : (r->hi - r->lo) / r->stride + 1;
          if (count >= 1 && (count <= MaxFoldDomain || count <= MaxFoldBytes / n)) {
            // Reconstruct pointers before joining the entries. Joining address
            // bytes first leaves a symbolic base subtraction in every load.
            bool needChoices = ty->isPointerTy();
            auto concatBytes = [&](const SmallVectorImpl<Term> &bs) {
              Term bits = bs[0];
              for (unsigned b = 1; b < n; ++b)
                bits = t.concat(bs[b], bits);
              return bits;
            };
            SmallVector<State::Cell, InlinePtrChoices> choiceCells;
            SmallVector<SmallVector<Term, 8>, InlinePtrChoices> choiceBytes;
            if (needChoices) {
              choiceCells.reserve(count);
              choiceBytes.reserve(count);
            }
            SmallVector<Term, 16> bytes0, cur;
            bytes0.reserve(n);
            cur.reserve(n);
            State::Cell first0;
            Term bits0;
            bool allKnown = true, allSame = true;
            for (uint64_t i = 0; i < count; ++i) {
              uint64_t pos = r->lo + i * r->stride;
              const State::Cell *first = st.known.find({objId, pos & mask});
              if (!first) {
                allKnown = false;
                break;
              }
              if (needChoices && !t.constant(first->prov)) {
                allKnown = false;
                break;
              }
              cur.clear();
              cur.push_back(first->data);
              bool bytesMatch = i > 0 && !needChoices && first->data == bytes0[0];
              for (unsigned b = 1; b < n; ++b) {
                const State::Cell *c = st.known.find({objId, (pos + b) & mask});
                if (!c || (needChoices && c->prov != first->prov)) {
                  allKnown = false;
                  break;
                }
                cur.push_back(c->data);
                if (bytesMatch && c->data != bytes0[b])
                  bytesMatch = false;
              }
              if (!allKnown)
                break;
              if (needChoices) {
                choiceCells.push_back(*first);
                choiceBytes.emplace_back(cur.begin(), cur.end());
              } else if (i == 0) {
                first0 = *first;
                bytes0 = cur;
              } else {
                if (ty->isPointerTy() && first->prov != first0.prov) {
                  allSame = false;
                  break;
                }
                if (!bytesMatch) {
                  if (!bits0)
                    bits0 = concatBytes(bytes0);
                  if (concatBytes(cur) != bits0) {
                    allSame = false;
                    break;
                  }
                }
              }
            }
            if (allKnown) {
              if (!needChoices) {
                if (allSame) {
                  if (!bits0)
                    bits0 = concatBytes(bytes0);
                  return finishLoad(first0, bits0);
                }
              } else {
                SmallVector<Term, InlinePtrChoices> choiceBits;
                choiceBits.reserve(count);
                bits0 = concatBytes(choiceBytes[0]);
                choiceBits.push_back(bits0);
                for (uint64_t i = 1; i < count; ++i) {
                  Term bits = choiceBytes[i] == choiceBytes[0] ? bits0
                                                               : concatBytes(choiceBytes[i]);
                  if (bits != bits0 || choiceCells[i].prov != choiceCells[0].prov)
                    allSame = false;
                  choiceBits.push_back(bits);
                }
                if (allSame)
                  return finishLoad(choiceCells[0], bits0);
                SmallVector<std::pair<Term, Term>, InlinePtrChoices> arms;
                for (uint64_t i = count; i-- > 0;)
                  arms.emplace_back(t.eq(off, t.bv(r->lo + i * r->stride, ptrBits)),
                                    finishLoad(choiceCells[i], choiceBits[i]));
                return tableValue(t, arms);
              }
            }
          }
        }
      }
    }
  }
  // Keep integer cells whole when a bounded symbolic load reads a byte
  // table. Independent byte hulls lose the correlation between the sign
  // byte and the other bytes. Reassemble only offsets touching explicit
  // bytes; every other offset has the repeated fill value. An unexplained
  // base is admissible only when explicit bytes cover the entire domain.
  if (t.readRanges() && ty->isIntegerTy() && n <= 8 && !key(p) && !nonPowerFields(p)) {
    const APInt *owner = t.constant(object(p));
    auto range = pathRange(offset(p));
    if (owner && range && range->hi <= mask - (n - 1)) {
      uint64_t id = owner->getZExtValue();
      const State::Cell *own = st.separate.find({id, 0});
      bool byOffset = own && owned.count(id);
      if (!shifts.lookup(id)) {
        TableBytes data = tableBytes(own ? own->data : st.data);
        uint64_t storage = byOffset ? 0 : id;
        uint64_t stride = range->stride ? range->stride : 1;
        SmallVector<uint64_t, 16> offsets;
        auto touches = [&](uint64_t pos) {
          for (unsigned b = 0; b < n; ++b) {
            if (pos < b)
              continue;
            uint64_t off = pos - b;
            if (off >= range->lo && off <= range->hi &&
                (off - range->lo) % stride == 0)
              offsets.push_back(off);
          }
        };
        data.bytes.forObject(storage, [&](Key k, const State::Cell &) { touches(k.second); });
        st.known.forObject(id, [&](Key k, const State::Cell &) { touches(k.second); });
        llvm::sort(offsets);
        offsets.erase(std::unique(offsets.begin(), offsets.end()), offsets.end());
        if (data.fill || (!offsets.empty() && offsets.size() - 1 ==
                                                (range->hi - range->lo) / stride)) {
          auto assemble = [&](uint64_t off) -> Term {
            Term bits;
            for (unsigned b = 0; b < n; ++b) {
              const State::Cell *cell = st.known.find({id, off + b});
              if (!cell)
                cell = data.bytes.find({storage, off + b});
              Term byte = cell ? cell->data : data.fill;
              if (!byte)
                return {};
              bits = b ? t.concat(byte, bits) : byte;
            }
            return bits;
          };
          Term result;
          if (data.fill) {
            result = data.fill;
            for (unsigned b = 1; b < n; ++b)
              result = t.concat(data.fill, result);
          }
          bool complete = true;
          for (uint64_t off : offsets) {
            Term value = assemble(off);
            if (!value) {
              complete = false;
              break;
            }
            result = result ? t.ite(t.eq(offset(p), t.bv(off, ptrBits)), value, result) : value;
          }
          if (complete && result)
            return finishLoad({}, result);
        }
      }
    }
  }
  // Recover a pointer table after its bytes moved to arrays. Collect only
  // explicit constant-index stores, newest first; unexplained arrays and
  // symbolic stores are barriers. A complete bounded domain is required,
  // including every data byte and one constant provenance shared by all
  // bytes of each entry. Mixed representations keep the original load.
  // The domain cannot exceed the byte stores collected, so no size cutoff or
  // enumeration of a large, sparsely covered offset range is needed.
  if (ty->isPointerTy() && !key(p) && !nonPowerFields(p)) {
    const APInt *owner = t.constant(object(p));
    auto range = pathRange(offset(p));
    if (owner && range && range->hi <= mask - (n - 1)) {
      uint64_t id = owner->getZExtValue();
      const State::Cell *own = st.separate.find({id, 0});
      bool byOffset = own && owned.count(id);
      // Element arrays do not hold pointer bytes.
      if (!shifts.lookup(id)) {
        TableBytes data = tableBytes(own ? own->data : st.data);
        TableBytes prov = tableBytes(own ? own->prov : st.prov);
        uint64_t storage = byOffset ? 0 : id;
        auto value = [&](const TableBytes &array, uint64_t pos) {
          const Cell *cell = array.bytes.find({storage, pos});
          return cell ? cell->data : array.fill;
        };
        uint64_t stride = range->stride ? range->stride : 1;
        uint64_t last = (range->hi - range->lo) / stride;
        // Known bytes overlay the arrays. Count them before enumerating.
        uint64_t available = data.bytes.objectSize(storage) + st.known.objectSize(id);
        if (last < available) {
          SmallVector<std::pair<Term, Term>, 8> entries;
          bool complete = true;
          for (uint64_t i = last + 1; i-- > 0;) {
            uint64_t pos = range->lo + i * stride;
            Term bits, provenance;
            for (unsigned b = 0; b < n; ++b) {
              const State::Cell *cell = st.known.find({id, pos + b});
              Term byte = cell ? cell->data : value(data, pos + b);
              Term byteProv = cell ? cell->prov : value(prov, pos + b);
              if (!byte || !byteProv || !t.constant(byteProv) ||
                  (b && byteProv != provenance)) {
                complete = false;
                break;
              }
              bits = b ? t.concat(byte, bits) : byte;
              if (!b)
                provenance = byteProv;
            }
            const APInt *obj = provenance ? t.constant(provenance) : nullptr;
            if (!complete || !obj || provenanceTag(obj->getZExtValue())) {
              complete = false;
              break;
            }
            entries.emplace_back(t.eq(offset(p), t.bv(pos, ptrBits)),
                                 finishLoad({{}, provenance}, bits));
          }
          if (complete)
            return tableValue(t, entries);
        }
      }
    }
  }
  prepare(st, p);
  if (std::optional<uint64_t> o = nonPowerFields(p) ? std::nullopt : element(p, ty))
    return t.select(st.separate.find({*o, 0})->data, index(*o, p));
  State::Cell first;
  Term bits;
  if (std::optional<Key> k = key(p)) {
    auto readAt = [&](uint64_t i) -> State::Cell {
      Key ki{k->first, (k->second + i) & mask};
      if (const State::Cell *c = st.known.find(ki))
        return *c;
      return readArrays(st, ptr(ki), ty->isPointerTy() && i == 0 ? ReadPart::Both : ReadPart::Data);
    };
    first = readAt(0);
    bits = first.data;
    for (unsigned i = 1; i < n; ++i)
      bits = t.concat(readAt(i).data, bits);
  } else {
    ReadDispatch dispatch{};
    first = readByte(st, p, ty->isPointerTy(), false, &dispatch);
    bits = first.data;
    for (unsigned i = 1; i < n; ++i)
      bits = t.concat(readByte(st, bytePtr(p, i), false, false, &dispatch).data, bits);
  }
  return finishLoad(first, bits);
}

// Large whole-object fills use a constant array instead of byte stores.
bool Memory::fillObject(State &st, Term p, Term byte, uint64_t n) {
  Term c, x, y;
  if (t.split(p, c, x, y)) { // a malloc result: the context may pick a side
    int pick = side(c);
    if (pick < 0)
      return false;
    p = pick ? x : y;
  }
  std::optional<Key> k = key(p);
  if (n < MinSeparate || !k || k->first == 0 || k->first >= objects.size() || k->second != 0)
    return false;
  const APInt *size = t.constant(objects[k->first].size);
  if (!size || *size != n)
    return false;
  fill(st, k->first, byte);
  return true;
}

void Memory::fill(State &st, Term p, Term byte) {
  st.predicateCounts.clear();
  invalidateSCForwarding(st, p);
  fill(st, key(p)->first, byte);
}

void Memory::fill(State &st, uint64_t o, Term byte) {
  st.predicateCounts.clear();
  invalidateSCForwarding(st, ptr({o, 0}));
  if (trackInit)
    markInitialisedObject(st, o);
  if (auto it = fieldStorage.find(o); it != fieldStorage.end())
    for (const FieldStorage &field : it->second.fields)
      fill(st, field.object, byte);
  st.known.eraseObject(o); // every byte is overwritten, so its known bytes are stale
  unsigned shift = shifts.lookup(o);
  SMTSortRef index = owned.count(o) ? s.mkBVSort(ptrBits - shift) : pointerSort();
  Term elem = byte, prov = t.bv(IntProvenance, ObjBits);
  for (unsigned j = 1; j < 1u << shift; ++j)
    elem = t.concat(byte, elem);
  st.separate.set({o, 0}, {t.constArray(index, elem), shift ? prov : t.constArray(index, prov)});
}

// The definition of an array one range write changed: value inside the range,
// the element of below outside. inRange gives the test and the displacement
// from the range's start, which is unset where the test folds to false.
template <class InRange, class Value>
static encode::Terms::Def rangeDef(encode::Terms &t, Term below, InRange inRange, Value value) {
  return [=, &t](const Term &j) {
    auto [in, d] = inRange(j);
    if (t.isFalse(in))
      return t.select(below, j);
    Term v = value(j, d);
    return t.isTrue(in) ? v : t.ite(in, v, t.select(below, j));
  };
}

// Whether index can lie in none of the n indices from lo, which do not wrap.
static bool outsideRange(encode::Terms &t, Term index, uint64_t lo, uint64_t n) {
  std::optional<encode::Terms::Range> v = t.range(index);
  return v && (v->hi < lo || (v->lo >= lo && v->lo - lo >= n));
}

bool Memory::applyRange(State &st, uint64_t o, Term p, uint64_t n, const char *name,
                        std::function<Term(const Term &, const Term &)> valueAt,
                        Term prov) {
  using U = unsigned __int128;
  if (n < MinSeparate || o == 0 || o >= objects.size() || fieldStorage.count(o))
    return false;
  if (ptrBits < 64 && n >= (U(1) << ptrBits))
    return false;
  std::optional<Key> k = key(p);
  if (k && U(k->second) + n > (U(1) << ptrBits))
    return false;
  unsigned shift = shifts.lookup(o);
  if (shift && (!k || (k->second & ((1u << shift) - 1)) != 0 || (n & ((1u << shift) - 1)) != 0))
    return false;
  if (k)
    st.known.eraseRange(o, k->second, k->second + n - 1);
  else
    flush(st, o);
  State::Cell below = partition(st, o);
  bool byOffset = owned.count(o);
  SMTSortRef index = !byOffset ? pointerSort() : s.mkBVSort(ptrBits - shift);
  SMTSortRef dataSort = s.mkArraySort(index, s.mkBVSort(8u << shift));
  Term objectId = t.bv(o, ObjBits), intProv = prov ? prov : t.bv(IntProvenance, ObjBits);
  std::function<bool(const Term &)> misses;
  std::function<std::pair<Term, Term>(const Term &)> inRange;
  if (shift) {
    unsigned idxBits = ptrBits - shift;
    uint64_t eLo = k->second >> shift, eCount = n >> shift;
    Term eStart = t.bv(eLo, idxBits), eLen = t.bv(eCount, idxBits);
    misses = [this, eLo, eCount](const Term &j) { return outsideRange(t, j, eLo, eCount); };
    inRange = [this, eStart, eLen](const Term &j) -> std::pair<Term, Term> {
      Term d = t.sub(j, eStart);
      return {t.ult(d, eLen), d};
    };
  } else {
    Term start = offset(p), len = t.bv(n, ptrBits);
    std::optional<uint64_t> from = k ? std::optional<uint64_t>(k->second) : std::nullopt;
    misses = [this, byOffset, objectId, from, n](const Term &j) {
      if (!byOffset && t.isFalse(t.eq(object(j), objectId)))
        return true;
      return from && outsideRange(t, byOffset ? j : offset(j), *from, n);
    };
    inRange = [this, byOffset, objectId, start, len](const Term &j) -> std::pair<Term, Term> {
      Term inObj = byOffset ? t.boolean(true) : t.eq(object(j), objectId);
      if (t.isFalse(inObj))
        return {inObj, {}};
      Term off = byOffset ? j : offset(j);
      Term d = t.sub(off, start);
      return {t.land(inObj, t.ult(d, len)), d};
    };
  }
  std::string id = std::to_string(fresh++);
  std::string dataName = std::string(name) + "#" + id;
  State::Cell after = below;
  if (!valueAt) {
    // Use the partition's index sort. A self-select supplies independent
    // bytes inside the range without a second unconstrained array.
    after.data = t.havoc(dataSort, dataName, below.data,
                         [inRange](const Term &j) { return inRange(j).first; }, misses);
  } else {
    after.data = t.lambda(dataSort, dataName, rangeDef(t, below.data, inRange, valueAt),
                          below.data, misses);
  }
  if (!shift && t.filledWith(below.prov) != intProv) {
    after.prov = t.lambda(s.mkArraySort(index, s.mkBVSort(ObjBits)),
                          std::string(name) + "_provenance#" + id,
                          [this, inRange, intProv, below](const Term &j) {
                            auto [in, d] = inRange(j);
                            if (t.isTrue(in))
                              return intProv;
                            Term old = t.select(below.prov, j);
                            return t.isFalse(in) || old == intProv ? old
                                                                   : t.ite(in, intProv, old);
                          },
                          below.prov, misses);
    provenanceEdges(after.prov) = {after.prov, {{below.prov, std::nullopt, byOffset}}, {}};
  }
  updateArrays(st, o, after);
  return true;
}

bool Memory::fillRange(State &st, Term p, Term byte, uint64_t n) {
  Term c, x, y;
  if (t.split(p, c, x, y)) {
    int pick = side(c);
    if (pick >= 0)
      p = pick ? x : y;
  }
  const APInt *obj = t.constant(object(p));
  if (n < MinSeparate || !obj)
    return false;
  uint64_t o = obj->getZExtValue();
  if (o == 0 || o >= objects.size())
    return false;
  unsigned shift = shifts.lookup(o);
  Term elem = byte;
  for (unsigned j = 1; j < 1u << shift; ++j)
    elem = t.concat(byte, elem);
  return applyRange(st, o, p, n, "fill",
                    [elem](const Term &, const Term &) { return elem; });
}

// Byte at a little-endian offset within a repeated element. Power-of-two
// widths need only the low index bits, even for a symbolic runtime word.
static Term elementByte(encode::Terms &t, Term elem, Term d) {
  unsigned bytes = elem.width() / 8;
  if (bytes == 1)
    return elem;
  Term index = isPowerOf2_64(bytes) ? t.extract(d, Log2_32(bytes) - 1, 0)
                                    : t.urem(d, t.bv(bytes, d.width()));
  Term r = t.extract(elem, elem.width() - 1, elem.width() - 8);
  for (unsigned i = bytes - 1; i-- > 0;)
    r = t.ite(t.eq(index, t.bv(i, index.width())), t.extract(elem, 8 * i + 7, 8 * i), r);
  return r;
}

bool Memory::fillElementRange(State &st, Term p, Term elem, uint64_t stride, uint64_t count) {
  unsigned elemBytes = elem.width() / 8;
  uint64_t total = count * stride;
  if (total < MinSeparate || elemBytes != stride)
    return false;
  if (const APInt *cv = t.constant(elem)) {
    uint64_t b0 = cv->extractBitsAsZExtValue(8, 0);
    bool uniform = true;
    for (unsigned i = 1; i < elemBytes; ++i)
      if (cv->extractBitsAsZExtValue(8, 8 * i) != b0) {
        uniform = false;
        break;
      }
    if (uniform) {
      fillOrSet(st, p, t.bv(b0, 8), total);
      return true;
    }
  }
  std::optional<Key> k = key(p);
  if (!k || k->first == 0 || k->first >= objects.size())
    return false;
  uint64_t o = k->first;
  unsigned shift = shifts.lookup(o);
  if (shift) {
    if (elemBytes != (1u << shift) || (k->second & (elemBytes - 1)) != 0)
      return false;
    const APInt *size = t.constant(objects[o].size);
    if (k->second == 0 && size && *size == total) {
      st.known.eraseObject(o);
      SMTSortRef index = s.mkBVSort(ptrBits - shift);
      st.separate.set({o, 0}, {t.constArray(index, elem), t.bv(IntProvenance, ObjBits)});
      return true;
    }
    return applyRange(st, o, p, total, "fill",
                      [elem](const Term &, const Term &) { return elem; });
  }
  return applyRange(st, o, p, total, "fill",
                    [this, elem](const Term &, const Term &d) {
                      return elementByte(t, elem, d);
                    });
}

bool Memory::havocRange(State &st, uint64_t o, Term p, uint64_t n, Term prov) {
  st.predicateCounts.clear();
  return applyRange(st, o, p, n, "havoc", {}, prov);
}

void Memory::havoc(State &st, Term p, std::optional<uint64_t> n, bool environment) {
  st.predicateCounts.clear();
  havocWith(st, p, n, t.bv(environment ? EnvProvenance : IntProvenance, ObjBits), true);
}

std::vector<std::pair<const GlobalVariable *, Term>> Memory::readOnly(Term p) {
  std::vector<std::pair<const GlobalVariable *, Term>> r;
  for (uint64_t o : candidates(p, false))
    if (o < objects.size())
      if (auto *g = dyn_cast_or_null<GlobalVariable>(objects[o].constant))
        r.push_back({g, into(p, o)});
  return r;
}

// Each choice once: the choices that joins share make a DAG, which a walk
// as a tree would visit exponentially often (#509).
Term Memory::into(Term obj, uint64_t o, bool integers,
                   const llvm::DenseMap<const void *, Term> *heapSelectors) {
  bool heapTarget = heapSelectors && o < objects.size() && objects[o].kind == Kind::Heap;
  llvm::DenseMap<const void *, Term> memo;
  std::function<Term(Term)> walk = [&](Term e) {
    Term c, x, y;
    // Split choices of whole pointers before projecting their object IDs.
    if (e.width() != ObjBits && !t.choice(e, c, x, y))
      e = object(e);
    if (heapTarget)
      if (Term smaller = heapSelectors->lookup(e.id()))
        return into(smaller, o, integers);
    if (fromInteger.count(e.id()))
      return integers ? t.eq(e, t.bv(o, ObjBits)) : t.boolean(false);
    if (!t.projectedChoice(e, c, x, y))
      return t.eq(e, t.bv(o, ObjBits));
    if (Term r = memo.lookup(e.id()))
      return r;
    Term r = t.ite(c, walk(x), walk(y));
    memo[e.id()] = r;
    return r;
  };
  return walk(obj);
}

void Memory::appendExposedObjects(llvm::SmallVectorImpl<Term> &roots) {
  for (uint64_t id : ArrayRef(exposedObjects).drop_front())
    if (objects[id].kind != Kind::Code)
      roots.push_back(ptr(t.bv(id, ObjBits), t.bv(0, ptrBits)));
}

llvm::SmallVector<Term, 8> Memory::loopCallObjects(const State &st, ArrayRef<Term> roots) {
  // Enumerate each prefix only when reached. The guarded SCC analysis
  // still needs explicit edges for its incoming conditions.
  llvm::DenseMap<uint64_t, uint64_t> prefixes;
  auto edges = pointers(st, false, false, nullptr, &prefixes);
  uint64_t nextObject = 1;
  llvm::DenseSet<uint64_t> seen;
  SmallVector<uint64_t, 8> pending;
  for (Term p : roots)
    for (uint64_t id : candidates(p))
      if (seen.insert(id).second)
        pending.push_back(id);
  SmallVector<Term, 8> result;
  while (!pending.empty()) {
    uint64_t id = pending.pop_back_val();
    // Candidates include the raw tags behind a guarded pointer decode.
    // Only the decoded alternatives name objects in the graph.
    if (provenanceTag(id))
      continue;
    if (isSuperNode(id)) {
      if (auto it = prefixes.find(id); it != prefixes.end()) {
        for (; nextObject < it->second && nextObject < objects.size(); ++nextObject)
          if (!fieldOwners.count(nextObject) && seen.insert(nextObject).second)
            pending.push_back(nextObject);
        continue;
      }
      if (auto found = edges.find(id); found != edges.end())
        for (const auto &[next, condition] : found->second)
          if (seen.insert(next).second)
            pending.push_back(next);
      continue;
    }
    if (id >= objects.size())
      throw Unsupported("a loop asm write into an unknown object");
    // Field storage shares its containing object's pointer edges. Include
    // the owner so forgetting a field cannot hide an edge in a later header.
    if (auto owner = fieldOwners.find(id); owner != fieldOwners.end())
      if (seen.insert(owner->second).second)
        pending.push_back(owner->second);
    // Constant objects can carry pointers too: follow before skipping writes.
    auto found = edges.find(id);
    if (found != edges.end())
      for (const auto &[next, condition] : found->second)
        if (seen.insert(next).second)
          pending.push_back(next);
    result.push_back(ptr(t.bv(id, ObjBits), t.bv(0, ptrBits)));
  }
  return result;
}

Term Memory::headerTag(Term choice) {
  uint64_t count = objects.size();
  // Register choice itself so collectCandidates still finds private objects
  // even if Terms::ite rewrites an outer ite(c, tag, fallback).
  headerTags.try_emplace(choice.id(), HeaderTagEntry{choice, count});
  Term valid = t.ult(choice, t.bv(count, ObjBits));
  for (const auto &[fieldId, owner] : fieldOwners)
    if (fieldId < count)
      valid = t.land(valid, t.lnot(t.eq(choice, t.bv(fieldId, ObjBits))));
  Term fallback = t.bv(IntProvenance, ObjBits);
  if (trackGarbage) {
    Term garbage = t.bv(GarbageProvenance, ObjBits);
    fallback = t.ite(t.eq(choice, garbage), garbage, fallback);
  }
  return t.ite(valid, choice, fallback);
}

Term Memory::headerPointer() {
  std::string name = "pre.pointer#" + std::to_string(fresh++);
  Term bits = t.symbol(name + ".bits", s.mkBVSort(ptrBits));
  Term tag = headerTag(t.symbol(name + ".tag", s.mkBVSort(ObjBits)));
  // A pointer made from integer bits uses the ordinary integer conversion.
  // For actual provenance, every offset (including one-past) is possible.
  return t.ite(t.eq(tag, t.bv(IntProvenance, ObjBits)), fromAddress(bits), ptr(tag, bits));
}

Term Memory::historical(Term p) {
  Term any = t.boolean(false);
  for (uint64_t id : history)
    any = t.lor(any, t.eq(object(p), t.bv(id, ObjBits)));
  return any;
}

void Memory::havocHistory(State &st, ArrayRef<unsigned> partitions) {
  SmallVector<Term, 8> roots;
  for (unsigned index : partitions) {
    if (index >= history.size())
      throw Unsupported("historical partition outside the active header");
    roots.push_back(ptr({history[index], 0}));
  }
  // Exact roots select only historical rows. Header provenance includes
  // every concrete object and historical site, even private objects. A
  // fresh row per observation must not inherit a previous strong store.
  havocHeader(st, roots, false, 0, false);
}

Term Memory::historicalLeak() {
  // Even if every surviving reference names a released generation, another
  // allocation at the very same site may be live and entirely unreachable.
  return history.empty() ? t.boolean(false)
                         : t.symbol("history.lost#" + std::to_string(fresh++), s.mkBoolSort());
}

Term Memory::heapRange(Term base, uint64_t delta, uint64_t bytes) {
  Term c, x, y;
  while (t.choice(base, c, x, y)) {
    int pick = side(c, false);
    if (pick < 0)
      return {};
    base = pick ? x : y;
  }
  auto k = key(base);
  if (trackInit || !k || !k->first || k->first >= objects.size() ||
      objects[k->first].kind != Kind::Heap || fieldStorage.count(k->first) ||
      fieldOwners.count(k->first) || shifts.lookup(k->first) || hasHistory())
    return {};
  auto *size = t.constant(objects[k->first].size);
  if (!size || size->ult(k->second) || size->getZExtValue() - k->second < delta ||
      size->getZExtValue() - k->second - delta < bytes)
    return {};
  return ptr({k->first, k->second + delta});
}

bool Memory::havocHeader(State &st, ArrayRef<Term> roots, bool unknown,
                         unsigned sites, bool releases, ArrayRef<Term> slots,
                         ArrayRef<HeaderRange> ranges, ArrayRef<HeaderStore> stores,
                         ArrayRef<Term> callSources, unsigned stackSites) {
  st.predicateCounts.clear();
  st.scForwardable = {}; // An arbitrary effect has no ledger certificate.
  DenseSet<uint64_t> targets;
  for (Term root : roots) {
    bool unresolved = false;
    for (uint64_t id : candidates(root, true, &unresolved)) {
      if (id >= objects.size()) {
        unknown = true;
        break;
      }
      targets.insert(id);
      if (auto owner = fieldOwners.find(id); owner != fieldOwners.end())
        targets.insert(owner->second);
    }
    unknown |= unresolved;
  }
  // A subsequent indirect write through a slot can reach its entry
  // value (already in roots) or any new value stored there. Check the
  // entire union against every slot before changing any memory.
  if (!stores.empty() && !unknown) {
    DenseSet<Key> loaded;
    SmallVector<Key, 8> offsets;
    for (Term slot : slots) {
      if (auto src = key(slot)) {
        loaded.insert(*src);
        offsets.push_back(*src);
      } else
        unknown = true;
    }
    for (auto [slot, value] : stores) {
      auto k = key(slot);
      if (!k || !k->first || k->first >= objects.size() ||
          objects[k->first].kind != Kind::Static || fieldOwners.count(k->first) ||
          fieldStorage.count(k->first) || shifts.lookup(k->first) || trackInit) {
        unknown = true;
        break;
      }
      offsets.push_back(*k);
      // New allocations (including failure) are covered below.
      if (value && loaded.contains(*k)) {
        auto target = key(value);
        if (!target)
          unknown = true;
        else
          targets.insert(target->first);
      }
    }
    // Partial overlaps can synthesize a different pointer from pieces
    // of two stores. Coincident slots have a single last writer.
    llvm::sort(offsets);
    for (size_t i = 1; i < offsets.size(); ++i) {
      auto [id, off] = offsets[i];
      auto [prev, start] = offsets[i - 1];
      if (id == prev && off != start && off - start < ptrBits / 8)
        unknown = true;
    }
    for (auto [id, off] : offsets)
      if (targets.contains(id))
        unknown = true;
  }
  SmallVector<Key, 8> sources;
  for (Term slot : slots) {
    const APInt *id = t.constant(object(slot));
    if (!id || targets.contains(id->getZExtValue()))
      unknown = true;
    if (!ranges.empty() && !unknown) {
      if (auto src = key(slot))
        sources.push_back(*src);
      else
        unknown = true;
    }
  }
  if (!unknown && !sources.empty()) {
    // All slots have pointer width. Find the first slot whose last byte
    // could touch this write, then test its start against the write end.
    llvm::sort(sources);
    const uint64_t last = ptrBits / 8 - 1;
    for (auto [p, bytes] : ranges) {
      auto dst = key(p);
      if (!dst || bytes > UINT64_MAX - dst->second) {
        unknown = true;
        break;
      }
      auto [id, off] = *dst;
      auto it = llvm::lower_bound(sources, Key{id, off > last ? off - last : 0});
      if (it != sources.end() && it->first == id && it->second < off + bytes) {
        unknown = true;
        break;
      }
    }
  }
  // The walker has already enumerated the whole-slot writers of
  // callback sources with possibleStores. A different writer can
  // redirect any later call, invalidating even the provenance bound.
  for (Term slot : callSources) {
    auto src = key(slot);
    if (!src || targets.contains(src->first) || !ranges.empty() || sites || stackSites || releases)
      unknown = true;
  }
  // A failed allocator returns null. An unchecked write through that
  // result, including one reached through a wrapper, can hit object 0.
  if (sites)
    targets.insert(0);
  for (unsigned i = 0; i < sites + stackSites; ++i) {
    // This is a tag, not one concrete block shared by every old pointer.
    // Do not consume address space or require an allocation to succeed.
    auto size = t.symbol("history.size#" + std::to_string(fresh++), s.mkBVSort(ptrBits));
    bool stack = i >= sites;
    allocate(size, 1, t.boolean(false), true, stack ? Kind::Stack : Kind::Heap, &st);
    history.push_back(objects.size() - 1);
    targets.insert(history.back());
    if (stack) {
      markPossiblyFreed(objects.size() - 1);
      st.deadThrough = std::max(st.deadThrough, history.back());
      st.dead = t.store(st.dead, t.bv(history.back(), ObjBits), t.boolean(true));
      objects.back().everDead = true;
    }
  }
  if (releases || sites) {
    for (uint64_t id = firstHeap; id < objects.size(); ++id) {
      if (objects[id].kind != Kind::Heap)
        continue;
      markPossiblyFreed(id);
      st.deadThrough = std::max(st.deadThrough, id);
      auto dead = t.symbol("history.dead#" + std::to_string(fresh++), s.mkBoolSort());
      st.dead = t.store(st.dead, t.bv(id, ObjBits), dead);
      objects[id].everDead = true;
    }
    if (reuseFreed)
      st.heapFreed = t.symbol("history.freed#" + std::to_string(fresh++), s.mkBoolSort());
  }
  // A full-width store of a fixed address or null updates data and
  // provenance together. Independent choices retain the entry bytes
  // and every possible last store. Allocation results use the ordinary
  // whole-object havoc, without choosing one historical generation.
  if (!unknown)
    for (auto [slot, value] : stores) {
      if (!value) {
        targets.insert(key(slot)->first);
        continue;
      }
      Term take = t.symbol("pre.store#" + std::to_string(fresh++), s.mkBoolSort());
      Term bits = address(value);
      for (unsigned i = 0; i < ptrBits / 8; ++i) {
        Term at = bytePtr(slot, i);
        auto old = readByte(st, at);
        Term data = t.extract(bits, i * 8 + 7, i * 8);
        writeByte(st, at, {t.ite(take, data, old.data), t.ite(take, object(value), old.prov)});
      }
    }
  if (targets.empty() && ranges.empty() && !unknown)
    return true;
  // All partitions share this selector array, indexed by the full
  // (object, offset) pair. Different bytes never share a choice by fiat.
  std::string name = "pre.memory#" + std::to_string(fresh++);
  auto tags = s.mkArraySort(pointerSort(), s.mkBVSort(ObjBits));
  Term selectors = t.symbol(name + ".tags", tags);
  uint64_t count = objects.size();
  llvm::SmallVector<uint64_t, 4> excluded;
  for (const auto &[fieldId, owner] : fieldOwners)
    if (fieldId < count)
      excluded.push_back(fieldId);
  Term prov = t.lambda(tags, name + ".provenance",
                       [this, selectors, count, excluded = std::move(excluded)](Term j) {
    Term choice = t.select(selectors, j);
    Term valid = t.ult(choice, t.bv(count, ObjBits));
    for (uint64_t fieldId : excluded)
      valid = t.land(valid, t.lnot(t.eq(choice, t.bv(fieldId, ObjBits))));
    Term fallback = t.bv(IntProvenance, ObjBits);
    if (trackGarbage) {
      Term garbage = t.bv(GarbageProvenance, ObjBits);
      fallback = t.ite(t.eq(choice, garbage), garbage, fallback);
    }
    return t.ite(valid, choice, fallback);
  });
  // Register both prov and the selector array so collectCandidates resolves
  // select(selectors, j) even after Terms::ite rewrites the outer tag ite.
  auto &selBelow = provenanceEdges(selectors);
  selBelow.array = selectors;
  selBelow.allObjectsUpTo = count;
  auto &below = provenanceEdges(prov);
  below.array = prov;
  below.allObjectsUpTo = count;
  Term shared = t.symbol(name + ".data", s.mkArraySort(pointerSort(), s.mkBVSort(8)));
  if (!unknown)
    for (auto [p, bytes] : ranges)
      for (uint64_t i = 0; i < bytes; ++i) {
        Term at = bytePtr(p, i);
        writeByte(st, at, {t.select(shared, at), t.select(prov, at)});
      }
  Term init;
  std::shared_ptr<llvm::DenseSet<uint64_t>> havocedInit;
  if (trackInit) {
    init = t.symbol(name + ".init", s.mkArraySort(pointerSort(), s.mkBoolSort()));
    havocedInit = std::make_shared<llvm::DenseSet<uint64_t>>();
  }
  for (uint64_t id = 0; id < count; ++id) {
    if ((!unknown && !targets.contains(id)) || objects[id].constant || fieldOwners.count(id))
      continue;
    // Full-address partitions use disjoint indices (object, offset).
    // One arbitrary array supplies independent bytes for every such pair.
    // Keep separate map entries so later writes still update one partition.
    // A projected index can alias another object's offset and needs its
    // own array, as do the owner and partitions of split fields.
    if (!owned.count(id) && !shifts.lookup(id) && !fieldStorage.count(id)) {
      if (trackInit)
        markInitialisedObject(st, id);
      st.known.eraseObject(id);
      st.separate.set({id, 0}, {shared, prov});
    } else
      havocObject(st, id, prov, true);
    if (trackInit) {
      // A byte copy can reset even an initially true flag. Retain only
      // the flags of objects outside the write set.
      st.objInit.eraseObject(id);
      st.initFlushed.set({id, 0}, true);
      havocedInit->insert(id);
    }
  }
  if (trackInit && !havocedInit->empty()) {
    Term prev = st.init;
    st.init = t.lambda(s.mkArraySort(pointerSort(), s.mkBoolSort()),
                       name + ".init.merged", [this, init, prev, havocedInit, count](Term j) {
      Term obj = object(j);
      if (const APInt *c = t.constant(obj))
        return havocedInit->contains(c->getZExtValue()) ? t.select(init, j) : t.select(prev, j);
      Term in;
      if (havocedInit->size() > count / 2) {
        in = t.ult(obj, t.bv(count, ObjBits));
        for (uint64_t id = 0; id < count; ++id)
          if (!havocedInit->contains(id))
            in = t.land(in, t.lnot(t.eq(obj, t.bv(id, ObjBits))));
      } else {
        in = t.boolean(false);
        for (uint64_t id : *havocedInit)
          in = t.lor(in, t.eq(obj, t.bv(id, ObjBits)));
      }
      if (t.isFalse(in))
        return t.select(prev, j);
      Term value = t.select(init, j);
      return t.isTrue(in) ? value : t.ite(in, value, t.select(prev, j));
    }, prev, [this, havocedInit](const Term &j) {
      if (const APInt *c = t.constant(object(j)))
        return !havocedInit->contains(c->getZExtValue());
      return false;
    });
  }
  return !unknown;
}

void Memory::havocLoopCall(State &st, ArrayRef<Term> ps) {
  st.predicateCounts.clear();
  st.scForwardable = {}; // An arbitrary effect has no ledger certificate.
  if (ps.empty())
    return;
  // A previous iteration may have skipped the asm, leaving some bytes
  // unwritten. Integer provenance alone would lose invalid-pointer checks.
  unsigned width = std::max(1u, llvm::Log2_64_Ceil(ps.size() + 1 + trackGarbage));
  SmallVector<uint64_t, 8> pending;
  for (Term p : ps) {
    uint64_t id = t.constant(object(p))->getZExtValue();
    if (!objects[id].constant) {
      havocObject(st, id, t.bv(EnvProvenance, ObjBits));
      pending.push_back(id);
    }
  }
  llvm::DenseSet<uint64_t> seen;
  while (!pending.empty()) {
    uint64_t id = pending.pop_back_val();
    if (!seen.insert(id).second)
      continue;
    if (auto fields = fieldStorage.find(id); fields != fieldStorage.end())
      for (const FieldStorage &field : fields->second.fields)
        pending.push_back(field.object);
    if (shifts.lookup(id))
      continue; // Element arrays cannot contain pointers.
    SMTSortRef index = owned.count(id) ? s.mkBVSort(ptrBits) : pointerSort();
    std::string name = "loop_asm_provenance#" + std::to_string(fresh++);
    Term selectors = t.symbol(name, s.mkArraySort(index, s.mkBVSort(width)));
    State::Cell cell = *st.separate.find({id, 0});
    // Independent choices per byte and object cover mixed pointers already
    // present at the header, as well as different histories of asm calls.
    cell.prov = t.lambda(s.mkArraySort(index, s.mkBVSort(ObjBits)), name + ".ids",
                         [this, selectors, targets = std::vector<Term>(ps.begin(), ps.end()),
                          width](Term j) {
                           Term pick = t.select(selectors, j);
                           Term value = t.bv(EnvProvenance, ObjBits);
                           unsigned tag = 0;
                           if (trackGarbage)
                             value = t.ite(t.eq(pick, t.bv(++tag, width)),
                                           t.bv(GarbageProvenance, ObjBits), value);
                           for (Term p : targets)
                             value = t.ite(t.eq(pick, t.bv(++tag, width)), object(p), value);
                           return value;
                         });
    // Each possible edge is unconditional in the conservative graph. A
    // fresh selector here would be unrelated to the bytes' selectors and
    // could incorrectly suppress a subsequent body call's writes. A
    // possible target still cannot keep an allocation alive on exit.
    auto &below = provenanceEdges(cell.prov);
    below.array = cell.prov;
    for (Term p : ps)
      below.edges.push_back({t.constArray(index, object(p)), std::nullopt,
                             owned.count(id) != 0, std::nullopt, true});
    st.separate.set({id, 0}, cell);
  }
}

void Memory::havocCall(State &st, llvm::ArrayRef<Term> written,
                       llvm::ArrayRef<Term> read, bool reach, bool independentProvenance) {
  st.predicateCounts.clear();
  st.scForwardable = {}; // An arbitrary effect has no ledger certificate.
  // Pointer propagation combines many transient path guards. Keep only
  // the guards that survive merging in the backend.
  auto deferred = t.deferJoins();
  std::vector<Term> ps(written.begin(), written.end());
  ps.insert(ps.end(), read.begin(), read.end());
  // For each pointer, the objects it may point into, and each object
  // reached through stored pointers from where it points, in st as the
  // call finds it, with where the call reaches it: where the pointer
  // points into a root it is reached from and an object reached holds a
  // pointer to it (#505).
  // Each object written by the call, with the combined condition under which
  // any argument or reached path writes it. Merging targets across all pointers
  // avoids stacking multiple fresh havoc arrays for the same object in one call.
  llvm::MapVector<uint64_t, Term> havocTargets;
  llvm::DenseMap<uint64_t, llvm::DenseSet<const void *>> targetSeen;
  auto addCond = [&](Term &dst, const Term &cond) {
    if (t.isFalse(cond) || t.isTrue(dst) || t.entailsFast(cond, dst))
      return;
    dst = t.joinGuards(dst, cond);
  };
  auto addTarget = [&](uint64_t x, const Term &cond) {
    if (x >= objects.size() || objects[x].constant || t.isFalse(cond))
      return;
    if (!targetSeen[x].insert(cond.id()).second)
      return;
    auto [it, inserted] = havocTargets.insert({x, cond});
    if (!inserted)
      addCond(it->second, cond);
  };
  // The objects the call may hold a pointer to, with where: those it gets
  // a pointer into, exposed (it can store no other: the rest were passed
  // where LLVM says nothing is captured), and those reached.
  llvm::MapVector<uint64_t, Term> held;
  llvm::DenseMap<uint64_t, llvm::DenseSet<const void *>> heldSeen;
  auto hold = [&](uint64_t x, const Term &where) {
    if (t.isFalse(where) || !heldSeen[x].insert(where.id()).second)
      return;
    auto [it, inserted] = held.insert({x, where});
    if (!inserted)
      addCond(it->second, where);
  };
  // Collect root conditions across all pointers ps: start[r] is where any
  // pointer in ps points into r (non-null for r == 0).
  llvm::MapVector<uint64_t, Term> start;
  llvm::DenseMap<uint64_t, llvm::DenseSet<const void *>> startSeen;
  for (size_t i = 0; i < ps.size(); ++i) {
    if (i < written.size())
      noteWrite(st, ps[i]);
    if (t.isTrue(t.eq(ps[i], null())))
      continue;
    auto rs = candidates(ps[i]);
    if (i < written.size()) {
      if (const APInt *obj = t.constant(object(ps[i]))) {
        uint64_t o = obj->getZExtValue();
        std::optional<Key> k = key(ps[i]);
        if (!(o == 0 && k && k->second == 0))
          addTarget(o, t.boolean(true));
      } else {
        Term objTerm = object(ps[i]);
        for (uint64_t o : rs) {
          Term cond = t.eq(objTerm, t.bv(o, ObjBits));
          if (o == 0)
            cond = t.land(cond, t.lnot(isNull(ps[i])));
          addTarget(o, cond);
        }
      }
    }
    for (uint64_t r : rs) {
      Term root = rs.size() == 1 ? t.boolean(true) : t.eq(object(ps[i]), t.bv(r, ObjBits));
      if (r == 0)
        root = t.land(root, t.lnot(isNull(ps[i])));
      if (t.isFalse(root))
        continue;
      if (r < objects.size() && objects[r].exposed)
        hold(r, root);
      if (startSeen[r].insert(root.id()).second) {
        auto [it, inserted] = start.insert({r, root});
        if (!inserted)
          addCond(it->second, root);
      }
    }
  }
  llvm::DenseMap<uint64_t, llvm::DenseMap<uint64_t, Term>> to;
  if (reach && !start.empty())
    to = pointers(st);
  if (reach && !start.empty()) {
    // Condense all nodes reachable from any root into strongly connected
    // components once (Tarjan) and propagate reachability conditions in a
    // single topological pass. Every path reaching u by at least one edge
    // either enters u's SCC directly at u (entry[u]) or enters/starts in the
    // SCC (cActive) and arrives via an internal edge into u (internalIn[u]).
    llvm::DenseMap<uint64_t, unsigned> index, low, compOf;
    llvm::DenseSet<uint64_t> onStack;
    llvm::SmallVector<uint64_t, 16> tarjanStack;
    std::vector<llvm::SmallVector<uint64_t, 4>> sccs;
    unsigned nextIdx = 0;
    std::function<void(uint64_t)> strongConnect = [&](uint64_t v) {
      index[v] = low[v] = nextIdx++;
      tarjanStack.push_back(v);
      onStack.insert(v);
      if (auto it = to.find(v); it != to.end()) {
        for (const auto &[w, cond] : it->second) {
          if (t.isFalse(cond))
            continue;
          if (!index.count(w)) {
            strongConnect(w);
            low[v] = std::min(low[v], low[w]);
          } else if (onStack.count(w)) {
            low[v] = std::min(low[v], index[w]);
          }
        }
      }
      if (low[v] == index[v]) {
        unsigned cid = sccs.size();
        sccs.emplace_back();
        while (true) {
          uint64_t w = tarjanStack.pop_back_val();
          onStack.erase(w);
          compOf[w] = cid;
          sccs.back().push_back(w);
          if (w == v)
            break;
        }
      }
    };
    for (const auto &[r, cond] : start) {
      if (t.isFalse(cond))
        continue;
      if (auto it = to.find(r); it != to.end())
        for (const auto &[w, eCond] : it->second)
          if (!t.isFalse(eCond) && !index.count(w))
            strongConnect(w);
    }

    std::vector<Term> cActive(sccs.size(), t.boolean(false));
    llvm::DenseMap<uint64_t, Term> entry;
    llvm::DenseMap<uint64_t, llvm::DenseSet<const void *>> entrySeen;

    auto addEntry = [&](uint64_t w, const Term &cond) {
      if (t.isFalse(cond))
        return;
      unsigned cid = compOf.at(w);
      addCond(cActive[cid], cond);
      if (!entrySeen[w].insert(cond.id()).second)
        return;
      auto [it, inserted] = entry.try_emplace(w, cond);
      if (!inserted)
        addCond(it->second, cond);
    };

    // Seed reachability from start's outgoing edges rather than activating
    // start's own SCC directly, so an unconditional root in a cycle with an
    // infeasible outgoing edge cannot bypass that edge.
    for (const auto &[r, sCond] : start) {
      if (t.isFalse(sCond))
        continue;
      if (auto it = to.find(r); it != to.end())
        for (const auto &[w, eCond] : it->second)
          if (Term step = t.land(sCond, eCond); !t.isFalse(step))
            addEntry(w, step);
    }

    // Tarjan outputs SCCs in reverse topological order; walk backwards.
    for (size_t cid = sccs.size(); cid-- > 0;) {
      Term compCond = cActive[cid];
      if (t.isFalse(compCond))
        continue;
      llvm::DenseMap<uint64_t, Term> internalIn;
      llvm::DenseMap<uint64_t, llvm::DenseSet<const void *>> internalSeen;
      for (uint64_t u : sccs[cid]) {
        auto it = to.find(u);
        if (it == to.end())
          continue;
        for (const auto &[w, cond] : it->second) {
          if (t.isFalse(cond) || compOf.at(w) != cid)
            continue;
          if (!internalSeen[w].insert(cond.id()).second)
            continue;
          auto [inIt, inserted] = internalIn.try_emplace(w, cond);
          if (!inserted)
            addCond(inIt->second, cond);
        }
      }
      for (uint64_t u : sccs[cid]) {
        Term reachIn = entry.lookup(u);
        if (!reachIn)
          reachIn = t.boolean(false);
        if (auto inIt = internalIn.find(u); inIt != internalIn.end())
          addCond(reachIn, t.land(compCond, inIt->second));
        if (t.isFalse(reachIn))
          continue;
        if (u < objects.size()) {
          addTarget(u, reachIn);
          hold(u, reachIn);
        }
        auto it = to.find(u);
        if (it == to.end())
          continue;
        for (const auto &[w, cond] : it->second) {
          if (t.isFalse(cond) || compOf.at(w) == cid)
            continue;
          addEntry(w, t.land(reachIn, cond));
        }
      }
    }
  }
  // Every object written may then hold a pointer to any of them, where the
  // call holds one, so that a later call reaches them again.
  auto provenance = [&] {
    Term prov = t.bv(EnvProvenance, ObjBits);
    // Only the arbitrary header must also cover bytes no call has
    // written yet. Keep ordinary body-call effects unchanged.
    bool unwritten = independentProvenance && trackGarbage;
    if (held.empty() && !unwritten)
      return prov;
    std::string id = std::to_string(fresh++);
    unsigned width = std::max(1u, llvm::Log2_64_Ceil(held.size() + 1 + unwritten));
    Term pick = t.symbol("havoc_provenance#" + id, s.mkBVSort(width));
    uint64_t tag = 0;
    if (unwritten)
      prov = t.ite(t.eq(pick, t.bv(++tag, width)), t.bv(GarbageProvenance, ObjBits), prov);
    llvm::SmallVector<HavocProvTarget, 4> provTargets;
    for (const auto &[x, where] : held) {
      Term arm = t.land(where, t.eq(pick, t.bv(++tag, width)));
      prov = t.ite(arm, t.bv(x, ObjBits), prov);
      if (x < objects.size())
        provTargets.push_back({x, where, arm});
    }
    if (!independentProvenance) {
      havocProv.try_emplace(prov.id(), HavocProvEntry{prov, std::move(provTargets)});
      return prov;
    }
    // Earlier iterations may have retained different pointers in different
    // bytes and objects. One shared selector cannot represent their union.
    Term choices = t.symbol("header_provenance_choices#" + id,
                            s.mkArraySort(pointerSort(), s.mkBVSort(width)));
    Term array = t.lambda(s.mkArraySort(pointerSort(), s.mkBVSort(ObjBits)),
                          "header_provenance#" + id,
                          [this, prov, pick, choices](Term j) {
                            return t.substitute(prov, pick, t.select(choices, j));
                          });
    // Reachability may conservatively follow every held destination.
    SmallVector<ProvEdge, 2> edges;
    for (const auto &[x, where] : held) {
      Term single = t.ite(where, t.bv(x, ObjBits), t.bv(EnvProvenance, ObjBits));
      if (x < objects.size())
        havocProv.try_emplace(single.id(), HavocProvEntry{single, {{x, where, where}}});
      edges.push_back({t.constArray(pointerSort(), single),
                       std::nullopt, false, std::nullopt, true});
    }
    provenanceEdges(array) = {array, std::move(edges), {}};
    return array;
  };
  Term prov = provenance();
  for (const auto &[x, in] : havocTargets) {
    if (t.isTrue(in)) {
      havocObject(st, x, prov);
      continue;
    }
    if (!owned.count(x) && !shifts.lookup(x) && !fieldStorage.count(x) && !trackInit &&
        st.known.objectSize(x) == 0) {
      const State::Cell *existing = st.separate.find({x, 0});
      State::Cell oldCell = existing ? *existing : State::Cell{st.data, st.prov};
      std::string id = std::to_string(fresh++);
      Term freshData = t.symbol("havoc#" + id, s.mkArraySort(pointerSort(), s.mkBVSort(8)));
      Term freshProv = prov.isBV() ? t.constArray(pointerSort(), prov) : prov;
      st.separate.set({x, 0}, {t.ite(in, freshData, oldCell.data),
                               t.ite(in, freshProv, oldCell.prov)});
      continue;
    }
    State a = st;
    havocObject(a, x, prov);
    st = ite(in, a, st);
  }
}

void Memory::havocWith(State &st, Term p, std::optional<uint64_t> n, Term prov,
                       bool constants) {
  st.predicateCounts.clear();
  noteWrite(st, p);
  Term c, x, y;
  if (n && t.split(p, c, x, y)) {
    if (int pick = side(c); pick >= 0) {
      havocWith(st, pick ? x : y, n, prov, constants);
      return;
    }
    State a = st, b = st;
    havocWith(a, x, n, prov, constants);
    havocWith(b, y, n, prov, constants);
    st = ite(c, a, b);
    return;
  }
  const APInt *obj = t.constant(object(p));
  if (!obj) { // each object p may point into, where it does
    Term objTerm = object(p);
    for (uint64_t o : candidates(p)) {
      if (o >= objects.size() || (objects[o].constant && !constants))
        continue;
      Term cond = t.eq(objTerm, t.bv(o, ObjBits));
      if (o == 0)
        cond = t.land(cond, t.lnot(isNull(p)));
      if (t.isFalse(cond))
        continue;
      if (t.isTrue(cond)) {
        if (!n)
          havocObject(st, o, prov);
        else
          havocWith(st, ptr(t.bv(o, ObjBits), offset(p)), n, prov, constants);
        return;
      }
      State a = st;
      if (!n)
        havocObject(a, o, prov);
      else
        havocWith(a, ptr(t.bv(o, ObjBits), offset(p)), n, prov, constants);
      st = ite(cond, a, st);
    }
    return;
  }
  uint64_t o = obj->getZExtValue();
  std::optional<Key> k = key(p);
  // Null writes nothing; any other pointer with object 0 is into the memory
  // outside the program, which the call may write as a whole.
  if (o >= objects.size() || (o == 0 && k && k->second == 0) ||
      (objects[o].constant && !constants))
    return;
  const APInt *size = t.constant(objects[o].size);
  if (n && !(k && k->second == 0 && size && *size == *n)) { // part of the object
    if (trackInit)
      writeInitRange(st, p, *n, t.boolean(true));
    if (havocRange(st, o, p, *n, prov))
      return;
    if (*n > MaxBytes)
      throw Unsupported("nondet contents for " + std::to_string(*n) + " bytes");
    prepare(st, p);
    for (uint64_t i = 0; i < *n; ++i)
      writeByte(st, bytePtr(p, i), {t.symbol("havoc#" + std::to_string(fresh++), s.mkBVSort(8)),
                                     prov});
    return;
  }
  havocObject(st, o, prov);
}

void Memory::havocObject(State &st, uint64_t o, Term prov, bool header) {
  st.predicateCounts.clear();
  invalidateSCForwarding(st, ptr({o, 0}));
  if (trackInit)
    markInitialisedObject(st, o);
  if (auto it = fieldStorage.find(o); it != fieldStorage.end())
    for (const FieldStorage &field : it->second.fields)
      havocObject(st, field.object, prov, header);
  unsigned shift = shifts.lookup(o); // an object of elements, as in fillObject
  SMTSortRef index = owned.count(o) ? s.mkBVSort(ptrBits - shift) : pointerSort();
  std::string id = std::to_string(fresh++);
  st.known.eraseObject(o);
  // Element partitions are certified scalar-only by the owner. Header
  // havoc can use that certificate. Preserve the external-call guard for
  // all other callers, which require a byte-level provenance array.
  if (shift && !prov.isBV() && !header)
    throw Unsupported("an arbitrary-header external havoc of an object of elements");
  Term bytes = shift ? t.bv(IntProvenance, ObjBits)
                     : prov.isBV() ? t.constArray(index, prov) : prov;
  if (!shift && !prov.isBV() && owned.count(o)) {
    bytes = t.lambda(s.mkArraySort(index, s.mkBVSort(ObjBits)),
                     "header_object_provenance#" + id, [this, prov, o](Term j) {
                       return t.select(prov, ptr(t.bv(o, ObjBits), j));
                     });
    provenanceEdges(bytes) = {bytes, {{prov, std::nullopt, false}}, {}};
  }
  st.separate.set({o, 0}, {t.symbol("havoc#" + id, s.mkArraySort(index, s.mkBVSort(8 << shift))),
                           bytes});
}

llvm::DenseMap<uint64_t, llvm::DenseMap<uint64_t, Term>> Memory::pointers(const State &st,
                                                                         bool integers,
                                                                         bool exact,
                                                                         llvm::function_ref<bool(uint64_t)> includeSource,
                                                                         llvm::DenseMap<uint64_t, uint64_t> *prefixes) {
  llvm::DenseMap<uint64_t, llvm::DenseMap<uint64_t, Term>> to;
  Term intProv = t.bv(IntProvenance, ObjBits);
  // A pointer read from memory may point to every exposed object, which
  // goes to an object once: each byte of a pointer copied may have a
  // provenance of its own.
  auto exposed = ArrayRef(exposedObjects).drop_front();
  llvm::DenseSet<uint64_t> holdsRead;
  bool usedExposedSuper = false;
  // The objects a byte of provenance prov may point to, for each object in,
  // with each provenance looked up once.
  llvm::DenseMap<const void *, std::pair<std::vector<uint64_t>, bool>> targets;
  ReadGroup reads;
  llvm::DenseMap<uint64_t, llvm::DenseSet<std::pair<uint64_t, const void *>>> seenEdges;
  auto edge = [&](uint64_t o, uint64_t x, const Term &cond) {
    if (t.isFalse(cond))
      return;
    if (!seenEdges[o].insert({x, cond.id()}).second)
      return;
    auto [it, inserted] = to[o].try_emplace(x, cond);
    if (!inserted && !t.isTrue(it->second) && !t.entailsFast(cond, it->second))
      it->second = t.joinGuards(it->second, cond);
  };
  // into() reuses the condition of each pointer choice as a term. Its
  // size need not count against the cost of projecting the selector onto
  // each candidate. Keep the original fallback for large array reads and
  // wide pointer-choice graphs, including selectors left by opaque calls.
  llvm::DenseMap<const void *, bool> projectable;
  auto splitProvenance = [&](Term prov) {
    if (exact || t.within(prov, MaxReachCondition, encode::Terms::Budget::ComparisonLeaves))
      return true;
    auto [it, inserted] = projectable.try_emplace(prov.id(), false);
    if (!inserted)
      return it->second;
    llvm::SmallVector<Term, 8> pending{prov};
    llvm::SmallPtrSet<const void *, MaxReachCondition> seen;
    while (!pending.empty()) {
      Term e = pending.pop_back_val(), c, a, b;
      if (!seen.insert(e.id()).second)
        continue;
      if (seen.size() > MaxReachCondition)
        return false;
      if (t.constant(e))
        continue;
      if (!t.projectedChoice(e, c, a, b))
        return false;
      pending.push_back(a);
      pending.push_back(b);
    }
    it->second = true;
    return true;
  };
  // Exact, a store at index holds the pointer in o only where index points
  // into o, and a pointer read from memory points to an exposed object only
  // where its provenance is that object (#764).
  auto add = [&](llvm::ArrayRef<uint64_t> in, const Term &prov, Term index = Term(),
                 Term path = Term()) {
    if (path && t.isFalse(path))
      return;
    if (auto hIt = havocProv.find(prov.id()); hIt != havocProv.end()) {
      bool guarded = exact && index && in.size() > 1;
      Term active = path ? path : t.boolean(true);
      for (uint64_t o : in) {
        Term lands = guarded ? into(index, o, integers) : t.boolean(true);
        Term base = t.land(active, lands);
        if (auto owner = fieldOwners.find(o); owner != fieldOwners.end())
          o = owner->second;
        for (const HavocProvTarget &target : hIt->second.targets)
          edge(o, target.object, t.land(base, exact ? target.exact : target.where));
      }
      return;
    }
    auto [it, inserted] = targets.try_emplace(prov.id());
    auto &[xs, read] = it->second;
    if (inserted)
      for (uint64_t x : candidates(prov, integers, &read, &reads))
        if ((x && x < objects.size()) || (exact && integers && x == uint32_t(AddressProvenance)))
          xs.push_back(x);
    bool small = splitProvenance(prov);
    bool guarded = exact && index && in.size() > 1;
    Term active = path ? path : t.boolean(true);
    for (uint64_t o : in) {
      Term lands = guarded ? into(index, o, integers) : t.boolean(true);
      Term base = t.land(active, lands);
      if (auto owner = fieldOwners.find(o); owner != fieldOwners.end())
        o = owner->second;
      for (uint64_t x : xs)
        edge(o, x, t.land(base, small ? into(prov, x, integers) : t.boolean(true)));
      if (read && exact)
        for (uint64_t x : exposed)
          edge(o, x, t.land(base, into(prov, x, integers)));
      else if (read && !exposed.empty()) {
        if (t.isTrue(base)) {
          if (holdsRead.insert(o).second) {
            edge(o, ExposedSuperNode, t.boolean(true));
            usedExposedSuper = true;
          }
        } else if (!holdsRead.count(o)) {
          edge(o, ExposedSuperNode, base);
          usedExposedSuper = true;
        }
      }
    }
  };
  // A pointer's bytes share one provenance: add each once per object.
  llvm::DenseSet<std::pair<uint64_t, const void *>> added;
  Term envProv = t.bv(EnvProvenance, ObjBits), noObjProv = t.bv(NoObjectProvenance, ObjBits),
       runtimeProv = t.bv(RuntimeProvenance, ObjBits);
  auto known = [&](Key k, const State::Cell &c) {
    if (c.prov != intProv && c.prov != envProv && c.prov != noObjProv && c.prov != runtimeProv &&
        added.insert({k.first, c.prov.id()}).second)
      add(k.first, c.prov);
  };
  if (includeSource) {
    CellMap::diff(leakKnown, st.known,
                  [&](Key k, const State::Cell *before, const State::Cell *after) {
      bool moved = !before || !after || before->prov != after->prov;
      if (moved)
        leakKnownProvenance.erase(k.first);
      if (moved || before->data != after->data)
        leakWhole.erase(k.first);
    });
    leakKnown = st.known;
    llvm::DenseSet<uint64_t> sources;
    st.known.forObjects([&](uint64_t o) {
      if (includeSource(o))
        sources.insert(o);
    });
    for (uint64_t o : sources) {
      auto [it, inserted] = leakKnownProvenance.try_emplace(o);
      if (inserted) {
        llvm::DenseSet<const void *> seen;
        st.known.forObject(o, [&](Key, const State::Cell &c) {
          if (seen.insert(c.prov.id()).second)
            it->second.push_back(c.prov);
        });
      }
      // Only the byte summary is shared. Candidate expansion and selectors
      // are rebuilt, since address exposure can grow without a memory write.
      for (Term prov : it->second)
        known({o, 0}, State::Cell{{}, prov});
    }
  } else {
    st.known.forEach(known);
  }
  // Summarize each provenance array (array, byOffset) at most once, factoring
  // out source/dest copy fan-out so many-to-many writeRange copies never
  // multiply the array DAG walk (#2245, #2282).
  struct PointerBag {
    llvm::DenseMap<uint64_t, Term> edges;
    Term readCond;
    Term lastProv, lastBase;
    llvm::SmallVector<std::pair<uint64_t, Term>, 2> headers;
  };
  // A provenance with many possible targets often contributes the same
  // guard to edges that already share a condition. Reuse the last ordered
  // join across that run, including its implication check.
  Term previous, incoming, joined;
  auto mergeEdge = [&](PointerBag &bag, uint64_t x, const Term &cond) {
    if (t.isFalse(cond))
      return;
    auto [it, inserted] = bag.edges.try_emplace(x, cond);
    if (inserted)
      return;
    Term &dst = it->second;
    if (dst != previous || cond != incoming) {
      previous = dst;
      incoming = cond;
      joined = t.isTrue(dst) || t.entailsFast(cond, dst) ? dst : t.joinGuards(dst, cond);
    }
    dst = joined;
  };
  auto mergeRead = [&](PointerBag &bag, const Term &cond) {
    if (t.isFalse(cond) || exposed.empty())
      return;
    if (!bag.readCond)
      bag.readCond = cond;
    else if (!t.isTrue(bag.readCond) && !t.entailsFast(cond, bag.readCond))
      bag.readCond = t.joinGuards(bag.readCond, cond);
  };
  auto mergeHeader = [&](PointerBag &bag, uint64_t upTo, const Term &cond) {
    if (t.isFalse(cond) || upTo <= 1)
      return;
    for (auto &[existingUpTo, existingCond] : bag.headers) {
      if (existingUpTo == upTo) {
        if (!t.isTrue(existingCond) && !t.entailsFast(cond, existingCond))
          existingCond = t.joinGuards(existingCond, cond);
        return;
      }
    }
    bag.headers.emplace_back(upTo, cond);
  };
  auto mergeBag = [&](PointerBag &dst, const PointerBag &src, const Term &weight) {
    if (t.isFalse(weight))
      return;
    bool trivial = t.isTrue(weight);
    for (const auto &[x, c] : src.edges)
      mergeEdge(dst, x, trivial ? c : t.land(weight, c));
    if (src.readCond)
      mergeRead(dst, trivial ? src.readCond : t.land(weight, src.readCond));
    for (const auto &[upTo, cond] : src.headers)
      mergeHeader(dst, upTo, trivial ? cond : t.land(weight, cond));
  };
  // An opaque call can write one provenance choice to many objects.
  // Carry its selector as one bag edge through merges and deferred copies.
  // Exact leak queries still project the selector onto each object.
  struct Fanout {
    const HavocProvEntry *choice;
    SmallVector<std::pair<uint64_t, Term>, 4> sources;
  };
  llvm::DenseMap<const void *, unsigned> groups;
  SmallVector<Fanout, 4> fanouts;
  constexpr uint64_t firstGroup = uint64_t(1) << ObjBits;
  auto addProvToBag = [&](PointerBag &bag, const Term &prov, const Term &base) {
    // Adjacent bytes of a pointer often contribute the same guarded edges.
    // Each bag belongs to one summary in this walk and only gains edges.
    if (t.isFalse(base) || (prov == bag.lastProv && base == bag.lastBase))
      return;
    bag.lastProv = prov;
    bag.lastBase = base;
    if (auto hIt = havocProv.find(prov.id()); hIt != havocProv.end()) {
      if (!exact && !prefixes) {
        auto [group, fresh] = groups.try_emplace(prov.id(), fanouts.size());
        if (fresh)
          fanouts.push_back({&hIt->second, {}});
        mergeEdge(bag, firstGroup + group->second, base);
        return;
      }
      for (const HavocProvTarget &target : hIt->second.targets)
        mergeEdge(bag, target.object, t.land(base, exact ? target.exact : target.where));
      return;
    }
    auto [it, inserted] = targets.try_emplace(prov.id());
    auto &[xs, read] = it->second;
    if (inserted)
      for (uint64_t x : candidates(prov, integers, &read, &reads))
        if ((x && x < objects.size()) || (exact && integers && x == uint32_t(AddressProvenance)))
          xs.push_back(x);
    bool small = splitProvenance(prov);
    for (uint64_t x : xs)
      mergeEdge(bag, x, small ? t.land(base, into(prov, x, integers)) : base);
    if (read && exact)
      for (uint64_t x : exposed)
        mergeEdge(bag, x, t.land(base, into(prov, x, integers)));
    else if (read && !exposed.empty())
      mergeRead(bag, base);
  };
  // A separate array indexed by whole pointers can retain stores to many
  // objects. Only the objects still using that array read its byObj bags.
  // Index all consumers before summarizing the first one, since several
  // partitions can share the same provenance root.
  using Consumers = llvm::DenseSet<std::pair<const void *, uint64_t>>;
  Consumers consumers;
  std::optional<Consumers> historical;
  st.separate.forEach([&](Key k, const State::Cell &c) {
    if (!shifts.count(k.first) && !owned.count(k.first) && c.prov != st.prov)
      consumers.insert({c.prov.id(), k.first});
  });

  struct ArraySummary {
    PointerBag allObj; // constArrays, byOffset arrays, or un-attributed copies
    llvm::DenseMap<uint64_t, PointerBag> byObj;
  };
  llvm::DenseMap<const void *, int8_t> choicePick;
  auto pickOf = [&](const Term &c) -> int {
    auto [it, inserted] = choicePick.try_emplace(c.id(), -2);
    if (inserted)
      it->second = static_cast<int8_t>(side(c));
    return it->second;
  };
  llvm::DenseMap<std::pair<const void *, unsigned>, std::unique_ptr<ArraySummary>> summaries;
  ArraySummary emptySummary;
  Term garbageProv = t.bv(GarbageProvenance, ObjBits);
  std::function<const ArraySummary &(const Term &, bool, bool, bool, std::optional<uint64_t>)>
      summarize = [&](const Term &rootArray, bool rootByOffset, bool allowConst, bool filterKnown,
                      std::optional<uint64_t> knownOwner) -> const ArraySummary & {
    std::pair<const void *, unsigned> sumKey{
        rootArray.id(), (rootByOffset ? 1u : 0u) | (filterKnown ? 2u : 0u)};
    if (Term f = t.filledWith(rootArray)) {
      if (f == intProv || f == envProv || f == noObjProv || f == runtimeProv || f == garbageProv)
        return emptySummary;
      if (!allowConst && !rootByOffset)
        throw Unsupported("memory whose provenance is not known");
      if (auto it = summaries.find(sumKey); it != summaries.end())
        return *it->second;
      auto resultPtr = std::make_unique<ArraySummary>();
      addProvToBag(resultPtr->allObj, f, t.boolean(true));
      return *summaries.try_emplace(sumKey, std::move(resultPtr)).first->second;
    }
    if (!knownOwner) {
      if (auto it = summaries.find(sumKey); it != summaries.end())
        return *it->second;
    }
    auto resultPtr = std::make_unique<ArraySummary>();
    ArraySummary &res = *resultPtr;
    // A copy reads the snapshot's allObj bag and, for a full-pointer
    // array, only its source object's bag. Index every historical reader
    // before caching the first summary. Several copies can read different
    // objects of the same snapshot even after those objects move.
    if (!filterKnown && !rootByOffset && !historical) {
      historical.emplace();
      auto record = [&](const ProvEdge &edge) {
        if (edge.fromObject && !edge.byOffset)
          historical->insert({edge.array.id(), *edge.fromObject});
      };
      for (const auto &item : provBelow) {
        for (const ProvEdge &edge : item.second.edges)
          record(edge);
        for (const ProvCopy &copy : item.second.copies)
          for (const ProvEdge &source : copy.sources)
            record(source);
      }
    }
    auto used = [&](uint64_t o) {
      if (rootByOffset)
        return true;
      if (!filterKnown)
        return historical->contains({rootArray.id(), o});
      return rootArray == st.prov || consumers.contains({rootArray.id(), o});
    };

    using LocalKey = std::pair<const void *, unsigned>;
    llvm::DenseMap<LocalKey, unsigned> parents;
    llvm::DenseMap<LocalKey, Term> terms;
    std::vector<LocalKey> stack;
    LocalKey rootKey{rootArray.id(), rootByOffset ? 1u : 0u};
    terms.try_emplace(rootKey, rootArray);
    stack.push_back(rootKey);

    auto skipSpeculative = [&](const ProvEdge &pe) {
      // The header alphabet is a may-set for call effects. A
      // guessed edge does not show that any byte keeps a heap
      // allocation alive. Drop it from the leak proof entirely.
      if (exact && pe.speculative)
        return true;
      return false;
    };

    // Only an index occurring in two distinct stores can hide an older
    // provenance. Number those indices densely during DAG discovery. Zero
    // denotes an index seen just once.
    llvm::DenseMap<const void *, size_t> repeated;
    size_t indexCount = 0;
    auto forEachLocalChild = [&](const LocalKey &u, const Term &e, auto &&fn) {
      Term a, i, v, c;
      if (t.stored(e, a, i, v)) {
        auto [it, first] = repeated.try_emplace(i.id(), 0);
        if (!first && !it->second)
          it->second = ++indexCount;
        fn(a, LocalKey{a.id(), u.second});
      } else if (t.choice(e, c, a, v)) {
        int pick = pickOf(c);
        if (pick >= 0) {
          const Term &live = pick ? a : v;
          fn(live, LocalKey{live.id(), u.second});
        } else {
          fn(a, LocalKey{a.id(), u.second});
          fn(v, LocalKey{v.id(), u.second});
        }
      } else if (auto it = provBelow.find(e.id()); it != provBelow.end()) {
        for (const ProvEdge &pe : it->second.edges) {
          if (skipSpeculative(pe))
            continue;
          if (!pe.fromObject)
            fn(pe.array, LocalKey{pe.array.id(), (u.second || pe.byOffset) ? 1u : 0u});
        }
      }
    };
    while (!stack.empty()) {
      LocalKey u = stack.back();
      stack.pop_back();
      Term e = terms.lookup(u);
      forEachLocalChild(u, e, [&](const Term &childTerm, const LocalKey &childKey) {
        ++parents[childKey];
        if (terms.try_emplace(childKey, childTerm).second)
          stack.push_back(childKey);
      });
    }

    llvm::DenseMap<LocalKey, llvm::SmallVector<Term, 4>> incoming;
    // A fork shares the bitmap of newer stores. At a join only stores
    // present on every live path can shadow an older one (#764). Compare
    // against a snapshot so updates leave the traversed trie untouched.
    using Written = Trie<uint64_t>;
    llvm::DenseMap<LocalKey, Written> written;
    std::vector<LocalKey> work;
    incoming[rootKey].push_back(t.boolean(true));
    written[rootKey] = {};
    if (!parents.lookup(rootKey))
      work.push_back(rootKey);

    auto deliver = [&](const LocalKey &childKey, const Term &cond,
                       auto &&w) {
      if (!t.isFalse(cond)) {
        incoming[childKey].push_back(cond);
        auto [it, first] = written.try_emplace(childKey, std::forward<decltype(w)>(w));
        if (!first) {
          Written &common = it->second;
          Written before = common;
          Written::diffLeft(before, w, [&](Key k, const uint64_t *a, const uint64_t *b) {
            uint64_t bits = b ? *a & *b : 0;
            if (bits)
              common.set(k, bits);
            else
              common.eraseRange(k.first, k.second, k.second);
          });
        }
      }
      if (--parents[childKey] == 0)
        work.push_back(childKey);
    };

    struct DeferredEdge {
      ProvEdge edge;
      Term path;
    };
    struct DeferredCopy {
      const ProvCopy *copy;
      Term path;
    };
    llvm::SmallVector<DeferredEdge, 4> deferredEdges;
    llvm::SmallVector<DeferredCopy, 4> deferredCopies;

    while (!work.empty()) {
      LocalKey u = work.back();
      work.pop_back();
      Term e = terms.lookup(u);
      Term path = t.boolean(false);
      if (auto inIt = incoming.find(u); inIt != incoming.end()) {
        for (size_t idx = inIt->second.size(); idx-- > 0;) {
          const Term &cond = inIt->second[idx];
          if (!t.isTrue(path) && !t.entailsFast(cond, path))
            path = t.joinGuards(path, cond);
          if (t.isTrue(path))
            break;
        }
        incoming.erase(inIt);
      }
      Written w;
      if (auto wIt = written.find(u); wIt != written.end()) {
        w = std::move(wIt->second);
        written.erase(wIt);
      }
      if (Term f = t.filledWith(e)) {
        if (t.isFalse(path))
          continue;
        if (f == intProv || f == envProv || f == noObjProv || f == runtimeProv || f == garbageProv)
          continue;
        if (!allowConst && !u.second)
          throw Unsupported("memory whose provenance is not known");
        addProvToBag(res.allObj, f, path);
        continue;
      }
      Term a, i, v, c;
      if (t.stored(e, a, i, v)) {
        if (!t.isFalse(path)) {
          if (size_t id = repeated.lookup(i.id())) {
            Key word{0, (id - 1) / 64};
            uint64_t mask = uint64_t(1) << ((id - 1) % 64);
            const uint64_t *bits = w.find(word);
            if (bits && (*bits & mask)) {
              deliver(LocalKey{a.id(), u.second}, path, std::move(w));
              continue;
            }
            w.set(word, (bits ? *bits : 0) | mask);
          }
          std::optional<Key> k = u.second ? std::nullopt : key(i);
          if (u.second && knownOwner) {
            if (const APInt *off = t.constant(i))
              k = Key{*knownOwner, off->getZExtValue()};
          }
          // Copy edges retain the old destination array for bytes outside the
          // range. Resolve constant root keys in current memory so an old
          // pointer inside the overwritten range cannot keep an allocation alive.
          bool knownByte = filterKnown && k && st.known.find(*k);
          if (filterKnown && k && !knownByte)
            v = readArrays(st, ptr(*k), ReadPart::Provenance).prov;
          if (v != intProv && v != envProv && v != noObjProv && v != runtimeProv &&
              !knownByte) {
            if (u.second) {
              addProvToBag(res.allObj, v, path);
            } else {
              auto cs = candidates(i);
              bool guarded = exact && cs.size() > 1;
              for (uint64_t o : cs) {
                if (!used(o))
                  continue;
                Term base = guarded ? t.land(path, into(i, o, integers)) : path;
                addProvToBag(res.byObj[o], v, base);
              }
            }
          }
        }
        deliver(LocalKey{a.id(), u.second}, path, std::move(w));
      } else if (t.choice(e, c, a, v)) {
        LocalKey ka{a.id(), u.second}, kv{v.id(), u.second};
        int pick = pickOf(c);
        if (pick >= 0) {
          deliver(pick ? ka : kv, path, std::move(w));
        } else if (t.isFalse(path)) {
          deliver(ka, path, Written{});
          deliver(kv, path, Written{});
        } else {
          deliver(ka, t.land(path, c), w);
          deliver(kv, t.land(path, t.lnot(c)), std::move(w));
        }
      } else if (auto it = provBelow.find(e.id()); it != provBelow.end()) {
        for (const ProvEdge &pe : it->second.edges) {
          if (skipSpeculative(pe))
            continue;
          if (!pe.fromObject) {
            deliver(LocalKey{pe.array.id(), (u.second || pe.byOffset) ? 1u : 0u}, path, Written{});
          } else if (!t.isFalse(path)) {
            deferredEdges.push_back({pe, path});
          }
        }
        if (!exact && it->second.allObjectsUpTo > 0 && !t.isFalse(path))
          mergeHeader(res.allObj, it->second.allObjectsUpTo, path);
        if (!t.isFalse(path))
          for (const ProvCopy &cp : it->second.copies)
            deferredCopies.push_back({&cp, path});
      } else if (!t.isFalse(path)) {
        throw Unsupported("memory whose provenance is not known");
      }
    }

    auto collectSource = [&](const ProvEdge &src, PointerBag &dst, const Term &weight) {
      if (skipSpeculative(src))
        return;
      // Copy sources are historical snapshots; never filter them against
      // current-state known bytes, which may have overwritten the source
      // after the copy (#2284, #2300).
      const ArraySummary &ss = summarize(src.array, src.byOffset, true, false, std::nullopt);
      mergeBag(dst, ss.allObj, weight);
      if (!src.byOffset && src.fromObject) {
        if (auto it = ss.byObj.find(*src.fromObject); it != ss.byObj.end())
          mergeBag(dst, it->second, weight);
      }
    };
    for (const DeferredEdge &de : deferredEdges) {
      if (rootByOffset || !de.edge.toObject)
        collectSource(de.edge, res.allObj, de.path);
      else
        collectSource(de.edge, res.byObj[*de.edge.toObject], de.path);
    }
    for (const DeferredCopy &dc : deferredCopies) {
      PointerBag srcUnion;
      Term always = t.boolean(true);
      for (const ProvEdge &src : dc.copy->sources)
        collectSource(src, srcUnion, always);
      if (srcUnion.edges.empty() && !srcUnion.readCond && srcUnion.headers.empty())
        continue;
      if (rootByOffset || dc.copy->dests.empty()) {
        mergeBag(res.allObj, srcUnion, dc.path);
      } else {
        for (uint64_t d : dc.copy->dests)
          if (used(d))
            mergeBag(res.byObj[d], srcUnion,
                     exact ? t.land(dc.path, t.eq(dc.copy->to, t.bv(d, ObjBits))) : dc.path);
      }
    }

    if (!knownOwner) {
      auto [it, inserted] = summaries.try_emplace(sumKey, std::move(resultPtr));
      return *it->second;
    }
    // Keep knownOwner-specialized summary alive until pointers() returns.
    auto [it, inserted] =
        summaries.try_emplace({rootArray.id(), 4u + static_cast<unsigned>(*knownOwner)},
                              std::move(resultPtr));
    return *it->second;
  };

  llvm::DenseSet<std::pair<uint64_t, uint64_t>> holdsHeader;
  llvm::DenseMap<uint64_t, uint64_t> headerSuperIds;
  auto emitBag = [&](uint64_t o, const PointerBag &bag) {
    if (auto owner = fieldOwners.find(o); owner != fieldOwners.end())
      o = owner->second;
    for (const auto &[x, cond] : bag.edges) {
      if (x < firstGroup)
        edge(o, x, cond);
      else {
        to.try_emplace(o);
        fanouts[x - firstGroup].sources.emplace_back(o, cond);
      }
    }
    if (bag.readCond && !exposed.empty()) {
      if (t.isTrue(bag.readCond)) {
        if (holdsRead.insert(o).second) {
          edge(o, ExposedSuperNode, t.boolean(true));
          usedExposedSuper = true;
        }
      } else if (!holdsRead.count(o)) {
        edge(o, ExposedSuperNode, bag.readCond);
        usedExposedSuper = true;
      }
    }
    for (const auto &[upTo, cond] : bag.headers) {
      if (upTo <= 1)
        continue;
      auto [it, inserted] = headerSuperIds.try_emplace(upTo, 0);
      if (inserted) {
        uint64_t next = HeaderSuperNodeMax - (headerSuperIds.size() - 1);
        it->second = next >= HeaderSuperNodeMin ? next : 0;
      }
      uint64_t node = it->second;
      if (!node) {
        for (uint64_t id = 1; id < upTo && id < objects.size(); ++id)
          if (!fieldOwners.count(id))
            edge(o, id, cond);
        continue;
      }
      if (t.isTrue(cond)) {
        if (holdsHeader.insert({o, node}).second)
          edge(o, node, t.boolean(true));
      } else if (!holdsHeader.count({o, node})) {
        edge(o, node, cond);
      }
    }
  };

  const ArraySummary &sharedSum = summarize(st.prov, false, false, true, std::nullopt);
  for (const auto &[o, bag] : sharedSum.byObj)
    emitBag(o, bag);

  st.separate.forEach([&](Key k, const State::Cell &c) {
    // Only filter current roots. A historical copy can still reference
    // the contents of an inactive stack array through summarize().
    if (shifts.count(k.first) || (includeSource && !includeSource(k.first)))
      return;
    bool byOff = owned.count(k.first) != 0;
    const ArraySummary &sepSum = summarize(
        c.prov, byOff, true, true, byOff ? std::optional<uint64_t>(k.first) : std::nullopt);
    emitBag(k.first, sepSum.allObj);
    if (!byOff) {
      if (auto it = sepSum.byObj.find(k.first); it != sepSum.byObj.end())
        emitBag(k.first, it->second);
    }
  });
  if (usedExposedSuper)
    for (uint64_t x : exposed)
      edge(ExposedSuperNode, x, t.boolean(true));
  for (const auto &[upTo, node] : headerSuperIds) {
    if (!node)
      continue;
    if (prefixes) {
      prefixes->try_emplace(node, upTo);
      continue;
    }
    for (uint64_t id = 1; id < upTo && id < objects.size(); ++id)
      if (!fieldOwners.count(id))
        edge(node, id, t.boolean(true));
  }
  // Only factor edges to sinks. A shared intermediary inside a cycle
  // could change which incoming guards the SCC propagation combines.
  // Every source, including those whose only edge is a group, is in to.
  for (auto [i, fanout] : llvm::enumerate(fanouts)) {
    if (fanout.sources.empty())
      continue;
    uint64_t node = firstGroup + i;
    bool sinks = false;
    for (const auto &target : fanout.choice->targets) {
      if (to.count(target.object)) {
        for (auto &[o, weight] : fanout.sources)
          edge(o, target.object, t.land(weight, target.where));
      } else {
        edge(node, target.object, target.where);
        sinks = true;
      }
    }
    if (sinks)
      for (auto &[o, weight] : fanout.sources)
        edge(o, node, weight);
  }
  return to;
}

void Memory::set(State &st, Term p, Term byte, uint64_t n) {
  st.predicateCounts.clear();
  noteWrite(st, p);
  if (trackInit)
    writeInitRange(st, p, n, t.boolean(true));
  if (fillObject(st, p, byte, n) || fillRange(st, p, byte, n))
    return;
  if (n >= MinSeparate && (ptrBits >= 64 || n < (uint64_t(1) << ptrBits))) {
    State::Cell c{byte, t.bv(IntProvenance, ObjBits)};
    if (!writeRange(st, nonNull(p), t.bv(n, ptrBits), "fill",
                    [c](const Term &, bool) { return c; }, {}))
      return;
  }
  if (n > MaxBytes) {
    // The range representation also covers nullable and symbolic pointers.
    // In multi-property mode an invalid access can continue after its check;
    // its size must not turn already collected violations into UNKNOWN.
    set(st, p, byte, t.bv(n, ptrBits), std::nullopt);
    return;
  }
  setBytes(st, p, byte, n);
}

void Memory::writeKnownBytes(State &st, Key start, uint64_t n,
                             function_ref<State::Cell(uint64_t)> byte) {
  uint64_t mask = ptrBits >= 64 ? ~uint64_t(0) : (uint64_t(1) << ptrBits) - 1;
  bool hasFields = fieldStorage.count(start.first);
  for (uint64_t i = 0; i < n; ++i) {
    Key k{start.first, (start.second + i) & mask};
    st.known.set(hasFields ? *key(fieldPointer(ptr(k))) : k, byte(i));
    trimKnown(st);
  }
}

void Memory::setBytes(State &st, Term p, Term byte, uint64_t n) {
  st.predicateCounts.clear();
  Term prov = t.bv(IntProvenance, ObjBits);
  if (std::optional<Key> k = key(p)) {
    writeKnownBytes(st, *k, n, [&](uint64_t) { return State::Cell{byte, prov}; });
    return;
  }
  prepare(st, p);
  writeSpan(st, p, n, [&](uint64_t) { return State::Cell{byte, prov}; });
}

void Memory::flushSources(State &st, ArrayRef<uint64_t> sources) {
  for (uint64_t o : sources)
    flush(st, o);
}

SmallVector<Memory::ProvEdge, 2> Memory::copyEdges(const State &st, ArrayRef<uint64_t> sources,
                                                         Term moved) {
  SmallVector<ProvEdge, 2> edges;
  for (uint64_t o : sources) {
    if (shifts.count(o))
      continue;
    const State::Cell *own = st.separate.find({o, 0});
    Term prov = own ? own->prov : st.prov;
    if (t.filledWith(prov) != t.bv(IntProvenance, ObjBits))
      edges.push_back({prov, o, own && owned.count(o), std::nullopt, false, moved});
  }
  return edges;
}

const char *Memory::copyRange(State &st, Term dst, Term src, ArrayRef<uint64_t> sources,
                              Term len, uint64_t n) {
  if (any_of(sources, [&](uint64_t o) { return fieldStorage.count(o); }))
    return "from an object of fields";
  // Snapshot before writing the destination, including overlapping copies.
  flushSources(st, sources);
  // Each possible destination gets its own definition, but every
  // definition reads the same pre-copy byte at displacement d. Share
  // that read across partitions, keeping the two projections lazy.
  struct Snapshot {
    State before;
    llvm::DenseMap<const void *, State::Cell> bytes;
  };
  auto snapshot = std::make_shared<Snapshot>();
  snapshot->before = st;
  snapshot->before.known.clear();
  auto from = copyEdges(snapshot->before, sources, t.sub(offset(dst), offset(src)));
  auto value = [this, snapshot, src, shared = !t.constant(object(dst))](
                   const Term &d, bool provenance) {
    auto read = [&] {
      return readArrays(snapshot->before, advance(src, d),
                        provenance ? ReadPart::Provenance : ReadPart::Data);
    };
    if (!shared)
      return read();
    auto member = provenance ? &State::Cell::prov : &State::Cell::data;
    State::Cell known = snapshot->bytes.lookup(d.id());
    if (known.*member)
      return known;
    // The read can come back here for another displacement and grow the
    // table, so take the entry only once it is done.
    Term result = read().*member;
    State::Cell &byte = snapshot->bytes[d.id()];
    byte.*member = result;
    return byte;
  };
  return writeRange(st, dst, len ? len : t.bv(n, ptrBits), "copy", value, from);
}

bool Memory::copyArray(State &st, Term dst, Term src, uint64_t n, bool backing) {
  if (!backing)
    for (Term p : {dst, src})
      for (uint64_t o : candidates(p))
        if (fieldStorage.count(o))
          return false;
  static constexpr uint64_t MinCopyLambda = 64;
  if (n < MinCopyLambda)
    return false;
  if (ptrBits < 64 && n >= (uint64_t(1) << ptrBits))
    return false;
  Term c, x, y;
  if (t.split(dst, c, x, y)) {
    int pick = side(c);
    if (pick >= 0)
      return copyArray(st, pick ? x : y, src, n);
    State a = st, b = st;
    if (!copyArray(a, x, src, n) || !copyArray(b, y, src, n))
      return false;
    st = ite(c, a, b);
    return true;
  }
  if (t.split(src, c, x, y)) {
    if (int pick = side(c); pick >= 0)
      src = pick ? x : y;
  }
  const APInt *dstObjId = t.constant(object(dst));
  if (!dstObjId || dstObjId->isZero() || dstObjId->uge(objects.size()))
    return false;
  uint64_t dstObj = dstObjId->getZExtValue();
  // Objects already backed by their own array benefit from a lambda copy well
  // below MinSeparate (e.g. memmove on a 1000-byte array inside a loop).
  if (n < MinSeparate && !owned.count(dstObj) && !st.separate.find({dstObj, 0}))
    return false;

  // Flush all objects src may point into so their arrays are up to date.
  auto srcObjs = candidates(src);
  flushSources(st, srcObjs);

  Term dstOff = offset(dst);
  const APInt *dstOffC = t.constant(dstOff);
  const APInt *dstSize = t.constant(objects[dstObj].size);
  bool wholeDst = dstOffC && dstOffC->isZero() && dstSize && *dstSize == n;
  Term intProv = t.bv(IntProvenance, ObjBits);

  // Fast path 1: whole-object copy between two owned objects with matching
  // element width reuses src's arrays directly.
  if (wholeDst && owned.count(dstObj)) {
    if (const APInt *srcObjId = t.constant(object(src))) {
      uint64_t srcObj = srcObjId->getZExtValue();
      const APInt *srcOffC = t.constant(offset(src));
      if (srcOffC && srcOffC->isZero() && owned.count(srcObj) &&
          shifts.lookup(dstObj) == shifts.lookup(srcObj)) {
        if (const State::Cell *srcOwn = st.separate.find({srcObj, 0})) {
          st.known.eraseObject(dstObj);
          st.separate.set({dstObj, 0}, *srcOwn);
          return true;
        }
      }
    }
  }

  unsigned shift = shifts.lookup(dstObj);
  unsigned elemBytes = 1u << shift;

  // Fast path 2: whole-object copy from a constant-filled object becomes a
  // constant-array fill of dst.
  if (wholeDst && srcObjs.size() == 1) {
    if (const State::Cell *srcOwn = st.separate.find({srcObjs[0], 0})) {
      unsigned srcShift = shifts.lookup(srcObjs[0]);
      if (!srcShift) {
        if (Term fillByte = t.filledWith(srcOwn->data);
            fillByte && t.filledWith(srcOwn->prov) == intProv) {
          fill(st, dstObj, fillByte);
          return true;
        }
      } else if (srcShift == shift) {
        if (Term fillElem = t.filledWith(srcOwn->data)) {
          st.known.eraseObject(dstObj);
          st.separate.set({dstObj, 0},
                          {t.constArray(s.mkBVSort(ptrBits - shift), fillElem), intProv});
          return true;
        }
      }
    }
  }

  // An element-width destination array requires element-aligned offset and
  // length; unaligned copies fall back to byte-by-byte.
  if (shift && ((n & (elemBytes - 1)) != 0 ||
                !t.isTrue(t.eq(t.extract(dstOff, shift - 1, 0), t.bv(0, shift)))))
    return false;

  // For a partial copy, dstObj's bytes outside [dstOff, dstOff + n) must be in
  // its arrays before wrapping them in a lambda. For a whole-object copy, all
  // known bytes of dstObj are overwritten (and if dstObj was in srcObjs, it
  // was already flushed above).
  if (wholeDst)
    st.known.eraseObject(dstObj);
  else
    flush(st, dstObj);

  // Snapshot the pre-copy state for reading src, which preserves memmove
  // overlap semantics when dstObj == srcObj.
  State srcState = st;
  srcState.known.clear();

  const State::Cell *own = st.separate.find({dstObj, 0});
  State::Cell below = own ? *own : State::Cell{st.data, st.prov};
  bool byOffset = owned.count(dstObj);
  SMTSortRef indexSort = byOffset ? s.mkBVSort(ptrBits - shift) : pointerSort();
  Term dstObjTerm = t.bv(dstObj, ObjBits);

  auto offsetOf = [=, this](const Term &j) {
    return !byOffset ? offset(j) : shift ? t.concat(j, t.bv(0, shift)) : j;
  };

  // True when j is definitely outside the copied range [dstOff, dstOff + n),
  // so select forwards straight to below without instantiating the lambda.
  std::function<bool(const Term &)> misses;
  if (!wholeDst) {
    misses = [=, this](const Term &j) {
      if (!byOffset && t.isFalse(t.eq(object(j), dstObjTerm)))
        return true;
      if (!dstOffC)
        return false;
      using U = unsigned __int128;
      uint64_t lo = dstOffC->getZExtValue();
      return U(lo) + n <= (U(1) << ptrBits) && outsideRange(t, offsetOf(j), lo, n);
    };
  }

  // When dst is an element array and src is a single owned element array of
  // the same width at an aligned offset, read elements directly with one select.
  const State::Cell *directSrc = nullptr;
  uint64_t directSrcObj = 0;
  if (shift && srcObjs.size() == 1 && shifts.lookup(srcObjs[0]) == shift &&
      t.isTrue(t.eq(t.extract(offset(src), shift - 1, 0), t.bv(0, shift)))) {
    directSrcObj = srcObjs[0];
    directSrc = srcState.separate.find({directSrcObj, 0});
  }
  Term directSrcData = directSrc ? directSrc->data : Term();

  Term len = t.bv(n, ptrBits);
  auto inRange = [=, this](const Term &j) -> std::pair<Term, Term> {
    Term off = offsetOf(j);
    Term d = t.sub(off, dstOff);
    if (wholeDst)
      return {t.boolean(true), d};
    return {t.ult(d, len), d};
  };

  std::string id = std::to_string(fresh++);
  Term newData = t.lambda(
      s.mkArraySort(indexSort, s.mkBVSort(8u << shift)), "copy#" + id,
      rangeDef(t, below.data, inRange, [=, this](const Term &, const Term &d) {
        Term srcAt = advance(src, d);
        if (directSrcData)
          return t.select(directSrcData, index(directSrcObj, srcAt));
        Term srcVal = readArrays(srcState, srcAt, ReadPart::Data).data;
        for (unsigned b = 1; b < elemBytes; ++b)
          srcVal = t.concat(readArrays(srcState, bytePtr(srcAt, b), ReadPart::Data).data, srcVal);
        return srcVal;
      }),
      wholeDst ? Term() : below.data, misses);

  if (shift) {
    st.separate.set({dstObj, 0}, {newData, intProv});
    return true;
  }

  // If no src candidate can hold a pointer and below.prov holds none (or is
  // overwritten whole), the destination's provenance stays a constant array.
  auto provEdges = copyEdges(srcState, srcObjs, t.sub(dstOff, offset(src)));
  bool srcHasPointers = !provEdges.empty();
  Term newProv;
  if (!srcHasPointers && (wholeDst || t.filledWith(below.prov) == intProv)) {
    newProv = t.constArray(indexSort, intProv);
  } else {
    newProv = t.lambda(
        s.mkArraySort(indexSort, s.mkBVSort(ObjBits)), "copy_provenance#" + id,
        rangeDef(t, below.prov, inRange, [=, this](const Term &, const Term &d) {
          return srcHasPointers
                     ? readArrays(srcState, advance(src, d), ReadPart::Provenance).prov
                     : intProv;
        }),
        wholeDst ? Term() : below.prov, misses);
    if (!wholeDst)
      provEdges.push_back({below.prov, std::nullopt, byOffset});
    provenanceEdges(newProv) = {newProv, std::move(provEdges), {}};
  }

  st.separate.set({dstObj, 0}, {newData, newProv});
  return true;
}

void Memory::copy(State &st, Term dst, Term src, uint64_t n) {
  st.predicateCounts.clear();
  noteWrite(st, dst);
  if (!n || dst == src)
    return;
  if (trackInit)
    copyInitBytes(st, dst, src, n);
  auto d = key(dst), s = key(src);
  if (d && s && d->second == 0 && s->second == 0) {
    auto to = fieldStorage.find(d->first), from = fieldStorage.find(s->first);
    if (to != fieldStorage.end() && from != fieldStorage.end() &&
        to->second.stride == from->second.stride) {
      const APInt *ds = t.constant(objects[d->first].size);
      const APInt *ss = t.constant(objects[s->first].size);
      std::vector<std::pair<FieldStorage, FieldStorage>> pairs;
      if (ds && ss && *ds == n && *ss == n)
        for (const auto &a : to->second.fields)
          for (const auto &b : from->second.fields)
            if (a.field.offset == b.field.offset && a.field.bytes == b.field.bytes)
              pairs.emplace_back(a, b);
      bool complete = pairs.size() == to->second.fields.size() &&
                      pairs.size() == from->second.fields.size();
      uint64_t stride = to->second.stride;
      bool copyGaps = d->first != s->first && n <= MaxBytes && n % stride == 0;
      if (complete || (!pairs.empty() && copyGaps)) {
        for (const auto &[a, b] : pairs)
          copy(st, ptr(t.bv(a.object, ObjBits), t.bv(0, ptrBits)),
               ptr(t.bv(b.object, ObjBits), t.bv(0, ptrBits)),
               (n / to->second.stride) * a.field.bytes);
        // The original backing still preserves padding and unobserved fields.
        if (complete && copyArray(st, dst, src, n, true))
          return;
        // Keep shared field arrays even when the two objects partition
        // different fields. Only unmatched fields and padding need bytes.
        if (copyGaps) {
          invalidateSCForwarding(st, dst);
          llvm::BitVector covered(stride);
          for (const auto &pair : pairs) {
            const Field &f = pair.first.field;
            covered.set(f.offset, f.offset + f.bytes);
          }
          for (uint64_t i = 0; i < n; ++i)
            if (!covered[i % stride])
              writeByte(st, ptr({d->first, i}), readByte(st, ptr({s->first, i})));
          return;
        }
      }
    }
  }
  if (copyArray(st, dst, src, n))
    return;
  if (n >= MinSeparate && (ptrBits >= 64 || n < (uint64_t(1) << ptrBits))) {
    Term d = nonNull(dst), s = nonNull(src);
    if (!copyRange(st, d, s, candidates(s), {}, n))
      return;
  }
  if (n > MaxBytes)
    throw Unsupported("a copy of " + std::to_string(n) + " bytes");
  // Read everything first, so overlapping ranges copy as memmove does.
  prepare(st, src);
  prepare(st, dst);
  writeBytes(st, dst, readBytes(st, src, n));
}

bool Memory::canSkipLengthQuery(Term dst, std::optional<uint64_t> bound, Term src,
                                bool checkLength) {
  if ((src && dst == src) || (bound && *bound <= MaxBytes))
    return true;
  if (src) {
    auto from = candidates(src);
    if (any_of(from, [&](uint64_t o) { return fieldStorage.count(o); }))
      return false;
  }
  auto to = candidates(dst);
  return !to.empty() && none_of(to, [&](uint64_t o) {
    return fieldStorage.count(o) || ((!src || checkLength) && shifts.count(o));
  });
}

void Memory::set(State &st, Term p, Term byte, Term len, std::optional<uint64_t> bound) {
  st.predicateCounts.clear();
  // As in writeBytes, the null arm cannot write any bytes.
  p = nonNull(p);
  noteWrite(st, p);
  if (trackInit)
    initRange(st, p, len, t.boolean(true));
  State::Cell c{byte, t.bv(IntProvenance, ObjBits)};
  const char *why = nullptr;
  if ((!bound || *bound >= MinSeparate) &&
      !(why = writeRange(st, p, len, "fill", [c](const Term &, bool) { return c; }, {})))
    return;
  if (!bound || *bound > MaxBytes)
    throw Unsupported(std::string("a fill of a symbolic size ") + why);
  prepare(st, p);
  writeBytes(st, p, std::vector<State::Cell>(*bound, c), len);
}

void Memory::havoc(State &st, Term p, Term len, std::optional<uint64_t> bound,
                   bool environment) {
  st.predicateCounts.clear();
  noteWrite(st, p);
  if (trackInit)
    initRange(st, p, len, t.boolean(true));
  Term prov = t.bv(environment ? EnvProvenance : IntProvenance, ObjBits);
  auto provenance = [prov](const Term &, bool) { return State::Cell{{}, prov}; };
  const char *why = nullptr;
  if ((!bound || *bound >= MinSeparate) &&
      !(why = writeRange(st, p, len, "havoc", provenance, {}, RangeWrite::Havoc)))
    return;
  if (!bound || *bound > MaxBytes)
    throw Unsupported(std::string("nondet contents of a symbolic size ") + why);
  prepare(st, p);
  Term bytes = t.symbol("havoc#" + std::to_string(fresh++),
                        s.mkArraySort(s.mkBVSort(ptrBits), s.mkBVSort(8)));
  std::vector<State::Cell> cells;
  for (uint64_t i = 0; i < *bound; ++i)
    cells.push_back({t.select(bytes, t.bv(i, ptrBits)), prov});
  writeBytes(st, p, std::move(cells), len);
}

void Memory::runtimePointers(State &st, Term p, Term len) {
  invalidateSCForwarding(st, p);
  // Words of a fresh array, each null or past the first page, as a fresh
  // outside pointer is (outsideAddress); its bytes, little-endian.
  unsigned w = ptrBits / 8;
  // A symbolic set separates runtime and heap starts without enumerating
  // argc slots. Restrict only the original words, before splitting them into
  // bytes: copies retain the restriction and program stores replace it.
  if (!runtimeStarts)
    runtimeStarts = t.symbol("runtime_starts", s.mkArraySort(s.mkBVSort(ptrBits), s.mkBoolSort()));
  Term words = t.symbol("runtime#" + std::to_string(fresh++),
                        s.mkArraySort(s.mkBVSort(ptrBits), s.mkBVSort(ptrBits)));
  Term prov = t.bv(RuntimeProvenance, ObjBits), wb = t.bv(llvm::Log2_32(w), ptrBits);
  auto value = [this, words, prov, wb](const Term &d, bool) {
    Term a = t.select(words, t.lshr(d, wb));
    Term valid = t.land(t.uge(a, t.bv(FirstPage, ptrBits)), t.select(runtimeStarts, a));
    a = t.ite(valid, a, t.bv(0, ptrBits));
    return State::Cell{elementByte(t, a, d), prov};
  };
  // The whole object, when p is its start: an index past what is written
  // here must not reach the environment's bytes below.
  const APInt *id = t.constant(object(p)), *off = t.constant(offset(p));
  uint64_t o = id ? id->getZExtValue() : 0;
  if (id && off && off->isZero() && o && o < objects.size() && !shifts.lookup(o) &&
      !fieldStorage.count(o)) {
    if (trackInit)
      markInitialisedObject(st, o);
    st.known.eraseObject(o);
    bool byOffset = owned.count(o);
    SMTSortRef index = byOffset ? s.mkBVSort(ptrBits) : pointerSort();
    Term data = t.lambda(s.mkArraySort(index, s.mkBVSort(8)), "runtime_bytes#" + std::to_string(fresh++),
                         [this, value, byOffset](Term j) {
                           return value(byOffset ? j : offset(j), false).data;
                         });
    st.separate.set({o, 0}, {data, t.constArray(index, prov)});
    return;
  }
  if (const char *why = writeRange(st, p, len, "runtime", value, {}, RangeWrite::Runtime))
    throw Unsupported(std::string("pointers the runtime wrote ") + why);
}

void Memory::copy(State &st, Term dst, Term src, Term len, std::optional<uint64_t> bound) {
  st.predicateCounts.clear();
  // Match readBytes and writeBytes before enumerating the source and
  // destination objects. A null arm either copies zero bytes or fails
  // the original dereference check. Keeping it here wraps shared memory
  // in another copy even when only a fresh allocation can be written.
  dst = nonNull(dst);
  src = nonNull(src);
  noteWrite(st, dst);
  if (dst == src)
    return;
  if (trackInit)
    copyInitRange(st, dst, src, len);
  auto srcObjs = candidates(src);
  const char *why = nullptr;
  if ((!bound || *bound >= MinSeparate) && !(why = copyRange(st, dst, src, srcObjs, len)))
    return;
  if (!bound || *bound > MaxBytes)
    throw Unsupported(std::string("a copy of a symbolic size ") + why);
  prepare(st, src);
  prepare(st, dst);
  writeBytes(st, dst, readBytes(st, src, *bound), len);
}

const char *Memory::writeRange(State &st, Term dst, Term len, const char *name,
                               const std::function<State::Cell(const Term &, bool)> &value,
                               llvm::ArrayRef<ProvEdge> from, RangeWrite mode) {
  auto objs = candidates(dst);
  if (objs.empty())
    return "through a pointer into no known object";
  if (any_of(objs, [&](uint64_t o) { return fieldStorage.count(o); }))
    return "into an object of fields";
  Term dObj = object(dst), dOff = offset(dst), intProv = t.bv(IntProvenance, ObjBits);
  // A copy can update individual bytes in an element. The fresh
  // element encoding for havoc still requires aligned whole elements.
  // Validate all destinations before flushing or changing any of them.
  for (uint64_t o : objs) {
    unsigned shift = shifts.lookup(o);
    if (!shift)
      continue;
    if (!owned.count(o) || !st.separate.find({o, 0}))
      return "into an object without element storage";
    if (mode != RangeWrite::Bytes &&
        (!from.empty() ||
         !t.isTrue(t.eq(t.extract(dOff, shift - 1, 0), t.bv(0, shift))) ||
         !t.isTrue(t.eq(t.extract(len, shift - 1, 0), t.bv(0, shift)))))
      return "into an unaligned or mixed-size object of elements";
  }
  if (const APInt *o = t.constant(dObj))
    partition(st, o->getZExtValue());
  for (uint64_t o : objs)
    flush(st, o);
  // below with byte d of the range replaced by value(d): below holds the
  // bytes of object o, indexed by offset if own() gave o its arrays, or
  // (no o) the shared arrays. Each wrap names its lambdas apart: one name
  // and sort is one symbol, so a second wrap would read the first's.
  Term representative;
  auto wrap = [&](const State::Cell &below, std::optional<uint64_t> o) {
    std::string id = std::to_string(fresh++);
    bool byOffset = o && owned.count(*o);
    unsigned shift = byOffset ? shifts.lookup(*o) : 0;
    SMTSortRef index = byOffset ? s.mkBVSort(ptrBits - shift) : pointerSort();
    auto inRange = [=, this](const Term &j) -> std::pair<Term, Term> {
      Term in = t.eq(byOffset ? t.bv(*o, ObjBits) : object(j), dObj);
      if (t.isFalse(in))
        return {in, {}};
      Term off = !byOffset ? offset(j) : shift ? t.concat(j, t.bv(0, shift)) : j;
      Term d = t.sub(off, dOff);
      return {t.land(in, t.ult(d, len)), d};
    };
    if (shift && mode == RangeWrite::Bytes) {
      // Either end of a byte range can cut an element. Match storeOwn by
      // updating just the covered bytes and keeping integer provenance.
      auto element = [=, this](const Term &j) {
        Term old = t.select(below.data, j);
        Term selected = t.eq(t.bv(*o, ObjBits), dObj);
        if (t.isFalse(selected))
          return old;
        Term start = t.sub(t.concat(j, t.bv(0, shift)), dOff);
        Term result;
        for (unsigned b = 0; b < (1u << shift); ++b) {
          Term d = t.add(start, t.bv(b, ptrBits));
          Term in = t.ult(d, len);
          Term byte = t.extract(old, 8 * b + 7, 8 * b);
          if (!t.isFalse(in))
            byte = t.ite(in, value(d, false).data, byte);
          result = b ? t.concat(byte, result) : byte;
        }
        return t.ite(selected, result, old);
      };
      return State::Cell{t.lambda(s.mkArraySort(index, s.mkBVSort(8u << shift)),
                                  name + ("#" + id), element), below.prov};
    }
    auto misses = [=, this](const Term &j) { return t.isFalse(inRange(j).first); };
    auto def = [=, this](bool prov) {
      return rangeDef(t, prov ? below.prov : below.data, inRange,
                      [value, prov](const Term &, const Term &d) {
                        State::Cell c = value(d, prov);
                        return prov ? c.prov : c.data;
                      });
    };
    // A fresh array supplies independent bytes or aligned elements
    // inside the range. Runtime pointer bytes still need their definition.
    Term data = (mode == RangeWrite::Havoc || shift)
        ? t.havoc(s.mkArraySort(index, s.mkBVSort(8u << shift)), name + ("#" + id),
                  below.data, [=](const Term &j) { return inRange(j).first; })
        : t.lambda(s.mkArraySort(index, s.mkBVSort(8u << shift)), name + ("#" + id),
                   def(false), below.data, misses);
    // With a whole pointer as index, both the range test and the copied
    // or filled byte are independent of the partition. Offset-indexed
    // arrays need their own object test. Havoc bytes must stay fresh.
    if (!byOffset && mode == RangeWrite::Bytes && objs.size() > 1)
      t.shareWrite(data, representative, [inRange](const Term &j) { return inRange(j).first; });
    State::Cell after{data, below.prov};
    if (!shift && (!from.empty() || t.filledWith(below.prov) != intProv)) {
      after.prov = t.lambda(s.mkArraySort(index, s.mkBVSort(ObjBits)),
                            name + ("_provenance#" + id), def(true), below.prov, misses);
      // The shared arrays' pointers go to the objects of their indices,
      // which for those copied are the source's: store the copy factored as
      // (sources, dests) so Memory::pointers summarizes each source once.
      llvm::SmallVector<ProvEdge, 2> edges;
      edges.push_back({below.prov, std::nullopt, byOffset});
      llvm::SmallVector<ProvCopy, 1> copies;
      if (!from.empty()) {
        ProvCopy cp;
        cp.sources.assign(from.begin(), from.end());
        cp.to = dObj;
        if (!o) {
          for (uint64_t to : objs)
            if (!st.separate.find({to, 0}))
              cp.dests.push_back(to);
        }
        if (o || !cp.dests.empty())
          copies.push_back(std::move(cp));
      }
      provenanceEdges(after.prov) = {after.prov, std::move(edges), std::move(copies)};
    }
    return after;
  };
  bool shared = false;
  for (uint64_t o : objs) {
    if (const State::Cell *own = st.separate.find({o, 0}))
      st.separate.set({o, 0}, wrap(*own, o));
    else
      shared = true;
  }
  if (shared) {
    State::Cell after = wrap({st.data, st.prov}, std::nullopt);
    st.data = after.data, st.prov = after.prov;
  }
  return nullptr;
}

std::vector<State::Cell> Memory::eventBytes(State &st, Term p, uint64_t n) {
  prepare(st, p);
  return readBytes(st, p, n);
}

void Memory::eventBytes(State &st, Term p, std::vector<State::Cell> bytes) {
  st.predicateCounts.clear();
  invalidateSCForwarding(st, p);
  prepare(st, p);
  writeBytes(st, p, std::move(bytes));
}

std::vector<State::Cell> Memory::readBytes(State &st, Term p, uint64_t n) {
  p = nonNull(p);
  uint64_t mask = ptrBits >= 64 ? ~uint64_t(0) : (uint64_t(1) << ptrBits) - 1;
  std::vector<State::Cell> bytes;
  bytes.reserve(n);
  if (std::optional<Key> k = key(p)) {
    for (uint64_t i = 0; i < n; ++i) {
      Key ki{k->first, (k->second + i) & mask};
      if (const State::Cell *c = st.known.find(ki))
        bytes.push_back(*c);
      else
        bytes.push_back(readArrays(st, ptr(ki)));
    }
  } else {
    ReadDispatch dispatch{};
    for (uint64_t i = 0; i < n; ++i)
      bytes.push_back(readByte(st, bytePtr(p, i), true, false, &dispatch));
  }
  return bytes;
}

void Memory::writeBytes(State &st, Term p, std::vector<State::Cell> bytes, Term len) {
  invalidateSCForwarding(st, p);
  p = nonNull(p);
  if (len) {
    std::vector<State::Cell> old = readBytes(st, p, bytes.size());
    for (uint64_t i = 0; i < bytes.size(); ++i) {
      Term in = t.ult(t.bv(i, ptrBits), len);
      bytes[i] = {t.ite(in, bytes[i].data, old[i].data), t.ite(in, bytes[i].prov, old[i].prov)};
    }
  }
  if (std::optional<Key> k = key(p)) {
    writeKnownBytes(st, *k, bytes.size(), [&](uint64_t i) { return bytes[i]; });
  } else {
    writeSpan(st, p, bytes.size(), [&](uint64_t i) { return bytes[i]; });
  }
}

void Memory::initialise(State &st, const Module &m,
                        const std::function<Term(const Constant *)> &valueOf) {
  initialising = true;
  for (const GlobalVariable &g : m.globals()) {
    if (!g.hasInitializer()) // extern: contents unknown
      continue;
    if (g.getName() == "llvm.compiler.used" && g.hasAppendingLinkage() &&
        g.getSection() == "llvm.metadata" && g.use_empty())
      continue;
    const Constant *init = g.getInitializer();
    // Static storage zeroes padding, which storeConstant does not write.
    if (hasPadding(init->getType()) && !init->isNullValue())
      fillOrSet(st, globals.lookup(&g), t.bv(0, 8),
          dl.getTypeAllocSize(init->getType()).getFixedValue());
    storeConstant(st, globals.lookup(&g), init, valueOf);
  }
  initialising = false;
}

bool Memory::hasPadding(Type *ty) const {
  if (auto *st_ = dyn_cast<StructType>(ty))
    return dl.getStructLayout(st_)->hasPadding() ||
           llvm::any_of(st_->elements(), [this](Type *e) { return hasPadding(e); });
  if (auto *at = dyn_cast<ArrayType>(ty))
    return hasPadding(at->getElementType()) ||
           dl.getTypeAllocSize(at->getElementType()) != dl.getTypeStoreSize(at->getElementType());
  return false;
}

// If c is an array (possibly nested) whose elements are all identical, returns
// the repeated non-array element and sets count to the total element count.
static const Constant *splatElement(const Constant *c, uint64_t &count) {
  count = 1;
  while (auto *at = dyn_cast<ArrayType>(c->getType())) {
    uint64_t n = at->getNumElements();
    if (n == 0)
      return nullptr;
    const Constant *first = nullptr;
    if (auto *cda = dyn_cast<ConstantDataArray>(c)) {
      StringRef raw = cda->getRawDataValues();
      unsigned elemBytes = cda->getElementByteSize();
      if (raw.size() != n * elemBytes ||
          (n > 1 && raw.drop_back(elemBytes) != raw.drop_front(elemBytes)))
        return nullptr;
      first = cda->getElementAsConstant(0);
    } else if (auto *ca = dyn_cast<ConstantArray>(c)) {
      first = ca->getOperand(0);
      for (uint64_t i = 1; i < n; ++i)
        if (ca->getOperand(i) != first)
          return nullptr;
    } else {
      return nullptr;
    }
    count *= n;
    c = first;
  }
  return c;
}

void Memory::storeConstant(State &st, Term p, const Constant *c,
                           const std::function<Term(const Constant *)> &valueOf) {
  invalidateSCForwarding(st, p);
  Type *ty = c->getType();
  if (isa<UndefValue>(c)) // also poison: leave the contents nondet
    return;
  if (c->isNullValue()) {
    // Array storage is measured in bytes: computing its bit size first can
    // overflow for the sparse, near-address-space-sized arrays we support.
    uint64_t bytes = ty->isArrayTy() ? dl.getTypeAllocSize(ty).getFixedValue()
                                      : dl.getTypeStoreSize(ty).getFixedValue();
    fillOrSet(st, p, t.bv(0, 8), bytes);
    return;
  }
  if (auto *cf = dyn_cast<ConstantFP>(c)) { // memory holds a float's bits
    store(st, p, t.bv(cf->getValueAPF().bitcastToAPInt()), ty);
    return;
  }
  if (ty->isIntegerTy() || ty->isPointerTy()) {
    store(st, p, valueOf(c), ty);
    return;
  }
  if (auto *st_ = dyn_cast<StructType>(ty)) {
    const StructLayout *layout = dl.getStructLayout(st_);
    for (unsigned i = 0; i < st_->getNumElements(); ++i)
      storeConstant(st, bytePtr(p, layout->getElementOffset(i)), c->getAggregateElement(i),
                    valueOf);
    return;
  }
  if (auto *at = dyn_cast<ArrayType>(ty)) {
    uint64_t count = 0;
    if (const Constant *elem = splatElement(c, count)) {
      if (isa<UndefValue>(elem))
        return;
      if (elem->isNullValue()) {
        fillOrSet(st, p, t.bv(0, 8), dl.getTypeAllocSize(ty).getFixedValue());
        return;
      }
      Type *elemTy = elem->getType();
      uint64_t elemStride = dl.getTypeAllocSize(elemTy);
      if (elemTy->isIntegerTy() || elemTy->isFloatingPointTy()) {
        Term bits;
        if (auto *cf = dyn_cast<ConstantFP>(elem)) {
          bits = t.bv(cf->getValueAPF().bitcastToAPInt());
        } else {
          bits = valueOf(elem);
          unsigned sb = storeBits(dl, elemTy);
          if (elemTy->isIntegerTy(1))
            bits = t.ite(bits, t.bv(1, 8), t.bv(0, 8));
          else if (bits.width() < sb)
            bits = t.zext(bits, sb - bits.width());
        }
        if (fillElementRange(st, p, bits, elemStride, count))
          return;
      }
    }
    uint64_t stride = dl.getTypeAllocSize(at->getElementType());
    // Read dense integer data directly, without materializing LLVM
    // ConstantInts for the zero tail of a partially initialized array.
    if (auto *data = dyn_cast<ConstantDataArray>(c);
        data && at->getElementType()->isIntegerTy() &&
        stride * 8 == at->getElementType()->getIntegerBitWidth() &&
        data->getRawDataValues().size() >= MinSeparate) {
      auto raw = data->getRawDataValues();
      unsigned zeros = 0;
      for (char byte : raw) {
        zeros = byte ? 0 : zeros + 1;
        if (zeros == MinSeparate)
          break;
      }
      if (zeros == MinSeparate) {
        fillOrSet(st, p, t.bv(0, 8), raw.size());
        for (unsigned i = 0; i < data->getNumElements(); ++i)
          if (uint64_t v = data->getElementAsInteger(i))
            store(st, bytePtr(p, i * stride), t.bv(v, stride * 8), at->getElementType());
        return;
      }
    }
    for (uint64_t i = 0; i < at->getNumElements(); ++i)
      storeConstant(st, bytePtr(p, i * stride), c->getAggregateElement(i), valueOf);
    return;
  }
  // A vector's elements go where the scalarizer's element pointers read
  // them, one alloc size apart.
  if (auto *vt = dyn_cast<FixedVectorType>(ty);
      vt && dl.getTypeSizeInBits(vt->getElementType()) % 8 == 0) {
    uint64_t stride = dl.getTypeAllocSize(vt->getElementType());
    for (unsigned i = 0; i < vt->getNumElements(); ++i)
      storeConstant(st, bytePtr(p, i * stride), c->getAggregateElement(i), valueOf);
    return;
  }
  // A vector of i1 packs its elements, element i in bit i, as store has it.
  if (auto *vt = dyn_cast<FixedVectorType>(ty); vt && vt->getElementType()->isIntegerTy(1)) {
    Term bits;
    for (unsigned i = 0; i < vt->getNumElements(); ++i) {
      Term bit = t.ite(valueOf(c->getAggregateElement(i)), t.bv(1, 1), t.bv(0, 1));
      bits = bits ? t.concat(bit, bits) : bit;
    }
    store(st, p, bits, ty);
    return;
  }
  throw Unsupported("global initialiser of this type");
}

} // namespace vereda::memory
