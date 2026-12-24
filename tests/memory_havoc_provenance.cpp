// Opaque-call provenance keeps every guarded target with one compact selector.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <llvm/Support/MathExtras.h>
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;
using vereda::memory::Memory;

int main() {
  // Two owners share an opaque call's provenance. A later call can reach
  // the leaf either directly or through another object with outgoing edges.
  // Both the source guard and the destination guard must hold.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto object = [&] { return mem.allocate(t.bv(16, bits), 8, t.boolean(true), true); };
    Term a = object(), b = object(), link = object(), leaf = object();
    auto *byte = llvm::Type::getInt8Ty(ctx);
    mem.store(st, leaf, t.bv(37, 8), byte);
    mem.store(st, link, leaf, llvm::PointerType::get(ctx, 0));
    auto flag = [&](const char *name) { return t.symbol(name, (*solver)->mkBoolSort()); };
    Term left = flag("left"), right = flag("right");
    Term direct = flag("direct"), indirect = flag("indirect");
    mem.havocCall(st, {a, b}, {t.ite(direct, leaf, mem.null()),
                               t.ite(indirect, link, mem.null())}, false);
    mem.havocCall(st, {t.ite(left, a, mem.null()), t.ite(right, b, mem.null())}, {}, true);
    Term changed = t.lnot(t.eq(mem.load(st, leaf, byte), t.bv(37, 8)));
    for (unsigned i = 0; i < 16; ++i) {
      Term guard = t.boolean(true);
      unsigned mask = 1;
      for (Term f : {left, right, direct, indirect}) {
        guard = t.land(guard, (i & mask) ? f : t.lnot(f));
        mask <<= 1;
      }
      bool reached = (i & 3) && (i & 12);
      auto expected = reached ? camada::CheckResult::SAT : camada::CheckResult::UNSAT;
      assert((*solver)->checkSatAssuming({t.solverTerm(t.land(guard, changed))}) == expected);
    }
  }

  // Unrelated data stays unchanged when an opaque call gets only a null
  // pointer. Retain the guard on both known bytes and separate arrays.
  for (unsigned bits : {32u, 64u})
    for (bool own : {false, true})
      for (unsigned nodes : {15u, 16u, 17u, 128u, 1024u}) {
        auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
        assert(solver);
        Terms t(**solver);
        llvm::LLVMContext ctx;
        llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
        Memory mem(t, dl);
        auto st = mem.initial();
        Term root = mem.allocate(t.bv(64, bits), 8, t.boolean(true), false);
        if (own)
          mem.own(st, root);
        Term target = mem.allocate(t.bv(8, bits), 8, t.boolean(true), false);
        Term guard = t.boolean(true);
        for (unsigned i = 0; i < (nodes - 2) / 2; ++i) {
          Term condition = t.symbol("g" + std::to_string(i), (*solver)->mkBoolSort());
          guard = t.land(guard, i == 0 && nodes % 2 ? t.lnot(condition) : condition);
        }
        Term prov = t.ite(guard, mem.object(target), mem.object(mem.null()));
        assert(t.within(prov, nodes) && !t.within(prov, nodes - 1));
        auto *byte = llvm::Type::getInt8Ty(ctx);
        Term original = t.bv(37, 8);
        mem.store(st, target, original, byte);
        mem.store(st, root, mem.ptr(prov, t.bv(0, bits)), llvm::PointerType::get(ctx, 0));
        mem.havocCall(st, {root}, {}, true);
        Term changed = t.lnot(t.eq(mem.load(st, target, byte), original));
        auto possible = [&](Term cond) {
          return (*solver)->checkSatAssuming({t.solverTerm(t.land(cond, changed))});
        };
        assert(possible(guard) == camada::CheckResult::SAT);
        assert(possible(t.lnot(guard)) == camada::CheckResult::UNSAT);
      }

  // Fixed partial havoc preserves both boundaries in full-pointer, byte
  // and shifted arrays. Two writes at the same index remain independent.
  for (unsigned bits : {32u, 64u})
    for (unsigned width : {0u, 8u, 32u}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      auto st = mem.initial();
      Term a = mem.allocate(t.bv(4096, bits), 8, t.boolean(true));
      if (width)
        mem.own(st, a, width);
      unsigned w = width ? width : 8;
      auto *ty = llvm::IntegerType::get(ctx, w);
      Term start = mem.advance(a, t.bv(1024, bits));
      Term end = mem.advance(a, t.bv(2048, bits));
      mem.store(st, a, t.bv(17, w), ty);
      mem.store(st, end, t.bv(31, w), ty);
      mem.havoc(st, start, 1024);
      Term first = mem.load(st, start, ty);
      mem.havoc(st, start, 1024);
      Term second = mem.load(st, start, ty);
      Term changed = t.lnot(t.eq(first, second));
      assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) == camada::CheckResult::SAT);
      Term same = t.land(t.eq(mem.load(st, a, ty), t.bv(17, w)),
                         t.eq(mem.load(st, end, ty), t.bv(31, w)));
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(same))}) ==
             camada::CheckResult::UNSAT);
    }

  // A symbolic byte range preserves both its outside bytes and subsequent
  // stores. Independent writes may choose different values at the same index.
  for (unsigned bits : {32u, 64u})
    for (bool own : {false, true}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      auto st = mem.initial();
      auto *byte = llvm::Type::getInt8Ty(ctx);
      Term a = mem.allocate(t.bv(64, bits), 8, t.boolean(true));
      Term b = mem.allocate(t.bv(64, bits), 8, t.boolean(true));
      if (own) {
        mem.own(st, a, 8);
        mem.own(st, b, 8);
      }
      Term choose = t.symbol("which", (*solver)->mkBoolSort());
      Term len = t.symbol("len", (*solver)->mkBVSort(bits));
      Term at = t.symbol("offset", (*solver)->mkBVSort(bits));
      Term p = t.ite(choose, a, b);
      assert(t.isTrue(mem.readable(st, p, 64)));
      assert(t.isFalse(mem.readable(st, p, 65)));
      mem.set(st, a, t.bv(11, 8), 64);
      mem.set(st, b, t.bv(22, 8), 64);
      auto check = [&](Term cond, camada::CheckResult expected) {
        assert((*solver)->checkSatAssuming({t.solverTerm(cond)}) == expected);
      };
      mem.havoc(st, p, len, std::nullopt);
      Term first = mem.load(st, a, byte);
      mem.store(st, a, t.bv(33, 8), byte);
      Term read = mem.load(st, mem.advance(a, at), byte);
      Term outside = t.land(t.ult(at, t.bv(64, bits)), t.lor(t.lnot(choose), t.uge(at, len)));
      Term expected = t.ite(t.eq(at, t.bv(0, bits)), t.bv(33, 8), t.bv(11, 8));
      check(t.land(outside, t.lnot(t.eq(read, expected))), camada::CheckResult::UNSAT);
      mem.havoc(st, p, len, std::nullopt);
      Term second = mem.load(st, a, byte);
      check(t.land(t.eq(len, t.bv(1, bits)),
                   t.land(t.eq(first, t.bv(44, 8)), t.eq(second, t.bv(55, 8)))),
            camada::CheckResult::SAT);
    }

  // A root captured under one exit guard must be reconsidered under the
  // opposite guard. A duplicate root cannot hide a lost object on that exit.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term local = mem.allocate(t.bv(8, bits), 8, t.boolean(true));
    Term heap = mem.allocate(t.bv(8, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    mem.setRootType(local, ptr);
    mem.store(st, local, heap, ptr);
    Term live = t.symbol("live", (*solver)->mkBoolSort());
    Term maybe = t.ite(live, local, mem.null());
    Memory::LeakGraph graph;
    assert(mem.trackLeaks(graph, live, st, {}, {maybe, maybe}));
    assert(mem.trackLeaks(graph, t.lnot(live), st, {}, {maybe, maybe}));
    Term leak = mem.untracked(graph);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.land(live, leak))}) ==
           camada::CheckResult::UNSAT);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.land(t.lnot(live), leak))}) ==
           camada::CheckResult::SAT);
  }

  // Only current roots exclude inactive stack storage. A copy in an
  // active local must still see the original array after its owner ends.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto local = [&] {
      Term p = mem.allocate(t.bv(128, bits), 8, t.boolean(true));
      mem.own(st, p);
      return p;
    };
    Term a = local(), b = local();
    Term heap = mem.allocate(t.bv(8, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    mem.store(st, a, heap, llvm::PointerType::get(ctx, 0));
    mem.copy(st, b, a, t.bv(128, bits), std::nullopt);
    auto leaks = [&](llvm::ArrayRef<Term> roots) {
      Memory::LeakGraph graph;
      assert(mem.trackLeaks(graph, t.boolean(true), st, {}, roots));
      return (*solver)->checkSatAssuming({t.solverTerm(mem.untracked(graph))});
    };
    assert(leaks({}) == camada::CheckResult::SAT);
    assert(leaks({a}) == camada::CheckResult::UNSAT);
    assert(leaks({b}) == camada::CheckResult::UNSAT);
  }

  // Equal offsets in two objects are independent even if header havoc
  // shares an array. Check both full-pointer and projected partitions.
  for (unsigned bits : {32u, 64u})
    for (unsigned width : {0u, 8u, 32u}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl, true);
      auto st = mem.initial();
      auto *word = llvm::Type::getInt32Ty(ctx);
      Term a = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true);
      Term b = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true);
      if (width) {
        mem.own(st, a, width);
        mem.own(st, b, width);
      }
      mem.store(st, a, t.bv(99, 32), word);
      mem.store(st, b, t.bv(99, 32), word);
      mem.havocHeader(st, {a, b}, false, 0, false);
      Term x = mem.load(st, a, word), y = mem.load(st, b, word);
      Term choose = t.symbol("choose.object", (*solver)->mkBoolSort());
      auto check = [&](Term condition, camada::CheckResult result) {
        assert((*solver)->checkSatAssuming({t.solverTerm(condition)}) == result);
      };
      check(t.land(t.eq(x, t.bv(11, 32)), t.eq(y, t.bv(22, 32))), camada::CheckResult::SAT);
      Term value = t.bv(33, 32);
      mem.store(st, t.ite(choose, a, b), value, word);
      check(t.lnot(t.eq(mem.load(st, a, word), t.ite(choose, value, x))),
            camada::CheckResult::UNSAT);
      check(t.lnot(t.eq(mem.load(st, b, word), t.ite(choose, y, value))),
            camada::CheckResult::UNSAT);
      mem.havocHeader(st, {a, b}, false, 0, false);
      check(t.land(t.eq(mem.load(st, a, word), t.bv(44, 32)),
                   t.eq(mem.load(st, b, word), t.bv(55, 32))), camada::CheckResult::SAT);
    }

  // A deep choice of destinations must lose no arm. The union must
  // still preserve a separate object absent from every choice.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *byte = llvm::Type::getInt8Ty(ctx);
    auto cell = [&] {
      Term p = mem.allocate(t.bv(1, bits), 1, t.boolean(true), false);
      mem.store(st, p, t.bv(0, 8), byte);
      return p;
    };
    Term untouched = cell(), root;
    std::vector<Term> targets;
    for (unsigned i = 0; i < 300; ++i) {
      Term p = cell();
      targets.push_back(p);
      root = root ? t.ite(t.symbol("choice" + std::to_string(i), (*solver)->mkBoolSort()),
                          p, root) : p;
    }
    mem.havocHeader(st, {root}, false, 0, false);
    Term changed = t.boolean(true);
    for (Term p : targets)
      changed = t.land(changed, t.eq(mem.load(st, p, byte), t.bv(1, 8)));
    assert((*solver)->checkSatAssuming({t.solverTerm(changed)}) == camada::CheckResult::SAT);
    Term same = t.eq(mem.load(st, untouched, byte), t.bv(0, 8));
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(same))}) == camada::CheckResult::UNSAT);
  }

  // Whole-slot stores choose independently. Every target of a later
  // indirect store can change, including an address absent at entry.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto *word = llvm::Type::getInt32Ty(ctx);
    auto block = [&] {
      return mem.allocate(t.bv(32, bits), 8, t.boolean(true), true, Memory::Kind::Static);
    };
    auto possible = [&](Term condition) {
      return (*solver)->checkSatAssuming({t.solverTerm(condition)});
    };
    Term p = block(), q = mem.advance(p, t.bv(bits / 8, bits));
    Term a = block(), b = block(), other = block();
    mem.store(st, p, a, ptr);
    mem.store(st, q, a, ptr);
    mem.store(st, a, t.bv(0, 32), word);
    mem.store(st, b, t.bv(0, 32), word);
    mem.store(st, other, t.bv(0, 32), word);
    // A later byte can lose provenance without changing the address.
    assert(mem.stablePointerSource(st, p, a));
    auto mixed = st;
    auto bytes = mem.eventBytes(mixed, p, bits / 8);
    bytes.back().prov = mem.object(b);
    mem.eventBytes(mixed, p, bytes);
    assert(!mem.stablePointerSource(mixed, p, mem.load(mixed, p, ptr)));
    llvm::SmallVector<unsigned, 2> indices;
    assert(mem.possibleStores(p, {{p, b}, {q, a}, {p, {}}}, indices));
    assert(indices.size() == 2 && indices[0] == 0 && indices[1] == 2);
    assert(!mem.possibleStores(p, {{mem.advance(p, t.bv(1, bits)), a}}, indices));
    auto entry = st;
    mem.havocHeader(st, {a}, false, 0, false, {p}, {}, {{p, b}, {q, b}});
    Term x = mem.load(st, p, ptr), y = mem.load(st, q, ptr);
    for (Term u : {a, b})
      for (Term v : {a, b})
        assert(possible(t.land(t.eq(x, u), t.eq(y, v))) == camada::CheckResult::SAT);
    auto changes = [&](auto &state, Term object) {
      return possible(t.eq(mem.load(state, object, word), t.bv(9, 32)));
    };
    assert(changes(st, a) == camada::CheckResult::SAT);
    assert(changes(st, b) == camada::CheckResult::SAT);
    assert(changes(st, other) == camada::CheckResult::UNSAT);
    // Following a callback argument through a slot does not write
    // its intermediate pointee. An alias with a writer invalidates
    // the closure and requires full havoc, including unrelated data.
    auto chain = entry;
    assert(mem.havocHeader(chain, {a}, false, 0, false, {}, {}, {{p, b}}, {p}));
    assert(changes(chain, b) == camada::CheckResult::UNSAT);
    auto alias = entry;
    assert(!mem.havocHeader(alias, {p}, false, 0, false, {}, {}, {}, {p}));
    assert(changes(alias, other) == camada::CheckResult::SAT);
    // A one-byte overlap, an indirect write to a slot or a new target
    // aliasing a slot must all invalidate the precise union.
    auto fallback = [&](Term root, Term slot, Term value) {
      auto state = entry;
      mem.havocHeader(state, {root}, false, 0, false, {p}, {}, {{slot, value}});
      assert(changes(state, other) == camada::CheckResult::SAT);
    };
    fallback(a, mem.advance(p, t.bv(bits / 8 - 1, bits)), b);
    fallback(p, p, b);
    fallback(a, p, p);
    // Integer bytes that happen to decode to a today cannot certify
    // that the indirect target stays put after later allocations.
    auto mark = mem.markObjects();
    auto raw = entry;
    mem.store(raw, p, mem.address(a), llvm::Type::getIntNTy(ctx, bits));
    assert(!mem.stablePointerSource(raw, p, mem.load(raw, p, ptr)));
    mem.havocHeader(raw, {}, true, 1, true, {p}, {}, {{p, b}});
    assert(changes(raw, other) == camada::CheckResult::SAT);
    mem.rollbackObjects(mark);
    // A fresh allocation source can still name either old generation,
    // the original target, or null. Neither tag identifies one instance.
    auto allocated = entry;
    mem.havocHeader(allocated, {a}, false, 2, false, {p}, {}, {{p, {}}, {q, {}}});
    Term left = mem.load(allocated, p, ptr), right = mem.load(allocated, q, ptr);
    assert(possible(t.land(t.eq(left, a), t.eq(right, mem.null()))) == camada::CheckResult::SAT);
    assert(possible(t.land(mem.historical(left), t.land(mem.historical(right),
                    t.lnot(t.eq(mem.object(left), mem.object(right)))))) == camada::CheckResult::SAT);
  }

  // The counter can change independently of the adjacent pointer. A
  // partially overlapping write must instead widen the destination set.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto *word = llvm::Type::getInt32Ty(ctx);
    auto heap = [&] {
      return mem.allocate(t.bv(24, bits), 8, t.boolean(true), true, Memory::Kind::Heap, &st);
    };
    Term root = heap(), a = heap(), b = heap();
    Term c = t.symbol("nonnull", (*solver)->mkBoolSort());
    Term nullable = t.ite(c, root, mem.null());
    assert(!mem.heapRange(nullable, 4, 4));
    mem.setContext(c);
    Term field = mem.heapRange(nullable, 4, 4);
    assert(field && !mem.heapRange(root, 21, 4));
    Term slot = mem.heapRange(root, 8, bits / 8);
    mem.store(st, slot, a, ptr);
    mem.store(st, field, t.bv(0, 32), word);
    mem.store(st, b, t.bv(42, 32), word);
    auto overlap = st;
    auto possible = [&](Term condition) {
      return (*solver)->checkSatAssuming({t.solverTerm(condition)});
    };
    auto lastByte = st;
    auto after = st;
    Term end = mem.heapRange(root, 8 + bits / 8, 1);
    Term tail = mem.heapRange(root, 7 + bits / 8, 1);
    assert(mem.havocHeader(after, {a}, false, 0, false, {slot}, {{end, 1}}));
    assert(!mem.havocHeader(lastByte, {a}, false, 0, false, {slot}, {{tail, 1}}));
    assert(mem.havocHeader(st, {a}, false, 0, false, {slot}, {{field, 4}}));
    assert(possible(t.eq(mem.load(st, field, word), t.bv(7, 32))) == camada::CheckResult::SAT);
    assert(possible(t.lnot(mem.equal(mem.load(st, slot, ptr), a))) == camada::CheckResult::UNSAT);
    Term cross = mem.heapRange(root, 7, 2);
    mem.havocHeader(overlap, {a}, false, 0, false, {slot}, {{cross, 2}});
    assert(possible(t.eq(mem.load(overlap, b, word), t.bv(7, 32))) == camada::CheckResult::SAT);
  }

  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl, true);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto *word = llvm::Type::getInt32Ty(ctx);
    auto alloc = [&] {
      return mem.allocate(t.bv(32, bits), 8, t.boolean(true), false);
    };
    Term root = alloc(), a = alloc(), b = alloc();
    Term second = mem.advance(root, t.bv(16, bits));
    Term scalar = mem.advance(root, t.bv(8, bits));
    mem.ownFields(st, root, 16, {{0, bits / 8, true}, {8, 4, false}});
    mem.store(st, scalar, t.bv(0, 32), word);
    mem.store(st, root, a, ptr);
    mem.store(st, second, a, ptr);
    mem.store(st, a, t.bv(42, 32), word);
    mem.markInitialised(st, root);
    auto mark = mem.markObjects();
    auto before = st;
    mem.havocHeader(st, {root}, false, 0, false);
    auto possible = [&](Term condition) {
      assert((*solver)->checkSatAssuming({t.solverTerm(condition)}) == camada::CheckResult::SAT);
    };
    assert(t.isTrue(t.eq(mem.load(st, a, word), t.bv(42, 32))));
    // The owner controls all field partitions. Two slots may contain
    // different private IDs and an initially defined byte can be reset.
    Term x = mem.load(st, root, ptr), y = mem.load(st, second, ptr);
    possible(t.land(t.eq(x, a), t.eq(y, b)));
    possible(t.land(t.eq(x, b), t.eq(y, mem.null())));
    possible(t.eq(mem.load(st, scalar, word), t.bv(99, 32)));
    possible(t.lnot(mem.isInitialised(st, root, 1)));
    possible(mem.isInitialised(st, root, 1));
    // Initialization uses original object offsets even when data goes
    // through a width-specific field partition. A copy can reset it.
    possible(t.land(mem.isInitialised(st, root, 1),
                    t.lnot(mem.isInitialised(st, scalar, 4))));
    mem.markUninitialised(st, b);
    mem.copy(st, scalar, b, 4);
    assert(t.isFalse(mem.isInitialised(st, scalar, 4)));
    mem.havocHeader(st, {root}, false, 0, false);
    possible(t.lnot(mem.isInitialised(st, scalar, 4)));
    // A store to its own source slot invalidates the complete speculative
    // union. Even unexposed bytes outside the observed target can change.
    st = before;
    mem.havocHeader(st, {root}, false, 0, false, {root});
    possible(t.eq(mem.load(st, a, word), t.bv(43, 32)));
    // Keep every historical site, including a lost allocation independent
    // of any observed release. Earlier integer bits may also name a site.
    mem.havocHeader(st, {}, false, 2, true);
    Term p = mem.headerPointer(), q = mem.headerPointer();
    // A header pointer can retain a historical target even though its
    // tag also includes the integer case handled by address decoding.
    auto all = mem.loopCallObjects(st, {p});
    assert(llvm::any_of(all, [&](Term obj) { return t.isTrue(mem.historical(obj)); }));
    assert(llvm::is_contained(all, root));
    possible(t.land(mem.historical(p), t.land(mem.historical(q),
                    t.lnot(t.eq(mem.object(p), mem.object(q))))));
    possible(mem.historical(mem.fromAddress(t.bv(16, bits))));
    assert(t.isFalse(mem.historical(mem.fromAddress(t.bv(0, bits)))));
    // A newer allocation takes priority even at its one-past address.
    Term fresh = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    Term end = mem.advance(fresh, t.bv(16, bits));
    assert(t.isTrue(t.eq(mem.fromAddress(mem.address(end)), end)));
    possible(t.land(mem.historicalLeak(), t.lnot(mem.historical(p))));
    mem.rollbackObjects(mark);
    assert(!mem.hasHistory() && t.isFalse(mem.historicalLeak()));

    // A conditional call may never have retained its argument. Neither
    // alphabet can turn a possible leak into a definite incoming edge,
    // including through a copy or a conditional slot alias.
    auto heap = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    auto arg = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true, Memory::Kind::Static);
    Term alias = t.symbol("choose.slot", (*solver)->mkBoolSort());
    auto entry = mem.initial();
    // Even a known pointer store cannot preserve initialized bytes when
    // a copy can also reset them. Require the conservative fallback.
    auto tracked = entry;
    mem.store(tracked, a, t.bv(42, 32), word);
    mem.havocHeader(tracked, {}, false, 0, false, {}, {}, {{arg, heap}});
    possible(t.lnot(mem.isInitialised(tracked, a, 4)));
    mem.store(entry, arg, t.ite(alias, heap, mem.null()), ptr);
    auto closure = mem.loopCallObjects(entry, {arg, mem.outside()});
    for (unsigned mode : {0u, 1u, 2u}) {
      auto header = entry;
      // The independent external-call representation is used directly
      // by ranking and refuses anonymous, possibly split destinations.
      if (mode != 2)
        mem.havocHeader(header, {}, true, 0, false);
      if (mode == 1)
        mem.havocLoopCall(header, closure);
      if (mode == 2)
        mem.havocCall(header, {arg, mem.outside()}, {}, true, true);
      auto targets = mem.loopCallObjects(header, {arg});
      assert(llvm::is_contained(targets, heap));
      possible(mem.untracked(header, {}, {}));
      auto copied = header;
      mem.copy(copied, arg, mem.outside(), bits / 8);
      possible(mem.untracked(mem.ite(alias, copied, header), {}, {}));
    }
  }

  // Header havoc must forget the arrival guard on an edge and retain all
  // target IDs for subsequent body calls, without reaching unrelated memory.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl("e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto *byte = llvm::Type::getInt8Ty(ctx);
    Term root = mem.allocate(t.bv(16, 64), 8, t.boolean(true), false);
    Term target = mem.allocate(t.bv(8, 64), 8, t.boolean(true), false);
    Term untouched = mem.allocate(t.bv(8, 64), 8, t.boolean(true), false);
    Term where = t.symbol("arrival_edge", (*solver)->mkBoolSort());
    mem.store(st, root, t.ite(where, target, mem.null()), ptr);
    mem.store(st, untouched, t.bv(42, 8), byte);
    auto objects = mem.loopCallObjects(st, {root});
    assert(objects.size() == 2);
    mem.havocLoopCall(st, objects);
    assert(t.isTrue(t.eq(mem.load(st, untouched, byte), t.bv(42, 8))));
    Term loaded = mem.load(st, root, ptr);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(where)),
               t.solverTerm(t.eq(loaded, target))}) == camada::CheckResult::SAT);
    // Distinct slots must be able to carry distinct IDs simultaneously.
    Term second = mem.load(st, mem.advance(root, t.bv(8, 64)), ptr);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(loaded, target)),
               t.solverTerm(t.eq(second, root))}) == camada::CheckResult::SAT);
    // A symbolic scalar store and a join leave the header lambda below a
    // store/choice node. The target is private (allocate's exposed=false),
    // so the ordinary exposed-object fallback cannot recover it.
    Term index = t.symbol("scalar_index", (*solver)->mkBVSort(64));
    auto stored = st;
    mem.store(stored, mem.advance(root, index), t.bv(1, 32), llvm::Type::getInt32Ty(ctx));
    for (auto state : {stored, mem.ite(where, stored, st)}) {
      Term pointer = mem.load(state, root, ptr);
      mem.store(state, target, t.bv(7, 8), byte);
      assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(pointer, target))}) ==
             camada::CheckResult::SAT);
      mem.havocCall(state, {pointer}, {}, false);
      Term value = mem.load(state, target, byte);
      assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(pointer, target)),
                 t.solverTerm(t.lnot(t.eq(value, t.bv(7, 8))))}) == camada::CheckResult::SAT);
    }
    mem.havocCall(st, {root}, {}, true);
    auto next = mem.loopCallObjects(st, {root});
    assert(next.size() == 2);
    assert(t.isTrue(t.eq(mem.load(st, untouched, byte), t.bv(42, 8))));
  }

  // A conditional call may leave a stack slot untouched even when
  // no object address is available for the call to store.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    mem.trackGarbage = true;
    auto st = mem.initial();
    auto *pointer = llvm::PointerType::get(ctx, 0);
    Term slot = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true), false);
    for (bool assembly : {false, true}) {
      auto header = st;
      if (assembly)
        mem.havocLoopCall(header, {slot});
      else
        mem.havocCall(header, {slot}, {}, true, true);
      Term invalid = mem.garbage(mem.load(header, slot, pointer));
      assert((*solver)->checkSatAssuming({t.solverTerm(invalid)}) == camada::CheckResult::SAT);
    }
  }

  for (unsigned bits : {32u, 64u})
    for (unsigned count : {0u, 1u, 2u, 3u, 7u, 8u, 17u}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      auto st = mem.initial();
      Term variable = t.symbol("budget", (*solver)->mkBVSort(bits));
      for (Term eq : {t.eq(variable, t.bv(3, bits)),
                      t.eq(t.bv(3, bits), variable)}) {
        assert(!t.within(eq, 1));
        assert(t.within(eq, 1, Terms::Budget::ComparisonLeaves));
      }
      Term arithmetic = t.eq(t.mul(variable, variable), t.bv(9, bits));
      assert(!t.within(arithmetic, 1, Terms::Budget::ComparisonLeaves));
      auto *ptr = llvm::PointerType::get(ctx, 0);
      Term root = mem.allocate(t.bv((count + 1) * bits / 8, bits),
                               8, t.boolean(true), count != 0);
      std::vector<std::pair<Term, Term>> targets;
      if (count)
        targets.push_back({mem.object(root), t.boolean(true)});
      for (unsigned i = 1; i < count; ++i) {
        Term target = mem.allocate(t.bv(16, bits), 8, t.boolean(true), false);
        Term where = t.symbol("where" + std::to_string(i), (*solver)->mkBoolSort());
        mem.store(st, mem.advance(root, t.bv(i * bits / 8, bits)),
                  t.ite(where, target, mem.null()), ptr);
        targets.push_back({mem.object(target), where});
        mem.store(st, target, t.bv(16 + i, 8), llvm::Type::getInt8Ty(ctx));
      }
      Term unrelated = mem.allocate(t.bv(16, bits), 8, t.boolean(true), false);
      if (count >= 2) {
        auto header = st;
        mem.havocCall(header, {root}, {}, true, true);
        Term first = mem.load(header, root, ptr);
        Term second = mem.load(header, mem.advance(root, t.bv(bits / 8, bits)), ptr);
        // Distinct earlier calls can leave distinct pointers in one object.
        assert((*solver)->checkSatAssuming({
                   t.solverTerm(targets[1].second),
                   t.solverTerm(t.eq(mem.object(first), mem.object(root))),
                   t.solverTerm(t.eq(mem.object(second), targets[1].first))}) ==
               camada::CheckResult::SAT);
        assert((*solver)->checkSatAssuming({t.solverTerm(
                   t.eq(mem.object(first), mem.object(unrelated)))}) ==
               camada::CheckResult::UNSAT);
        // A later call can follow the independent byte provenance arrays.
        mem.havocCall(header, {root}, {}, true);
      }
      mem.havocCall(st, {root}, {}, true);
      uint64_t id = t.constant(mem.object(root))->getZExtValue();
      const auto *cell = st.separate.find({id, 0});
      assert(cell);
      Term prov = t.filledWith(cell->prov);
      assert(prov);
      unsigned objBits = mem.object(root).width();
      // Bytes a call without a body writes hold the environment's
      // provenance (-3) where they hold no pointer to a target.
      Term integer = t.bv(-3, objBits);
      auto unsat = [&](Term condition) {
        assert((*solver)->checkSatAssuming({t.solverTerm(condition)}) ==
               camada::CheckResult::UNSAT);
      };
      Term allowed = t.eq(prov, integer);
      for (const auto &[target, where] : targets) {
        allowed = t.lor(allowed, t.land(where, t.eq(prov, target)));
        assert((*solver)->checkSatAssuming(
                   {t.solverTerm(where), t.solverTerm(t.eq(prov, target))}) ==
               camada::CheckResult::SAT);
      }
      unsat(t.lnot(allowed));
      unsat(t.eq(prov, mem.object(unrelated)));
      if (count == 3) {
        // Comparison literals preserve the old Boolean-choice reach budget.
        Term legacy = integer;
        unsigned n = 0;
        for (const auto &[target, where] : targets) {
          Term pick = t.symbol("legacy" + std::to_string(n++),
                               (*solver)->mkBoolSort());
          legacy = t.ite(t.land(where, pick), target, legacy);
        }
        assert(t.within(legacy, Memory::MaxReachCondition));
        assert(!t.within(prov, Memory::MaxReachCondition));
        for (unsigned cap = 0; cap < 32; ++cap)
          assert(t.within(legacy, cap) ==
                 t.within(prov, cap, Terms::Budget::ComparisonLeaves));
        auto again = st;
        mem.havocCall(again, {root}, {}, true);
        for (unsigned i = 1; i < targets.size(); ++i) {
          auto [target, where] = targets[i];
          Term p = mem.ptr(target, t.bv(0, bits));
          Term value = mem.load(again, p, llvm::Type::getInt8Ty(ctx));
          unsat(t.land(t.lnot(where), t.lnot(t.eq(value, t.bv(16 + i, 8)))));
        }
      }
      if (!count) {
        assert(prov == integer);
        continue;
      }
      unsigned width = std::max(1u, llvm::Log2_64_Ceil(count + 1));
      Term selector, tail = prov, cond, yes, no;
      unsigned arms = 0;
      while (t.choice(tail, cond, yes, no)) {
        ++arms;
        assert(t.constant(yes));
        t.equalities(cond, true, [&](Term x, Term y) {
          if (!x.isBV() || x.width() != width || !t.constant(y))
            return;
          assert(!selector || selector == x);
          selector = x;
        });
        // Every selector arm is exclusive, even when reach guards overlap.
        unsat(t.land(cond, t.lnot(t.eq(prov, yes))));
        tail = no;
      }
      assert(arms == count && selector && selector.width() == width);
      assert(tail == integer);
      unsat(t.land(t.eq(selector, t.bv(0, width)), t.lnot(t.eq(prov, integer))));
      unsat(t.land(t.ugt(selector, t.bv(count, width)), t.lnot(t.eq(prov, integer))));
    }

  // An object passed to an opaque call only under guard G remains guarded
  // through later joins and consecutive opaque calls, including multi-hop
  // cycles, and stays unreachable when G cannot hold (#2245).
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto *byte = llvm::Type::getInt8Ty(ctx);
    Term outer = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true);
    Term inner = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true);
    mem.store(st, outer, inner, ptr);
    mem.store(st, inner, t.bv(77, 8), byte);
    Term x = t.symbol("x", (*solver)->mkBVSort(bits));
    Term infeasible = t.eq(t.mul(x, x), t.bv(2, bits));
    Term feasible = t.eq(t.mul(x, x), t.bv(4, bits));
    auto checkEscape = [&](Term guard, camada::CheckResult expected) {
      auto branch = st;
      mem.havocCall(branch, {outer, mem.outside()}, {}, true);
      auto joined = mem.ite(guard, branch, st);
      mem.havocCall(joined, {mem.outside()}, {}, true);
      mem.havocCall(joined, {mem.outside()}, {}, true);
      Term val = mem.load(joined, inner, byte);
      assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(val, t.bv(77, 8))))}) ==
             expected);
    };
    checkEscape(infeasible, camada::CheckResult::UNSAT);
    checkEscape(feasible, camada::CheckResult::SAT);
  }
  // Absolute non-null addresses belong to object zero and remain reachable
  // through pointers stored there across consecutive opaque calls.
  for (unsigned bits : {32u, 64u})
  for (bool independent : {false, true}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *byte = llvm::Type::getInt8Ty(ctx);
    auto absolute = mem.ptr(t.bv(0, 32), t.bv(4096, bits));
    auto root = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true);
    mem.store(st, absolute, root, llvm::PointerType::get(ctx, 0));
    mem.havocCall(st, {absolute}, {}, true, independent);
    mem.store(st, root, t.bv(77, 8), byte);
    mem.havocCall(st, {mem.outside()}, {}, true, independent);
    auto value = mem.load(st, root, byte);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(value, t.bv(77, 8))))}) ==
           camada::CheckResult::SAT);
  }

  // Stack identities stay fresh across physical reuse, including overlap at
  // different offsets and sizes. Live ancestors still exclude the extent.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    mem.reuseStack = true;
    auto st = mem.initial();
    auto local = [&](unsigned size) {
      return mem.allocate(t.bv(size, bits), 8, t.boolean(true), true,
                          Memory::Kind::Stack, &st);
    };
    auto check = [&](Term condition, camada::CheckResult result) {
      assert((*solver)->checkSatAssuming({t.solverTerm(condition)}) == result);
    };
    Term ancestor = local(64), old = local(64);
    Term ancestorBase = mem.address(ancestor), oldBase = mem.address(old);
    check(t.eq(ancestorBase, oldBase), camada::CheckResult::UNSAT);
    mem.setLive(st, old, false);
    Term fresh = mem.allocate(t.bv(16, bits), 8, t.boolean(true), false,
                              Memory::Kind::Stack, &st);
    Term base = mem.address(fresh);
    check(t.eq(base, oldBase), camada::CheckResult::SAT);
    check(t.eq(base, t.add(oldBase, t.bv(8, bits))), camada::CheckResult::SAT);
    check(t.eq(base, ancestorBase), camada::CheckResult::UNSAT);
    assert(t.isFalse(t.eq(mem.object(old), mem.object(fresh))));
    std::vector<uint64_t> expired;
    assert(t.isTrue(mem.expired(st, old, expired)));
    assert(t.isFalse(mem.expired(st, fresh, expired)));
    // Reconstructing saved integer bits selects the newest existing object,
    // whereas an old provenance-bearing pointer remains expired.
    Term decoded = mem.fromAddress(oldBase);
    check(t.land(t.eq(base, oldBase),
                 t.lnot(t.eq(mem.object(decoded), mem.object(fresh)))),
          camada::CheckResult::UNSAT);
    // Earlier callee activations are dead at the header. They share the
    // same summary/provenance machinery, not the heap's live-bit abstraction.
    mem.havocHeader(st, {}, false, 0, false, {}, {}, {}, {}, 1);
    Term any = mem.headerPointer();
    Term historical = mem.historical(any);
    check(historical, camada::CheckResult::SAT);
    check(t.land(historical, t.lnot(mem.expired(st, any, expired))),
          camada::CheckResult::UNSAT);
  }

  // Abstract free candidates can include automatic storage when invalid-free
  // checks are off. This does not expire its C lifetime for physical reuse.
  // Actual return/lifetime events must still enable that reuse.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    Term local = mem.allocate(t.bv(16, bits), 8, t.boolean(true), true,
                              Memory::Kind::Stack, &st);
    mem.free(st, local);
    mem.address(local);
    assert(!mem.stackMayHaveExpired());
    std::vector<uint64_t> locals;
    assert(t.isTrue(mem.expired(st, local, locals)));
    mem.setLive(st, local, true);
    mem.setLive(st, local, false);
    assert(mem.stackMayHaveExpired());
  }

  // Address observations can arrive after either object's lifetime changes,
  // and in the opposite order from their allocations. Layout must use the
  // newer allocation's snapshot, not the state at observation time.
  for (unsigned bits : {32u, 64u}) {
    for (unsigned scenario : {0u, 1u, 2u, 3u}) {
      bool newestFirst = scenario & 1;
      bool freshReplacement = scenario & 2;
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      t.delayLayout();
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      mem.reuseStack = true;
      auto st = mem.initial();
      auto local = [&](bool freshStack = false) {
        return mem.allocate(t.bv(16, bits), 8, t.boolean(true), false,
                            Memory::Kind::Stack, &st, {}, freshStack);
      };
      Term ancestor = local(), expired = local();
      mem.setLive(st, expired, false);
      Term fresh = local(freshReplacement);
      mem.setLive(st, ancestor, false);
      // No query has observed any physical address yet.
      assert(t.delayingLayout());
      Term freshBase, expiredBase;
      if (newestFirst) {
        freshBase = mem.address(fresh);
        expiredBase = mem.address(expired);
      } else {
        expiredBase = mem.address(expired);
        freshBase = mem.address(fresh);
      }
      assert((*solver)->checkSatAssuming({t.queryTerm(t.eq(freshBase, expiredBase))}) ==
             camada::CheckResult::SAT);
      // It is dead now but was live when fresh was created.
      Term ancestorBase = mem.address(ancestor);
      assert((*solver)->checkSatAssuming({t.queryTerm(t.eq(freshBase, ancestorBase))}) ==
             camada::CheckResult::UNSAT);
    }
  }

  // Six collisions among four bases can prompt an ordered retry.
  // Reversed bases are still valid. An impossible separation under
  // the original assumptions must stay impossible after every retry.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    Term bases[4];
    for (unsigned i = 0; i < 4; ++i) {
      bases[i] = t.symbol("stack.base." + std::to_string(i), (*solver)->mkBVSort(bits));
      for (unsigned j = 0; j < i; ++j)
        assert(t.deferSeparation(t.boolean(true), bases[i], bases[i], bases[j], bases[j]));
    }
    // Before refinement every base can be zero. Once separated, the
    // non-strict comparison requires the reverse of the suggested order.
    Term reverse = t.uge(bases[0], bases[1]);
    Term equal = t.eq(bases[2], bases[3]);
    assert((*solver)->checkSatAssuming({t.queryTerm(reverse)}) == camada::CheckResult::SAT);
    assert((*solver)->checkSatAssuming({t.queryTerm(equal)}) == camada::CheckResult::UNSAT);
    assert((*solver)->check() == camada::CheckResult::SAT);
  }

  // Every SAT query, including a later one with different assumptions, needs
  // a valid layout. Prefix separations refined inside a suffix must survive
  // rollback as pending obligations; suffix-only ones must disappear.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    mem.reuseStack = true;
    auto st = mem.initial();
    Term exists = t.symbol("conditional.stack", (*solver)->mkBoolSort());
    auto local = [&] {
      return mem.allocate(t.bv(16, bits), 8, exists, true, Memory::Kind::Stack, &st);
    };
    Term a = mem.address(local()), b = mem.address(local());
    assert(!t.separations().empty());
    assert((*solver)->checkSatAssuming({t.queryTerm(t.lnot(exists))}) ==
           camada::CheckResult::SAT);
    t.renew();
    auto mark = t.markConstraints();
    Term same = t.eq(a, b);
    auto collision = [&] {
      return (*solver)->checkSatAssuming({t.queryTerm(exists), t.queryTerm(same)});
    };
    assert(collision() == camada::CheckResult::UNSAT);
    assert(t.separations().front().asserted);
    assert(!t.dumpExact(same, /*inductionStep=*/true).empty());
    assert(t.separations().front().asserted);
    t.rollbackConstraints(mark);
    assert(!t.separations().front().asserted);
    assert(!t.dumpExact(same, /*inductionStep=*/false).empty());
    assert(!t.separationsEager() && !t.separations().front().asserted);
    (*solver)->push();
    assert(collision() == camada::CheckResult::UNSAT);
    (*solver)->pop();
    assert(!t.separations().front().asserted);
    assert(collision() == camada::CheckResult::UNSAT);
    // Plain check(), eager dump materialization, and rollback must agree.
    for (bool eager : {false, true}) {
      auto suffix = t.markConstraints();
      assert(t.deferSeparation(t.boolean(true), t.bv(4096, bits), t.bv(4112, bits),
                              t.bv(4096, bits), t.bv(4112, bits)));
      if (eager) t.flushSeparations();
      assert((*solver)->check() == camada::CheckResult::UNSAT);
      t.rollbackConstraints(suffix);
      assert((*solver)->checkSatAssuming({t.queryTerm(t.lnot(exists))}) ==
             camada::CheckResult::SAT);
    }
  }

  // Multiple builders sharing a backend are all validated. Destruction of a
  // temporary builder must unregister it without losing the surviving one.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms first(**solver);
    llvm::DataLayout dl("e-p:64:64");
    Memory m(first, dl);
    m.reuseStack = true;
    auto st = m.initial();
    Term c1 = first.symbol("first.exists", (*solver)->mkBoolSort()), c2;
    Term a = m.allocate(first.bv(16, 64), 8, c1, true, Memory::Kind::Stack, &st);
    Term b = m.allocate(first.bv(16, 64), 8, c1, true, Memory::Kind::Stack, &st);
    Term same = first.eq(m.address(a), m.address(b));
    {
      Terms second(**solver);
      Memory n(second, dl);
      n.reuseStack = true;
      auto state = n.initial();
      c2 = second.symbol("second.exists", (*solver)->mkBoolSort());
      Term x = n.allocate(second.bv(16, 64), 8, c2, true, Memory::Kind::Stack, &state);
      Term y = n.allocate(second.bv(16, 64), 8, c2, true, Memory::Kind::Stack, &state);
      assert((*solver)->checkSatAssuming({first.queryTerm(first.lnot(c1)),
          second.queryTerm(c2), second.queryTerm(second.eq(n.address(x), n.address(y)))}) ==
             camada::CheckResult::UNSAT);
    }
    assert((*solver)->checkSatAssuming({first.queryTerm(c1), first.queryTerm(first.lnot(c2)),
                                       first.queryTerm(same)}) == camada::CheckResult::UNSAT);
  }

  // A backend without model validation retains the eager memory contract.
  {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms::setLayoutValidator(**solver, {});
    Terms t(**solver);
    llvm::DataLayout dl("e-p:64:64");
    Memory mem(t, dl);
    mem.reuseStack = true;
    auto st = mem.initial();
    Term a = mem.allocate(t.bv(16, 64), 8, t.boolean(true), true, Memory::Kind::Stack, &st);
    Term b = mem.allocate(t.bv(16, 64), 8, t.boolean(true), true, Memory::Kind::Stack, &st);
    assert((*solver)->checkSatAssuming({t.queryTerm(t.eq(mem.address(a), mem.address(b)))}) ==
           camada::CheckResult::UNSAT);
    assert(t.separations().empty());
  }

  // Private variable-sized call storage can reuse addresses without exposing
  // otherwise inaccessible objects to arbitrary external integer pointers.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    mem.reuseStack = true;
    auto st = mem.initial();
    Term size = t.symbol("private.size", (*solver)->mkBVSort(bits));
    t.addConstraint(t.eq(size, t.bv(16, bits)));
    Term old = mem.allocate(size, 8, t.boolean(true), false, Memory::Kind::Stack, &st);
    Term oldBase = mem.address(old);
    mem.setLive(st, old, false);
    Term fresh = mem.allocate(size, 8, t.boolean(true), false, Memory::Kind::Stack, &st);
    Term freshBase = mem.address(fresh);
    assert(!mem.exposeReusedStack);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(oldBase, freshBase))}) ==
           camada::CheckResult::SAT);
    Term raw = t.symbol("external.address", (*solver)->mkBVSort(bits));
    Term decoded = mem.fromAddress(raw);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.land(t.eq(raw, freshBase),
        t.lnot(t.eq(mem.object(decoded), t.bv(0, mem.object(decoded).width())))))}) ==
           camada::CheckResult::UNSAT);
  }

  // Opaque/symbolic provenance stored in many objects reaches all exposed
  // objects through ExposedSuperNode in both havocCall and loopCallObjects,
  // while leaving unexposed objects untouched (#2286).
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *byte = llvm::Type::getInt8Ty(ctx);
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term unexposed = mem.allocate(t.bv(8, bits), 8, t.boolean(true), false);
    mem.store(st, unexposed, t.bv(42, 8), byte);
    std::vector<Term> exposedObjs, holders;
    for (unsigned i = 0; i < 64; ++i) {
      Term ex = mem.allocate(t.bv(8, bits), 8, t.boolean(true), true);
      mem.store(st, ex, t.bv(77, 8), byte);
      exposedObjs.push_back(ex);
      Term h = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true), false);
      Term symObj = t.symbol("sym.prov." + std::to_string(i), (*solver)->mkBVSort(32));
      Term symPtr = mem.ptr(symObj, t.bv(0, bits));
      mem.store(st, h, symPtr, ptr);
      holders.push_back(h);
    }
    // loopCallObjects must expand ExposedSuperNode into every exposed object.
    auto loopObjs = mem.loopCallObjects(st, {holders[0]});
    assert(loopObjs.size() >= exposedObjs.size());
    for (Term ex : exposedObjs) {
      bool found = false;
      for (Term o : loopObjs)
        if (o == ex)
          found = true;
      assert(found);
    }
    for (Term o : loopObjs)
      assert(o != unexposed);

    // havocCall must reach exposed objects via ExposedSuperNode and preserve unexposed.
    mem.havocCall(st, {holders[0]}, {}, true);
    Term exVal = mem.load(st, exposedObjs.back(), byte);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(exVal, t.bv(77, 8))))}) ==
           camada::CheckResult::SAT);
    Term privVal = mem.load(st, unexposed, byte);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(privVal, t.bv(42, 8))))}) ==
           camada::CheckResult::UNSAT);
  }

  // Rewriting a compact header tag via ite(c, tag, IntProvenance) must still
  // discover unexposed objects, and distinct havocHeader counts must not widen
  // an earlier header super-node to objects allocated after it (#2345).
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *byte = llvm::Type::getInt8Ty(ctx);
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term priv = mem.allocate(t.bv(8, bits), 8, t.boolean(true), false);
    Term first = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true), false);
    Term cond = t.symbol("rewritten.cond", (*solver)->mkBoolSort());
    Term intProv = t.bv(UINT32_MAX, 32);

    // headerPointer tag merged with IntProvenance still retains priv.
    Term hp = mem.headerPointer();
    Term mergedTag = t.ite(cond, mem.object(hp), intProv);
    auto hpReach = mem.loopCallObjects(st, {mem.ptr(mergedTag, t.bv(0, bits))});
    assert(llvm::is_contained(hpReach, priv));

    // havocHeader selector provenance merged with IntProvenance still retains priv.
    mem.havocHeader(st, {first}, false, 0, false);
    Term loaded = mem.load(st, first, ptr);
    Term mergedLoaded = t.ite(cond, mem.object(loaded), intProv);
    auto loadReach = mem.loopCallObjects(st, {mem.ptr(mergedLoaded, t.bv(0, bits))});
    assert(llvm::is_contained(loadReach, priv));

    // A later allocation + second havocHeader must not widen first's super-node.
    Term later = mem.allocate(t.bv(8, bits), 8, t.boolean(true), false);
    Term second = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true), false);
    mem.store(st, later, t.bv(99, 8), byte);
    mem.havocHeader(st, {second}, false, 0, false);
    auto firstReach = mem.loopCallObjects(st, {first});
    assert(llvm::is_contained(firstReach, priv));
    assert(!llvm::is_contained(firstReach, later));
    auto both = mem.loopCallObjects(st, {first, second});
    assert(llvm::is_contained(both, later));
    assert(llvm::is_contained(both, priv));
    auto secondReach = mem.loopCallObjects(st, {second});
    assert(llvm::is_contained(secondReach, later));
  }
}
