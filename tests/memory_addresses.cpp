// Address recovery preserves object identity and offsets at every alignment boundary.
#undef NDEBUG
#include "encode/terms.h"
#include "memory/memory.h"
#include "solver/solver.h"
#include <bitwuzla/cpp/parser.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>
#include <algorithm>
#include <cassert>
#include <string_view>

using vereda::encode::Term;
using vereda::encode::Terms;

// Sampling a global never fills gaps from a backing array. It consults
// the model only after finding a complete set of bytes at this visit.
static void knownGlobal(unsigned bits) {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::LLVMContext ctx;
  llvm::Module m("sample", ctx);
  m.setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  vereda::memory::Memory mem(t, m.getDataLayout());
  auto add = [&](unsigned w) {
    auto *type = llvm::IntegerType::get(ctx, w);
    return new llvm::GlobalVariable(m, type, false, llvm::GlobalValue::ExternalLinkage,
                                    llvm::ConstantInt::get(type, 0));
  };
  auto *flag = add(1), *odd = add(13), *word = add(64), *wide = add(65);
  mem.allocateGlobals(m, [](const auto *) { return false; });
  auto *unbound = add(8);
  vereda::memory::CellMap known;
  unsigned calls = 0;
  auto sample = [&](auto *g) {
    return mem.knownGlobal(known, *g, [&](Term x) {
      ++calls;
      return t.constant(x);
    });
  };
  auto byte = [&](auto *g, unsigned index, Term value) {
    uint64_t id = t.constant(mem.object(mem.global(g)))->getZExtValue();
    known.set({id, index}, {value, {}});
  };
  assert(!sample(unbound) && !sample(wide));
  byte(odd, 0, t.bv(0x34, 8));
  assert(!sample(odd));
  byte(odd, 1, {});
  assert(!sample(odd));
  byte(odd, 1, t.bv(1, 1));
  assert(!sample(odd) && calls == 0);
  byte(odd, 1, t.symbol("absent", (*solver)->mkBVSort(8)));
  assert(!sample(odd));
  byte(odd, 1, t.bv(0xf2, 8));
  assert(sample(odd) == llvm::APInt(13, 0x1234));
  byte(flag, 0, t.bv(0xff, 8));
  assert(sample(flag) == llvm::APInt(1, 1));
  for (unsigned i = 0; i < 8; ++i)
    byte(word, i, t.bv(0xf0 + i, 8));
  assert(sample(word) == llvm::APInt(64, 0xf7f6f5f4f3f2f1f0ULL));
}

// Decoding skips every object but a heap one for an address below the first
// page. Compare with full modular containment, whatever the layout allows.
static void lowAddresses(unsigned bits, bool observed, bool reuseStack) {
  using Memory = vereda::memory::Memory;
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  Memory mem(t, dl);
  mem.reuseStack = reuseStack;
  auto st = mem.initial();
  auto sat = [&](Term x) {
    return (*solver)->checkSatAssuming({t.queryTerm(x)}) == camada::CheckResult::SAT;
  };
  Term live = t.symbol("live", (*solver)->mkBoolSort());
  llvm::SmallVector<std::pair<Memory::Kind, Term>, 8> objects;
  for (auto kind : {Memory::Kind::Heap, Memory::Kind::Static, Memory::Kind::Code,
                    Memory::Kind::Stack}) {
    mem.observing = observed;
    objects.push_back({kind, mem.allocate(t.bv(4, bits), 1, live, true, kind,
                                          kind == Memory::Kind::Stack ? &st : nullptr)});
  }
  for (uint64_t address : {uint64_t(1), Memory::FirstPage - 1, Memory::FirstPage + 1}) {
    Term a = t.bv(address, bits), result = mem.fromAddress(a);
    Term none = t.boolean(true);
    for (auto [kind, p] : objects) {
      Term offset = t.sub(a, mem.address(p));
      Term strictly = t.land(live, t.ult(offset, t.bv(4, bits)));
      // Hidden objects keep their order: only the first can start the page.
      if (address < Memory::FirstPage || kind == Memory::Kind::Static)
        assert(sat(strictly) == (address >= Memory::FirstPage || kind == Memory::Kind::Heap));
      assert(!sat(t.land(strictly, t.lnot(t.eq(result, mem.advance(p, offset))))));
      none = t.land(none, t.lnot(t.land(live, t.ule(offset, t.bv(4, bits)))));
    }
    Term outside = mem.ptr(t.bv(0, mem.object(result).width()), a);
    assert(sat(none) && !sat(t.land(none, t.lnot(t.eq(result, outside)))));
  }
}

// Compare the symbolic address lookup with full modular containment. In
// particular a code entry beats one-past of an adjacent object in either
// allocation order, and an absent object cannot affect the chosen offset.
static void codeBoundaries(unsigned bits) {
  using Memory = vereda::memory::Memory;
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  Memory mem(t, dl);
  Term a = t.symbol("cast", (*solver)->mkBVSort(bits));
  Term live = t.symbol("present", (*solver)->mkBoolSort());
  Term expected = mem.ptr(t.bv(0, mem.object(mem.null()).width()), a);
  Term start = mem.null();
  auto add = [&](Memory::Kind kind, unsigned n, Term exists) {
    mem.observing = true;
    Term size = t.bv(n, bits);
    Term p = mem.allocate(size, 1, exists, true, kind);
    Term base = mem.address(p), offset = t.sub(a, base);
    expected = t.ite(t.land(exists, t.ule(offset, size)), mem.advance(p, offset), expected);
    start = t.ite(t.land(exists, t.eq(a, base)), p, start);
    return p;
  };
  Term data = add(Memory::Kind::Static, 4, t.boolean(true));
  Term f = add(Memory::Kind::Code, 1, t.boolean(true));
  Term g = add(Memory::Kind::Code, 1, t.boolean(true));
  add(Memory::Kind::Static, 1, live);
  Term result = mem.fromAddress(a);
  expected = t.ite(t.eq(start, mem.null()), expected, start);
  // Fix two bases to keep the proof small. The cast, the other two
  // addresses and which side of a boundary the code occupies remain free.
  Term fixed = t.land(t.eq(mem.address(data), t.bv(8192, bits)),
                      t.eq(mem.address(g), t.bv(8200, bits)));
  assert((*solver)->checkSatAssuming({t.solverTerm(fixed),
                                      t.solverTerm(t.lnot(t.eq(result, expected)))}) ==
         camada::CheckResult::UNSAT);
  auto possible = [&](Term cond) {
    assert((*solver)->checkSatAssuming({t.solverTerm(fixed), t.solverTerm(cond)}) ==
           camada::CheckResult::SAT);
  };
  possible(t.land(t.eq(a, mem.address(mem.advance(data, t.bv(4, bits)))), t.eq(result, f)));
  possible(t.land(t.eq(a, mem.address(mem.advance(g, t.bv(1, bits)))), t.eq(result, f)));
  possible(t.eq(result, mem.advance(f, t.bv(1, bits))));
}

// Keep the independent boundary matrices separate from the deep-choice stress
// checks so each unit has a small CPU budget under parallel CTest runs.
static void addressBoundaries(unsigned bits) {
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto prove = [&](Term claim) {
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(claim))}) ==
             camada::CheckResult::UNSAT);
    };
    // Two consecutive runs with a private object in the middle. The selector
    // can also designate null or an ID outside either end of the table.
    Term first, expected = t.boolean(false);
    for (unsigned n = 0; n < 7; ++n) {
      Term p = mem.allocate(t.bv(4, bits), 4, t.boolean(true), n != 3);
      if (!n)
        first = p;
    }
    unsigned width = mem.object(first).width();
    Term id = t.symbol("owner", (*solver)->mkBVSort(width));
    for (unsigned n : {1, 2, 3, 5, 6, 7})
      expected = t.lor(expected, t.eq(id, t.bv(n, width)));
    prove(t.eq(mem.checked(mem.ptr(id, t.bv(0, bits))), expected));

    // A suffix containing only integers gains a direct base, then another
    // integer. Distribution must still find the base in the middle.
    auto sort = (*solver)->mkBVSort(bits);
    Term index = t.symbol("index", sort);
    Term table = t.symbol("table", (*solver)->mkArraySort(sort, sort));
    for (unsigned n = 0; n < 4; ++n) {
      Term value = n == 2 ? mem.address(first) : t.bv(n + 1, bits);
      table = t.store(table, t.bv(n, bits), value);
      Term decoded = mem.fromAddress(t.select(table, index));
      if (n >= 2)
        prove(t.implies(t.eq(index, t.bv(2, bits)), t.eq(decoded, first)));
    }
  }
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term size = t.bv(16, bits);
    Term p = mem.allocate(size, 1, t.boolean(true));
    Term q = mem.allocate(size, 1, t.boolean(true));
    Term g = t.symbol("present", (*solver)->mkBoolSort());
    Term optional = mem.allocate(size, 1, g);
    Term i = t.symbol("index", (*solver)->mkBVSort(bits));
    Term within = mem.advance(p, t.bvand(i, t.bv(15, bits)));
    Term end = mem.advance(p, size);
    assert(mem.offsetsPreserveOrder(p, end));
    assert(mem.offsetsPreserveOrder(within, end));
    assert(!mem.offsetsPreserveOrder(p, mem.advance(p, t.bv(17, bits))));
    assert(!mem.offsetsPreserveOrder(p, mem.advance(p, t.bv(-1, bits))));
    assert(!mem.offsetsPreserveOrder(p, mem.advance(p, i)));
    assert(!mem.offsetsPreserveOrder(p, q));
    assert(!mem.offsetsPreserveOrder(mem.null(), mem.null()));
    assert(!mem.offsetsPreserveOrder(optional, mem.advance(optional, size)));
    mem.setContext(g);
    assert(mem.offsetsPreserveOrder(optional, mem.advance(optional, size)));
    mem.known = [&](Term x) -> std::optional<Terms::Bounds> {
      if (x == i)
        return Terms::Bounds{0, 16, 0, 16};
      return std::nullopt;
    };
    assert(mem.offsetsPreserveOrder(p, mem.advance(p, i)));
    mem.known = {};
    mem.setContext({});
    assert(!mem.offsetsPreserveOrder(optional, mem.advance(optional, size)));
    assert(!mem.offsetsPreserveOrder(p, mem.advance(p, i)));
    vereda::memory::Memory tracked(t, dl, true);
    auto state = tracked.initial();
    auto root = tracked.allocate(size, 1, t.boolean(true));
    auto symbolic = tracked.advance(root, i);
    tracked.markInitialised(state, root);
    auto backing = state.init;
    assert(t.isTrue(tracked.initBytes(state, symbolic, 1).front()));
    assert(state.init == backing);
    tracked.markUninitialised(state, root);
    assert(t.isFalse(tracked.initBytes(state, symbolic, 1).front()));
    assert(state.init == backing);
    tracked.setInitBytes(state, root, {t.boolean(true)});
    assert(!t.isFalse(tracked.initBytes(state, symbolic, 1).front()));
    Term less = t.ult(mem.address(within), mem.address(end));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(less))}) ==
           camada::CheckResult::UNSAT);
  }
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.trackGarbage = true;
    Term g = t.symbol("branch", (*solver)->mkBoolSort());
    Term p = mem.allocate(t.bv(16, bits), 8, t.boolean(true));
    Term q = mem.allocate(t.bv(16, bits), 8, t.boolean(true));
    Term choice = t.ite(g, p, q);
    auto layout = mem.markLayout();
    assert(t.isTrue(mem.equal(choice, choice)));
    Term eq = mem.equal(choice, p);
    assert(mem.markLayout().placedCount == layout.placedCount);
    assert(mem.markLayout().bases == layout.bases);
    auto prove = [&](Term expected) {
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(expected))}) ==
             camada::CheckResult::UNSAT);
    };
    prove(t.eq(eq, g));
    Term x = t.symbol("offset", (*solver)->mkBVSort(bits));
    for (unsigned align : {1u, 2u, 4u, 8u})
      prove(t.eq(mem.aligned(mem.advance(p, x), align),
                 t.eq(t.bvand(x, t.bv(align - 1, bits)), t.bv(0, bits))));

    // A symbolic byte of a runtime pointer agrees with a little-endian
    // shift of the whole word at every position.
    llvm::LLVMContext ctx;
    auto state = mem.initial();
    mem.runtimePointers(state, p, t.bv(16, bits));
    Term word = mem.load(state, p, llvm::IntegerType::get(ctx, bits));
    Term byte = mem.load(state, mem.advance(p, x), llvm::Type::getInt8Ty(ctx));
    Term selected = t.extract(t.lshr(word, t.mul(x, t.bv(8, bits))), 7, 0);
    prove(t.implies(t.ult(x, t.bv(bits / 8, bits)), t.eq(byte, selected)));
  }

  for (uint64_t align : {1u, 2u, 4u, 16u, 64u})
    for (uint64_t size : {uint64_t(0), uint64_t(1), align - 1, align, align + 1}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      vereda::memory::Memory mem(t, dl);
      Term exists = t.symbol("exists", (*solver)->mkBoolSort());
      Term p = mem.allocate(t.bv(size, bits), align, exists);
      Term base = mem.address(p);
      Term a = t.symbol("address", (*solver)->mkBVSort(bits));
      Term recovered = mem.fromAddress(a);
      // Repeated CIL ptrtoint/inttoptr field accesses must not rebuild the
      // base-table lookup and all object-range tests at every conversion.
      assert(mem.address(recovered) == a);
      Term expanded = t.add(mem.address(mem.ptr(mem.object(recovered), t.bv(0, bits))), mem.offset(recovered));
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(expanded, a)))}) ==
             camada::CheckResult::UNSAT);
      Term offset = t.sub(a, base);
      Term inside = t.land(exists, t.ule(offset, t.bv(size, bits)));
      Term expected = t.ite(inside, mem.ptr(mem.object(p), offset),
                           mem.ptr(t.bv(0, mem.object(p).width()), a));
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(recovered, expected)))}) ==
             camada::CheckResult::UNSAT);
    }
}

// A large reverse prefix and pending ranges exercise interleaving and a
// shared run gap. Conditional objects can occupy the same address; a pending
// interval inside a committed interval must be rejected.
static void bufferedLayout(unsigned bits) {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  vereda::memory::Memory mem(t, dl);
  Term present = t.symbol("layout_present", (*solver)->mkBoolSort());
  const unsigned capacity = bits, count = capacity + 4;
  Term prefix = t.boolean(true);
  for (unsigned i = 0; i < capacity; ++i) {
    Term exists = i == 3 ? present : i == 4 ? t.lnot(present) : t.boolean(true);
    mem.observing = true;
    Term base = mem.address(mem.allocate(t.bv(i == 1 ? 16 : 4, bits), 4, exists));
    unsigned position = count - (i == 4 ? 3 : i);
    prefix = t.land(prefix, t.eq(base, t.bv(4096 + 64 * position, bits)));
  }
  // Every suffix uses this same concrete prefix. Assert it once so the
  // solver can simplify the committed runs before computing gap positions.
  t.addConstraint(prefix);
  auto objects = mem.markObjects();
  auto layout = mem.markLayout();
  auto constraints = t.markConstraints();
  unsigned visit = 0;
  auto suffix = [&](bool bothGuards) {
    Term good = t.boolean(true), collision = good, last;
    for (unsigned i = 0; i < 4; ++i) {
      Term exists = i == 0 ? present : i == 1 ? t.lnot(present) : t.boolean(true);
      mem.observing = true;
      Term base = mem.address(mem.allocate(t.bv(4, bits), 4, exists));
      Term expected = t.bv(4096 + 64 * 5 + 16 * (i < 2 ? 1 : i), bits);
      Term overlap = i == 3 ? t.bv(4096 + 64 * (count - 1) + 4, bits) : expected;
      good = t.land(good, t.eq(base, expected));
      collision = t.land(collision, t.eq(base, overlap));
      last = base;
    }
    // The run gap itself must reject overlap, before numeric-owner lemmas.
    assert((*solver)->checkSatAssuming({t.solverTerm(present), t.solverTerm(collision)}) ==
           camada::CheckResult::UNSAT);
    Term probe = t.symbol("layout_probe" + std::to_string(visit++), (*solver)->mkBVSort(bits));
    mem.fromAddress(probe);
    good = t.land(good, t.eq(probe, last));
    collision = t.land(collision, t.eq(probe, last));
    for (Term guard : {present, t.lnot(present)}) {
      assert((*solver)->checkSatAssuming({t.solverTerm(guard), t.solverTerm(good)}) ==
             camada::CheckResult::SAT);
      assert((*solver)->checkSatAssuming({t.solverTerm(guard), t.solverTerm(collision)}) ==
             camada::CheckResult::UNSAT);
      if (!bothGuards) break;
    }
  };
  suffix(true);
  t.rollbackConstraints(constraints);
  mem.rollbackObjects(objects);
  mem.rollbackLayout(std::move(layout));
  suffix(false);
}

// Probe concrete layouts on both sides of every interval boundary. This uses
// allocation and lazy placement, including conditional existence, rather than
// rebuilding the separation formula in the test.
static void separationBoundaries(unsigned bits) {
  for (bool deferred : {false, true})
   for (bool conditional : {false, true})
    for (bool endpoints : {false, true})
  for (unsigned alignment : {1u, 4u, 16u})
    for (unsigned size : {0u, 1u, 4u, 17u, 4096u})
      for (unsigned mode : {0u, 1u, 2u}) {
        auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
        assert(solver);
        Terms t(**solver);
        llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
        vereda::memory::Memory mem(t, dl);
        mem.deferFreeOrder = deferred;
        if (endpoints) mem.useEndpointDisjointness();
        Term present = t.symbol("present", (*solver)->mkBoolSort());
        bool aObserved = mode != 2, bObserved = mode != 1;
        mem.observing = aObserved;
        Term a = mem.address(mem.allocate(t.bv(size, bits), alignment,
            conditional ? present : t.boolean(true)));
        mem.observing = bObserved;
        Term b = mem.address(mem.allocate(t.bv(4, bits), 4, t.boolean(true)));
        Term distance = t.ite(t.ult(a, b), t.sub(b, a), t.sub(a, b));
        Term minimum = t.bv(std::min(size, 4u), bits);
        assert(mem.separatedBy(distance, t.bv(1, bits)) == (size && !conditional));
        mem.setContext(present);
        assert(mem.separatedBy(distance, minimum));
        assert(!mem.separatedBy(distance, t.bv(std::min(size, 4u) + 1, bits)));
        mem.setContext({});
        if (deferred) t.releaseChainOrder();
        for (int64_t delta : {-4112, -4096, -32, -16, -8, -4, 0, 4, 8, 16, 32, 4096, 4112}) {
          const int64_t base = 65536;
          bool aligned = (base + delta) % 4 == 0;
          int64_t aFirst = base - !aObserved;
          int64_t aLast = base + (aObserved ? (size ? size - 1 : 0) : size);
          int64_t bFirst = base + delta - !bObserved;
          int64_t bLast = base + delta + (bObserved ? 3 : 4);
          bool separate = aLast < bFirst || bLast < aFirst;
          Term positions = t.land(t.eq(a, t.bv(base, bits)), t.eq(b, t.bv(base + delta, bits)));
          auto check = [&](Term guard, bool sat) {
            assert((*solver)->checkSatAssuming({t.solverTerm(guard), t.solverTerm(positions)}) ==
                   (sat ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
          };
          check(present, aligned && separate);
          check(t.lnot(present), aligned && (conditional || separate));
        }
      }
}

// Any aggregation of the hidden chain must reject overlap with every live
// member while preserving internal gaps and absent rows. Lazy placement is
// deliberately reversed relative to allocation order.
static void hiddenChainBoundaries(unsigned bits) {
  for (bool observedFirst : {false, true})
   for (bool conditional : {false, true}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.deferFreeOrder = true;
    Term present = t.symbol("hidden_present", (*solver)->mkBoolSort());
    Term observed;
    auto observe = [&] {
      mem.observing = true;
      observed = mem.address(mem.allocate(t.bv(4, bits), 4, t.boolean(true)));
    };
    if (observedFirst) observe();
    std::vector<Term> hidden;
    for (unsigned i = 0; i < 20; ++i)
      hidden.push_back(mem.allocate(t.bv(8, bits), 4, conditional ? present : t.boolean(true)));
    Term positions = t.boolean(true);
    for (unsigned i = 0; i < hidden.size(); ++i) {
      Term base = mem.address(hidden[conditional ? i : hidden.size() - 1 - i]);
      positions = t.land(positions, t.eq(base, t.bv(65536 + 64 * i, bits)));
    }
    if (!observedFirst) observe();
    t.releaseChainOrder();
    for (unsigned i = 0; i < hidden.size(); ++i)
      for (unsigned delta : {0u, 4u, 8u, 12u, 16u, 32u}) {
        Term at = t.land(positions, t.eq(observed, t.bv(65536 + 64 * i + delta, bits)));
        for (bool live : {false, true}) {
          Term guard = live ? present : t.lnot(present);
          bool sat = (conditional && !live) || delta > 8;
          assert((*solver)->checkSatAssuming({t.solverTerm(guard), t.solverTerm(at)}) ==
                 (sat ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
        }
      }
  }
}

// Check the standalone query in an independent solver. The original solver
// must still be free to use the optional chain on its first attempt.
static void exactDump(Terms &t, Term claim, bool sat) {
  auto script = t.dumpExact(claim, /*inductionStep=*/false);
  bitwuzla::TermManager tm;
  bitwuzla::Options options;
  bitwuzla::parser::Parser parser(tm, options);
  parser.parse(script, /*parse_only=*/true, /*parse_file=*/false);
  assert(parser.bitwuzla()->check_sat() ==
         (sat ? bitwuzla::Result::SAT : bitwuzla::Result::UNSAT));
}

// A check that only uses object identities need not publish the heap
// layout. A later address comparison must still see all live neighbours
// and any vacant part of the released block.
static void delayedHeap(unsigned bits) {
  using Memory = vereda::memory::Memory;
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  t.delayLayout();
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  Memory mem(t, dl);
  mem.reuseFreed = true;
  auto st = mem.initial();
  auto heap = [&](unsigned size) {
    return mem.allocate(t.bv(size, bits), 4, t.boolean(true), true, Memory::Kind::Heap,
                        &st, {}, /*freshStack=*/false, /*guaranteed=*/true);
  };
  auto old = heap(32), live = heap(4);
  mem.free(st, old);
  auto next = heap(4);
  // Releasing live now cannot license overlap at the previous allocation.
  mem.free(st, live);
  auto later = heap(4);
  assert(t.delayingLayout());
  auto check = [&](Term condition) {
    return (*solver)->checkSatAssuming({t.queryTerm(condition)});
  };
  assert(check(mem.freed(st, old)) == camada::CheckResult::SAT);
  assert(t.delayingLayout());
  Term overlap = t.eq(mem.address(next), mem.address(live));
  Term split = t.eq(mem.address(next), t.add(mem.address(old), t.bv(4, bits)));
  Term after = t.eq(mem.address(later), mem.address(live));
  exactDump(t, after, true);
  exactDump(t, overlap, false);
  exactDump(t, split, true);
  assert(t.delayingLayout());
  assert(check(overlap) == camada::CheckResult::UNSAT);
  assert(!t.delayingLayout());
  assert(check(split) == camada::CheckResult::SAT);
  assert(check(after) == camada::CheckResult::SAT);
}

static void pendingLayoutDump(unsigned bits) {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  Term a = t.symbol("a", (*solver)->mkBVSort(bits));
  Term b = t.symbol("b", (*solver)->mkBVSort(bits));
  t.delayLayout();
  Term fixed = t.eq(a, t.bv(4096, bits));
  t.addLayout(fixed);
  assert(t.deferSeparation(t.boolean(true), a, a, b, b));
  auto epoch = t.constraintsEpoch();
  exactDump(t, t.lnot(fixed), false);
  exactDump(t, t.eq(a, b), false);
  exactDump(t, t.eq(b, t.bv(4097, bits)), true);
  assert(t.delayingLayout() && t.constraintsEpoch() == epoch);
  assert(!t.separationsEager() && !t.separations().front().asserted);
}

// Two observed objects still generate a full budget of pair comparisons
// against a long hidden chain. The optional order must be retractable even
// after rollback, and adjacency is legal only between the observed objects.
static void mixedOrder(unsigned bits) {
  for (unsigned count : {1u, bits / 2}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.deferFreeOrder = true;
    auto place = [&](bool observed) {
      mem.observing = observed;
      return mem.address(mem.allocate(t.bv(4, bits), 4, t.boolean(true)));
    };
    Term first = place(true);
    Term hidden = place(false);
    for (unsigned i = 1; i < count; ++i)
      place(false);
    Term last = place(true);
    Term adjacent = t.eq(first, t.add(last, t.bv(4, bits)));
    Term overlap = t.eq(hidden, last);
    auto check = [&] {
      // Dump both the original and restored queue. A dump must materialize
      // the exact order without consuming the chain or any deferred range.
      auto order = t.chainOrder();
      assert(order);
      auto epoch = t.constraintsEpoch();
      auto before = mem.markLayout().freeOrder;
      exactDump(t, adjacent, true);
      exactDump(t, overlap, false);
      exactDump(t, order, false);
      assert(t.chainOrder() == order && t.constraintsEpoch() == epoch);
      auto after = mem.markLayout().freeOrder;
      assert(!after.emitted && after.deferred.size() == before.deferred.size());
      assert(t.hasDeferredFreeOrder() == (count > 1));
      if (count > 1) {
        assert((*solver)->checkSatAssuming(t.withChainOrder({t.queryTerm(adjacent)})) ==
               camada::CheckResult::UNSAT);
        t.releaseChainOrder();
      }
      assert((*solver)->checkSatAssuming({t.queryTerm(adjacent)}) == camada::CheckResult::SAT);
      assert((*solver)->checkSatAssuming({t.queryTerm(overlap)}) == camada::CheckResult::UNSAT);
    };
    auto layout = mem.markLayout();
    auto mark = t.markConstraints();
    check();
    t.rollbackConstraints(mark);
    mem.rollbackLayout(std::move(layout));
    check();
  }
}

// Publishing rows inside nested checkpoints must not leave a pinned row
// for an allocation that later reuses the same object number.
static void layoutRows(unsigned bits) {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  vereda::memory::Memory mem(t, dl);
  auto alloc = [&](unsigned n) { return mem.allocate(t.bv(n, bits), 8, t.boolean(true)); };
  Term p = alloc(8);
  Term index = t.symbol("layout_row", (*solver)->mkBVSort(mem.object(p).width()));
  auto check = [&](Term q, unsigned n) {
    Term read = mem.size(index);
    Term bad = t.land(t.eq(index, mem.object(q)), t.lnot(t.eq(read, t.bv(n, bits))));
    assert((*solver)->checkSatAssuming({t.solverTerm(bad)}) == camada::CheckResult::UNSAT);
  };
  auto outer = mem.markLayout();
  auto outerScope = t.markConstraints();
  check(p, 8);
  auto inner = mem.markLayout();
  auto innerScope = t.markConstraints();
  auto objects = mem.markObjects();
  Term q = alloc(16);
  check(q, 16);
  mem.address(p);
  t.rollbackConstraints(innerScope);
  mem.rollbackObjects(objects);
  mem.rollbackLayout(std::move(inner));
  Term r = alloc(24);
  assert(mem.object(r) == mem.object(q));
  check(r, 24);
  t.rollbackConstraints(outerScope);
  mem.rollbackObjects(objects);
  mem.rollbackLayout(std::move(outer));
  check(p, 8);
  check(alloc(32), 32);
}

int main(int argc, char **argv) {
  layoutRows(32);
  layoutRows(64);
  if (argc == 2 || argc == 3) {
    std::string_view width(argv[1]);
    assert(width == "32" || width == "64");
    unsigned bits = width == "32" ? 32 : 64;
    if (argc == 3) {
      if (std::string_view(argv[2]) == "separation") {
        separationBoundaries(bits);
        hiddenChainBoundaries(bits);
        mixedOrder(bits);
        pendingLayoutDump(bits);
        delayedHeap(bits);
      }
      else {
        assert(std::string_view(argv[2]) == "buffer");
        bufferedLayout(bits);
      }
    } else {
      addressBoundaries(bits);
      codeBoundaries(bits);
    }
    return 0;
  }
  assert(argc == 1);
  knownGlobal(32);
  knownGlobal(64);
  for (unsigned bits : {32u, 64u})
    for (bool observed : {false, true})
      for (bool reuseStack : {false, true})
        lowAddresses(bits, observed, reuseStack);

  // Both ordinary and observed placements stop before the reserved error page.
  // Symbolic extents must preserve the exact boundary, reject wrapping ranges,
  // and impose no capacity constraint on an allocation that does not exist.
  for (unsigned bits : {32u, 64u})
    for (bool observed : {false, true}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      vereda::memory::Memory mem(t, dl);
      Term size = t.symbol("extent", (*solver)->mkBVSort(bits));
      Term exists = t.symbol("exists", (*solver)->mkBoolSort());
      mem.observing = observed;
      Term base = mem.address(mem.allocate(size, 1, exists));
      Term top = t.bv(-int64_t(vereda::memory::Memory::FirstPage), bits);
      auto possible = [&](Term live, Term n, Term b) {
        return (*solver)->checkSatAssuming({t.queryTerm(live),
            t.queryTerm(t.eq(size, n)), t.queryTerm(t.eq(base, b))});
      };
      for (Term n : {t.bv(0, bits), t.bv(1, bits), t.bv(17, bits),
                     t.sub(top, t.bv(vereda::memory::Memory::FirstPage, bits))}) {
        Term last = t.sub(top, n);
        assert(possible(exists, n, last) == camada::CheckResult::SAT);
        assert(possible(exists, n, t.add(last, t.bv(1, bits))) ==
               camada::CheckResult::UNSAT);
      }
      for (Term n : {t.add(top, t.bv(1, bits)), t.bv(-1, bits)}) {
        Term low = t.bv(vereda::memory::Memory::FirstPage, bits);
        assert(possible(exists, n, low) == camada::CheckResult::UNSAT);
        assert(possible(t.lnot(exists), n, low) == camada::CheckResult::SAT);
      }
    }

  // Fixed reusable stack ranges have the same inclusive endpoint limit.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.reuseStack = true;
    auto st = mem.initial();
    Term exists = t.symbol("stack.live", (*solver)->mkBoolSort());
    Term size = t.bv(17, bits);
    Term base = mem.address(mem.allocate(size, 1, exists, false,
                                         vereda::memory::Memory::Kind::Stack, &st));
    Term last = t.sub(t.bv(-int64_t(vereda::memory::Memory::FirstPage), bits), size);
    auto possible = [&](Term active, Term start) {
      return (*solver)->checkSatAssuming({t.queryTerm(active), t.queryTerm(t.eq(base, start))});
    };
    assert(possible(exists, last) == camada::CheckResult::SAT);
    assert(possible(exists, t.add(last, t.bv(1, bits))) == camada::CheckResult::UNSAT);
    assert(possible(exists, t.bv(-1, bits)) == camada::CheckResult::UNSAT);
    assert(possible(t.lnot(exists), t.bv(-1, bits)) == camada::CheckResult::SAT);
  }

  // Observed objects may meet in every range, but bytes and empty starts stay distinct.
  for (unsigned bits : {32u, 64u})
    for (auto kind : {vereda::memory::Memory::Kind::Static,
                      vereda::memory::Memory::Kind::Stack,
                      vereda::memory::Memory::Kind::Heap})
      for (bool low : {false, true}) {
        if (low && kind != vereda::memory::Memory::Kind::Heap) continue;
        auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
        assert(solver);
        Terms t(**solver);
        llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
        vereda::memory::Memory mem(t, dl);
        auto alloc = [&](unsigned n) {
          mem.observing = true;
          return mem.allocate(t.bv(n, bits), 1, t.boolean(true), true, kind);
        };
        Term p = alloc(4), q = alloc(4), z = alloc(0), zz = alloc(0);
        Term a = mem.address(p), b = mem.address(q);
        Term fixed = t.eq(a, t.bv(low ? 16 : 8192, bits));
        Term adjacent = t.land(fixed, t.eq(b, t.add(a, t.bv(4, bits))));
        Term equal = mem.equal(mem.advance(p, t.bv(4, bits)), q);
        assert((*solver)->checkSatAssuming({t.queryTerm(adjacent), t.queryTerm(equal)}) ==
               camada::CheckResult::SAT);
        assert((*solver)->checkSatAssuming({t.queryTerm(fixed),
               t.queryTerm(t.eq(b, t.add(a, t.bv(3, bits))))}) == camada::CheckResult::UNSAT);
        assert((*solver)->checkSatAssuming({t.queryTerm(mem.equal(z, zz))}) ==
               camada::CheckResult::UNSAT);
        assert((*solver)->checkSatAssuming({t.queryTerm(mem.equal(q, z))}) ==
               camada::CheckResult::UNSAT);
      }

  // An observed base wins over a one-past match even when deferred layout
  // reverses IDs.
  for (unsigned bits : {32u, 64u})
    for (bool reversed : {false, true}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      t.delayLayout();
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      vereda::memory::Memory mem(t, dl);
      mem.observing = true;
      Term first = mem.allocate(t.bv(4, bits), 1, t.boolean(true));
      mem.observing = true;
      Term second = mem.allocate(t.bv(4, bits), 1, t.boolean(true));
      Term below = reversed ? second : first, above = reversed ? first : second;
      Term b = mem.address(below), a = mem.address(above);
      Term end = t.add(b, t.bv(4, bits));
      Term adjacent = t.eq(end, a);
      Term x = t.symbol("rebuilt-address", (*solver)->mkBVSort(bits));
      // Recover before learning which interval contains x as well: this
      // exercises the complete selector and its starting-base priority.
      Term unconstrained = mem.fromAddress(x);
      // Explicit inclusive containment also exercises the entailed-match shortcut.
      Term context = t.land(t.ule(t.sub(x, b), t.bv(4, bits)), t.eq(x, a));
      mem.setContext(context);
      Term generic = mem.fromAddress(x), direct = mem.fromAddress(end);
      auto reject = [&](Term bad) {
        assert((*solver)->checkSatAssuming({t.queryTerm(context), t.queryTerm(adjacent),
                                           t.queryTerm(bad)}) == camada::CheckResult::UNSAT);
      };
      reject(t.lnot(t.eq(generic, above)));
      reject(t.lnot(t.eq(unconstrained, above)));
      reject(t.lnot(t.eq(direct, above)));
      mem.setContext({});
      // Without an adjacent base, recovery retains the one-past offset and
      // bounds checking must inspect this integer-decoded selector.
      Term gap = t.ult(end, a);
      Term recovered = mem.fromProgramAddress(x);
      bool heap, scalar;
      Term bad = mem.outOfBounds(recovered, 1, heap, scalar);
      assert((*solver)->checkSatAssuming({t.queryTerm(t.eq(x, end)), t.queryTerm(gap),
                                         t.queryTerm(t.lnot(bad))}) == camada::CheckResult::UNSAT);
    }

  // The same arbitrary address can have no owner on one branch, an
  // allocation on the sibling, and a conditional owner after the join.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term live = t.symbol("allocation-guard", (*solver)->mkBoolSort());
    Term p = mem.allocate(t.bv(8, bits), 1, live);
    Term x = t.symbol("raw-address", (*solver)->mkBVSort(bits));
    Term outside = mem.ptr(t.bv(0, mem.object(p).width()), x);
    Term shared = mem.fromAddress(x);
    assert(shared != outside);
    // An unpruned cast must not suppress a later absence proof.
    assert(mem.fromProgramAddress(x) == shared);
    Term fixed = t.bv(8192, bits);
    Term common = mem.fromProgramAddress(fixed);
    mem.setContext(t.lnot(live));
    assert(mem.fromProgramAddress(x) == outside);
    assert(mem.fromProgramAddress(x) == outside);
    assert(mem.fromAddress(x) == shared);
    mem.setContext(t.boolean(true));
    mem.decideCondition = [&](Term c) { return c == live ? 0 : -1; };
    assert(mem.fromProgramAddress(x) == outside);
    assert(mem.fromAddress(x) == shared);
    assert(mem.fromProgramAddress(fixed) == common);
    assert(mem.fromProgramAddress(x) == outside);

    // Deferred conversions consult their own event, even when the
    // current encoder would have excluded the allocation.
    mem.addressExists = [](uint64_t, Term exists) { return exists; };
    Term deferred = mem.fromProgramAddress(x);
    mem.addressExists = {};
    mem.decideCondition = {};
    mem.setContext(live);
    Term sibling = mem.fromProgramAddress(x);
    mem.setContext(t.boolean(true));
    Term joined = mem.fromProgramAddress(x);
    Term off = t.sub(x, mem.address(p));
    Term inside = t.land(live, t.ule(off, t.bv(8, bits)));
    Term expected = t.ite(inside, mem.ptr(mem.object(p), off), outside);
    assert((*solver)->checkSatAssuming({t.queryTerm(live),
        t.queryTerm(t.lnot(t.eq(sibling, expected)))}) == camada::CheckResult::UNSAT);
    for (Term result : {deferred, joined})
      assert((*solver)->checkSatAssuming({t.queryTerm(t.lnot(t.eq(result, expected)))}) ==
             camada::CheckResult::UNSAT);
  }

  // A new allocation can claim a previously external address. Rolling
  // back the allocation must also retire its selector, even for the same
  // integer term and a subsequent allocation with the same object ID.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term x = t.symbol("address-across-rollback", (*solver)->mkBVSort(bits));
    Term outside = mem.fromProgramAddress(x);
    auto objects = mem.markObjects();
    for (unsigned n : {4u, 8u}) {
      auto layout = mem.markLayout();
      auto constraints = t.markConstraints();
      Term p = mem.allocate(t.bv(n, bits), 4, t.boolean(true));
      Term decoded = mem.fromProgramAddress(x);
      assert(mem.fromProgramAddress(x) == decoded);
      Term at = t.eq(x, mem.address(p));
      assert((*solver)->checkSatAssuming({t.queryTerm(at)}) == camada::CheckResult::SAT);
      assert((*solver)->checkSatAssuming({t.queryTerm(at), t.queryTerm(t.lnot(t.eq(decoded, p)))}) ==
             camada::CheckResult::UNSAT);
      t.rollbackConstraints(constraints);
      mem.rollbackObjects(objects);
      mem.rollbackLayout(std::move(layout));
      assert(mem.fromProgramAddress(x) == outside);
    }
  }

  // An absent starting object must leave the one-past owner intact.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term active = t.symbol("starting-object-exists", (*solver)->mkBoolSort());
    mem.observing = true;
    Term first = mem.allocate(t.bv(4, bits), 1, t.boolean(true));
    mem.observing = true;
    Term second = mem.allocate(t.bv(4, bits), 1, active);
    Term end = t.add(mem.address(first), t.bv(4, bits));
    Term x = t.symbol("conditional-start-address", (*solver)->mkBVSort(bits));
    Term recovered = mem.fromAddress(x);
    Term setup = t.land(t.eq(x, end), t.eq(end, mem.address(second)));
    for (bool present : {false, true}) {
      Term condition = t.land(setup, present ? active : t.lnot(active));
      assert((*solver)->checkSatAssuming({t.queryTerm(condition)}) == camada::CheckResult::SAT);
      Term expected = present ? second : mem.ptr(mem.object(first), t.bv(4, bits));
      assert((*solver)->checkSatAssuming({t.queryTerm(condition),
          t.queryTerm(t.lnot(t.eq(recovered, expected)))}) == camada::CheckResult::UNSAT);
    }
  }

  // A query independent of addresses can omit the whole bounded chain.
  // Reading its first base makes even the last guarded placement observable.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    t.delayLayout();
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term one = t.bv(1, bits);
    Term first = mem.address(mem.allocate(one, 1, t.boolean(true)));
    Term guard = t.symbol("exists", (*solver)->mkBoolSort());
    mem.allocate(one, 1, guard);
    assert((*solver)->checkSatAssuming({t.queryTerm(guard)}) == camada::CheckResult::SAT);
    std::string formula;
    (*solver)->dump(formula);
    assert(formula.find("base#") == std::string::npos);
    // The first object ends where the last page starts (Memory::belowLastPage).
    Term last = t.eq(first, t.bv(-int64_t(vereda::memory::Memory::FirstPage) - 1, bits));
    assert((*solver)->checkSatAssuming({t.queryTerm(last), t.queryTerm(guard)}) ==
           camada::CheckResult::UNSAT);
    t.renew();
    assert((*solver)->checkSatAssuming({t.queryTerm(last), t.queryTerm(t.lnot(guard))}) ==
           camada::CheckResult::SAT);
  }

  // A later observed ordinary object can take the address 0x1000 or precede
  // the first base, while remaining disjoint from both earlier objects and
  // crossing low heap allocations (#2216); it may meet them at one past.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term four = t.bv(4, bits);
    mem.observing = true;
    Term a = mem.address(mem.allocate(four, 4, t.boolean(true), true));
    mem.observing = true;
    Term b = mem.address(mem.allocate(four, 4, t.boolean(true), true));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(b, t.bv(4096, bits)))}) ==
           camada::CheckResult::SAT);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.ult(b, a))}) ==
           camada::CheckResult::SAT);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.ult(a, b))}) ==
           camada::CheckResult::SAT);
    Term overlap = t.land(t.ult(a, t.add(b, four)), t.ult(b, t.add(a, four)));
    assert((*solver)->checkSatAssuming({t.solverTerm(overlap)}) ==
           camada::CheckResult::UNSAT);
    mem.observing = true;
    Term heap = mem.address(
        mem.allocate(t.bv(8192, bits), 8, t.boolean(true), true, vereda::memory::Memory::Kind::Heap));
    Term lowOverlap = t.land(t.ult(heap, t.bv(4096, bits)), t.ugt(t.add(heap, t.bv(8192, bits)), b));
    assert((*solver)->checkSatAssuming({t.solverTerm(lowOverlap)}) ==
           camada::CheckResult::UNSAT);
  }

  // A speculative suffix may first expose prefix objects. Rebuilding after
  // rollback must restore every pair, including a simultaneous reverse order.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.observing = true;
    Term a = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    Term hiddenExists = t.symbol("hidden_exists", (*solver)->mkBoolSort());
    Term hidden1 = mem.allocate(t.bv(4, bits), 4, hiddenExists, false);
    mem.observing = true;
    Term b = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    Term hidden2 = mem.allocate(t.bv(4, bits), 4, t.boolean(true), false);
    mem.observing = true;
    Term c = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
    auto layout = mem.markLayout();
    auto constraints = t.markConstraints();
    auto check = [&] {
      Term h1 = mem.address(hidden1), h2 = mem.address(hidden2);
      Term aa = mem.address(a), bb = mem.address(b), cc = mem.address(c);
      Term reverse = t.land(t.ult(cc, bb), t.ult(bb, aa));
      assert((*solver)->checkSatAssuming({t.solverTerm(hiddenExists), t.solverTerm(reverse)}) == camada::CheckResult::SAT);
      assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(aa, cc))}) == camada::CheckResult::UNSAT);
      assert((*solver)->checkSatAssuming({t.solverTerm(hiddenExists), t.solverTerm(t.uge(h1, h2))}) == camada::CheckResult::UNSAT);
      assert((*solver)->checkSatAssuming({t.solverTerm(hiddenExists), t.solverTerm(t.eq(aa, h1))}) == camada::CheckResult::UNSAT);
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(hiddenExists)), t.solverTerm(t.eq(aa, h1))}) ==
             camada::CheckResult::SAT);
    };
    check();
    t.rollbackConstraints(constraints);
    mem.rollbackLayout(std::move(layout));
    check();
  }

  // Nested projected choices fold only when every possible object agrees.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    Term four = t.bv(4, bits);
    Term p = mem.allocate(four, 4, t.boolean(true));
    for (unsigned i = 1; i < 128; ++i) {
      Term q = mem.allocate(four, 4, t.boolean(true));
      p = t.ite(t.symbol("pick" + std::to_string(i), (*solver)->mkBoolSort()), p, q);
    }
    assert(mem.size(mem.object(p)) == four);
    Term choose = t.symbol("different", (*solver)->mkBoolSort());
    Term larger = mem.allocate(t.bv(8, bits), 4, t.boolean(true));
    Term mixed = mem.size(mem.object(t.ite(choose, p, larger)));
    Term expected = t.ite(choose, four, t.bv(8, bits));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(mixed, expected)))}) ==
           camada::CheckResult::UNSAT);
    Term unknown = t.symbol("unknown_object", (*solver)->mkBVSort(mem.object(p).width()));
    assert(!t.constant(mem.size(unknown)));
  }
  // Unknown external code addresses and invalid object provenance differ.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    unsigned objBits = mem.object(mem.null()).width();
    Term external = mem.ptr(t.bv(0, objBits), t.bv(1234, bits));
    Term invalid = mem.ptr(t.bv(-2, objBits), t.bv(0, bits));
    auto unknownCode = mem.invalidCode(external), badCode = mem.invalidCode(invalid);
    assert(t.isFalse(unknownCode.data) && t.isFalse(unknownCode.offset) &&
           t.isFalse(unknownCode.invalid));
    assert(t.isTrue(badCode.invalid));
    Term g = t.symbol("invalid_choice", (*solver)->mkBoolSort());
    auto chosen = mem.invalidCode(t.ite(g, invalid, external));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(chosen.invalid, g)))}) ==
           camada::CheckResult::UNSAT);
    // The same raw address may now overlap an object allocated later.
    auto before = mem.markObjects();
    Term data = mem.allocate(t.bv(8, bits), 8, t.boolean(true));
    Term inside = t.ule(t.sub(t.bv(1234, bits), mem.address(data)), t.bv(8, bits));
    auto after = mem.invalidCode(external);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(after.data, inside)))}) ==
           camada::CheckResult::UNSAT);
    mem.rollbackObjects(before);
    Term next = mem.allocate(t.bv(8, bits), 8, t.boolean(true));
    Term nextInside = t.ule(t.sub(t.bv(1234, bits), mem.address(next)), t.bv(8, bits));
    auto rolled = mem.invalidCode(external);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(rolled.data, nextInside)))}) ==
           camada::CheckResult::UNSAT);
  }

  // Reused heaps retain modular containment and latest-object priority,
  // including when the earlier allocation was conditional or freed.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    mem.reuseFreed = true;
    auto state = mem.initial();
    Term exists = t.symbol("heap_exists", (*solver)->mkBoolSort());
    Term p = mem.allocate(t.bv(8, bits), 8, exists, true,
                          vereda::memory::Memory::Kind::Heap, &state);
    mem.free(state, t.ite(exists, p, mem.null()));
    Term q = mem.allocate(t.bv(4, bits), 4, t.boolean(true), true,
                          vereda::memory::Memory::Kind::Heap, &state);
    Term a = t.symbol("heap_address", (*solver)->mkBVSort(bits));
    Term dp = t.sub(a, mem.address(p)), dq = t.sub(a, mem.address(q));
    Term expected = t.ite(t.land(exists, t.ule(dp, t.bv(8, bits))),
                         mem.advance(p, dp), mem.ptr(mem.object(mem.null()), a));
    expected = t.ite(t.ule(dq, t.bv(4, bits)), mem.advance(q, dq), expected);
    Term recovered = mem.fromAddress(a);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(recovered, expected)))}) ==
           camada::CheckResult::UNSAT);
    assert(mem.address(recovered) == a);
  }

  // Deep pointer-choice chains must not overflow the stack in aligned, isNull,
  // or fromAddress.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto boolSort = (*solver)->mkBoolSort();
    Term p0 = mem.allocate(t.bv(512, 64), 8, t.boolean(true));
    Term symAddr = t.symbol("sym_addr", (*solver)->mkBVSort(64));
    Term leaf = mem.fromAddress(symAddr);
    Term c = t.symbol("deep_c", boolSort);
    Term alignedChain = p0;
    Term nullChain = leaf;
    Term addrChain = t.bv(0, 64);
    Term base0 = mem.address(p0);
    constexpr unsigned Depth = 200000;
    for (unsigned i = 0; i < Depth; ++i) {
      Term off = t.bv(((i % 63) + 1) * 8, 64);
      alignedChain = t.ite(c, mem.advance(p0, off), alignedChain);
      nullChain = t.ite(c, mem.advance(p0, off), nullChain);
      addrChain = t.ite(c, t.add(base0, off), addrChain);
    }
    // Every arm of alignedChain is 8-byte aligned, so aligned() folds to true.
    assert(t.isTrue(mem.aligned(alignedChain, 8)));

    // Under !c, nullChain selects leaf (fromAddress(symAddr)), which is null
    // iff symAddr == 0.
    Term nu = mem.equal(nullChain, mem.null());
    Term symZero = t.eq(symAddr, t.bv(0, 64));
    assert((*solver)->checkSatAssuming(
               {t.solverTerm(t.lnot(c)), t.solverTerm(t.lnot(t.eq(nu, symZero)))}) ==
           camada::CheckResult::UNSAT);

    // With context !c, side(c) == 0 at every level so fromAddress follows all
    // 200,000 levels down to address 0 (null) without hitting the 32-split cap.
    mem.setContext(t.lnot(c));
    assert(mem.fromAddress(addrChain) == mem.null());
  }

  // A load through a pointer advanced once per loop iteration drops the null
  // sides of a choice per iteration without overflowing the stack (#852).
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    vereda::memory::Memory mem(t, dl);
    auto boolSort = (*solver)->mkBoolSort();
    Term p0 = mem.allocate(t.bv(512, 64), 8, t.boolean(true));
    Term chain = p0;
    for (unsigned i = 0; i < 500000; ++i)
      chain = t.ite(t.symbol("c" + std::to_string(i), boolSort),
                    mem.advance(p0, t.bv(i % 512, 64)), chain);
    llvm::LLVMContext ctx;
    vereda::memory::State st = mem.initial();
    mem.load(st, chain, llvm::Type::getInt8Ty(ctx));
  }

  // One-past adjacency across committed sorted runs stays satisfiable, and
  // fromAddress recovers the starting observed object over one-past of a later
  // observed object (PNVI-ae-udi), invalidating the base map after free.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:32:32");
    vereda::memory::Memory mem(t, dl);
    auto st = mem.initial();
    std::vector<Term> objs;
    for (unsigned i = 0; i < 34; ++i) {
      mem.observing = true;
      objs.push_back(mem.allocate(t.bv(4, 32), 4, t.boolean(true), true,
                                  vereda::memory::Memory::Kind::Heap, &st));
    }
    Term first = objs.front(), last = objs.back();
    Term a = t.symbol("boundary_addr", (*solver)->mkBVSort(32));
    Term rec = mem.fromAddress(a);
    Term adj = t.land(t.eq(t.add(mem.address(last), t.bv(4, 32)), mem.address(first)),
                      t.eq(a, mem.address(first)));
    // This is an existential SAT check. Supply a concrete witness instead of
    // asking the solver to discover an arbitrary order of 34 free addresses.
    // The last pending object ends at the first committed object's base;
    // every other range is disjoint. A wrong one-past owner axiom must still
    // reject this layout, so the extra constraints strengthen the SAT check.
    Term layout = t.boolean(true);
    for (unsigned i = 0; i < objs.size(); ++i) {
      unsigned address = i + 1 == objs.size() ? 8188 : 8192 + 16 * i;
      layout = t.land(layout, t.eq(mem.address(objs[i]), t.bv(address, 32)));
    }
    // Construct generic recovery before asserting the witness, so it cannot
    // bypass the original lookup path using the extra layout facts.
    t.addConstraint(layout);
    // Adjacent layout with last+4 == first must stay SAT (freshOwners broke this).
    assert((*solver)->checkSatAssuming({t.solverTerm(adj)}) == camada::CheckResult::SAT);
  }
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl("e-p:32:32");
    vereda::memory::Memory mem(t, dl);
    mem.reuseFreed = true;
    auto st = mem.initial();
    mem.observing = true;
    Term first = mem.allocate(t.bv(4, 32), 4, t.boolean(true), true,
                              vereda::memory::Memory::Kind::Heap, &st);
    mem.observing = true;
    Term second = mem.allocate(t.bv(4, 32), 4, t.boolean(true), true,
                               vereda::memory::Memory::Kind::Heap, &st);
    Term a = t.symbol("pnvi_addr", (*solver)->mkBVSort(32));
    Term rec = mem.fromAddress(a);
    Term adj = t.land(t.eq(t.add(mem.address(second), t.bv(4, 32)), mem.address(first)),
                      t.eq(a, mem.address(first)));
    // At the shared boundary address, first (the starting object) must win.
    assert((*solver)->checkSatAssuming({t.solverTerm(adj),
                                        t.solverTerm(t.lnot(t.eq(rec, first)))}) ==
           camada::CheckResult::UNSAT);
    // After freeing first, the observed-base map drops it.
    mem.free(st, first);
    Term b = t.symbol("after_free_addr", (*solver)->mkBVSort(32));
    Term recAfter = mem.fromAddress(b);
    Term adjAfter = t.land(t.eq(t.add(mem.address(second), t.bv(4, 32)), mem.address(first)),
                           t.eq(b, mem.address(first)));
    assert((*solver)->checkSatAssuming({t.solverTerm(adjAfter),
                                        t.solverTerm(t.eq(recAfter, mem.advance(second, t.bv(4, 32))))}) ==
           camada::CheckResult::SAT);
  }
}
