// Pointer loads use only choices settled by their own path, within a fixed budget.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/DerivedTypes.h>
#include <cassert>
#include <cstdio>

using vereda::encode::Term;
using vereda::encode::Terms;
using vereda::memory::Memory;

int main() {
  // Loading through a join of known slots must retain the pointer values,
  // including different objects and offsets, before joining address bytes.
  for (unsigned bits : {32u, 64u})
    for (unsigned count : {3u, 16u, 64u}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      auto st = mem.initial();
      auto *ptr = llvm::PointerType::get(ctx, 0);
      Term slots, expected;
      for (unsigned i = 0; i < count; ++i) {
        Term slot = mem.allocate(t.bv(bits / 8, bits), bits / 8, t.boolean(true));
        Term value = mem.allocate(t.bv(i + 2, bits), 1, t.boolean(true));
        value = mem.advance(value, t.bv(i, bits));
        if (i == 0)
          value = mem.null();
        mem.store(st, slot, value, ptr);
        if (i == 0) {
          slots = slot;
          expected = value;
        } else {
          Term g = t.symbol("slot" + std::to_string(i), (*solver)->mkBoolSort());
          slots = t.ite(g, slot, slots);
          expected = t.ite(g, value, expected);
        }
      }
      Term loaded = mem.load(st, slots, ptr);
      assert(loaded == expected);
      // Representation changes in one arm must preserve later reads too.
      assert(mem.load(st, slots, ptr) == expected);
    }
  // Distributing a slot load must respect the same entailed arm as
  // readByte. A later load under another path must use a fresh choice.
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term a = mem.allocate(t.bv(bits / 8, bits), bits / 8, t.boolean(true));
    Term b = mem.allocate(t.bv(bits / 8, bits), bits / 8, t.boolean(true));
    mem.store(st, a, a, ptr);
    mem.store(st, b, b, ptr);
    Term g = t.symbol("load_arm", (*solver)->mkBoolSort());
    Term h = t.symbol("load_path", (*solver)->mkBoolSort());
    Term slots = t.ite(g, a, b);
    auto saved = st;
    mem.setContext(t.land(g, h));
    assert(mem.load(st, slots, ptr) == a);
    mem.setContext(t.land(t.lnot(g), h));
    assert(mem.load(st, slots, ptr) == b);
    // The preflight must also ignore an unreachable symbolic object.
    Term otherObject = t.symbol("unreachable_object", (*solver)->mkBVSort(32));
    Term other = mem.ptr(otherObject, t.bv(0, bits));
    mem.setContext(t.land(g, h));
    assert(mem.load(st, t.ite(g, a, other), ptr) == a);
    mem.setContext(t.boolean(true));
    assert(mem.load(saved, slots, ptr) == slots);
  }
  // A symbolic object must keep the byte join, even beside a concrete slot.
  // Repeated loads through decoded list links otherwise distribute those
  // links' choices again at each iteration (github_223).
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term a = mem.allocate(t.bv(2 * bits / 8, bits), bits / 8, t.boolean(true));
    Term b = mem.advance(a, t.bv(bits / 8, bits));
    mem.store(st, a, a, ptr);
    mem.store(st, b, b, ptr);
    Term off = t.symbol("slot_offset", (*solver)->mkBVSort(bits));
    Term g = t.symbol("pick_slot", (*solver)->mkBoolSort());
    // A symbolic offset in a fixed object still distributes, including
    // when the first load has materialized that object's backing arrays.
    Term indexed = mem.advance(a, off);
    auto indexedState = st;
    Term indexedLoad = mem.load(st, t.ite(g, indexed, b), ptr);
    assert(indexedLoad == t.ite(g, mem.load(indexedState, indexed, ptr),
                               mem.load(indexedState, b, ptr)));
    Term obj = t.symbol("slot_object", (*solver)->mkBVSort(32));
    Term symbolic = mem.ptr(obj, off);
    Term slots = t.ite(g, symbolic, b);
    auto saved = st;
    Term loaded = mem.load(st, slots, ptr);
    Term distributed = t.ite(g, mem.load(saved, symbolic, ptr), mem.load(saved, b, ptr));
    assert(loaded != distributed);
    Term valid = t.land(t.eq(obj, mem.object(a)),
                        t.lor(t.eq(off, t.bv(0, bits)), t.eq(off, t.bv(bits / 8, bits))));
    Term expected = t.ite(t.land(g, t.eq(off, t.bv(0, bits))), a, b);
    assert((*solver)->checkSatAssuming({t.solverTerm(valid), t.solverTerm(
               t.lnot(t.eq(loaded, expected)))}) == camada::CheckResult::UNSAT);
  }
  // Bounded tables retain each entry's pointer instead of reading symbolic
  // address bytes and subtracting a symbolic object's base (#1220).
  for (unsigned bits : {32u, 64u})
    for (unsigned count : {16u, 32u, 64u, 128u}) {
      auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
      assert(solver);
      Terms t(**solver);
      llvm::LLVMContext ctx;
      llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
      Memory mem(t, dl);
      auto st = mem.initial();
      auto *ptr = llvm::PointerType::get(ctx, 0);
      Term table = mem.allocate(t.bv(count * bits / 8, bits), bits / 8, t.boolean(true));
      std::vector<Term> entries;
      for (unsigned i = 0; i < count; ++i) {
        Term entry = mem.allocate(t.bv(4, bits), 4, t.boolean(true));
        if (i == 0)
          entry = mem.null();
        else if (i == 1)
          entry = mem.advance(entry, t.bv(4, bits)); // one past, still its own object
        entries.push_back(entry);
        mem.store(st, mem.advance(table, t.bv(i * bits / 8, bits)), entry, ptr);
      }
      Term index = t.bvand(t.symbol("index", (*solver)->mkBVSort(bits)), t.bv(count - 1, bits));
      Term off = t.mul(index, t.bv(bits / 8, bits));
      Term expected = entries.back();
      for (unsigned i = count - 1; i > 0; --i)
        expected = t.ite(t.eq(off, t.bv((i - 1) * bits / 8, bits)), entries[i - 1], expected);
      Term loaded = mem.load(st, mem.advance(table, off), ptr);
      assert(loaded == expected);
    }
  for (unsigned bits : {32u, 64u}) {
    auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(solver);
    Terms t(**solver);
    llvm::LLVMContext ctx;
    llvm::DataLayout dl(bits == 32 ? "e-p:32:32" : "e-p:64:64");
    Memory mem(t, dl);
    auto st = mem.initial();
    auto *ptr = llvm::PointerType::get(ctx, 0);
    Term a = mem.allocate(t.bv(32, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    Term b = mem.allocate(t.bv(64, bits), 8, t.boolean(true), true, Memory::Kind::Heap);
    Term slot = mem.allocate(t.bv(bits / 8, bits), 8, t.boolean(true));
    Term p = mem.advance(a, t.bv(4, bits));
    Term q = mem.advance(b, t.bv(12, bits));
    Term g = t.symbol("g", (*solver)->mkBoolSort());
    Term h = t.symbol("h", (*solver)->mkBoolSort());
    unsigned caseNo = 0;
    auto check = [&](Term value, Term guard, Term expected = {}, bool preserve = false) {
      ++caseNo;
      mem.setContext(t.boolean(true));
      mem.store(st, slot, value, ptr);
      Term original = preserve ? mem.load(st, slot, ptr) : Term();
      auto saved = st;
      mem.setContext(guard);
      Term loaded = mem.load(st, slot, ptr);
      if (preserve)
        assert(loaded == original);
      if (expected && loaded != expected) {
        std::fprintf(stderr, "Pointer case %u width %u did not fold\n", caseNo, bits);
        assert(loaded == expected);
      }
      auto differs = (*solver)->mkNot(
          (*solver)->mkEqual(t.solverTerm(loaded), t.solverTerm(value)));
      assert((*solver)->checkSatAssuming({t.solverTerm(guard), differs}) ==
             camada::CheckResult::UNSAT);
      // Returning to an unconditioned snapshot must not reuse a path-local result.
      mem.setContext(t.boolean(true));
      Term again = mem.load(saved, slot, ptr);
      assert((*solver)->checkSatAssuming({(*solver)->mkNot(
                 (*solver)->mkEqual(t.solverTerm(again), t.solverTerm(value)))}) ==
             camada::CheckResult::UNSAT);
    };
    Term choice = t.ite(g, p, q);
    check(choice, g);
    check(choice, t.lnot(g));
    check(choice, h);
    check(t.ite(g, p, mem.null()), g, p);
    check(t.ite(g, p, mem.null()), t.lnot(g), mem.null());
    Term nested = t.ite(g, t.ite(h, p, q), mem.null());
    check(nested, t.land(g, h));
    check(nested, t.land(g, t.lnot(h)));
    check(nested, t.lnot(g));
    // Joins of different objects keep their terms, including an offset's guard.
    Term off = t.ite(h, t.bv(4, bits), t.bv(12, bits));
    check(mem.advance(t.ite(g, a, b), off), t.land(g, h), {}, true);
    check(t.ite(g, mem.advance(a, off), mem.null()), t.land(g, h));
    for (auto kind : {Memory::Kind::Static, Memory::Kind::Stack}) {
      Term local = mem.allocate(t.bv(32, bits), 8, t.boolean(true), true, kind);
      check(t.ite(g, local, mem.null()), g, local);
    }
    // Distinct offsets keep this chain longer than the provenance recovery limit.
    Term deep = p, guard = t.boolean(true);
    for (unsigned i = 0; i < 40; ++i) {
      Term c = t.symbol("c" + std::to_string(i), (*solver)->mkBoolSort());
      deep = t.ite(c, deep, mem.advance(b, t.bv(i, bits)));
      guard = t.land(guard, c);
    }
    check(deep, guard);
    // Conditional stores retain their old bytes, private pointer
    // provenance and snapshots across unrelated writes and later joins.
    auto *i32 = llvm::Type::getInt32Ty(ctx);
    Term target = mem.allocate(t.bv(32, bits), 8, t.boolean(true), false);
    mem.own(st, target);
    mem.store(st, target, t.bv(13, 32), i32);
    Term dst = mem.allocate(t.bv(32, bits), 8, t.boolean(true), false);
    Term other = mem.allocate(t.bv(32, bits), 8, t.boolean(true));
    Term tail = mem.advance(dst, t.bv(24, bits));
    mem.store(st, tail, t.bv(37, 32), i32);
    mem.store(st, other, t.bv(51, 32), i32);
    auto before = st;
    Term at = t.ite(g, mem.advance(dst, t.bv(4, bits)),
                        mem.advance(mem.null(), t.bv(4, bits)));
    mem.store(st, at, target, ptr);
    auto after = st;
    mem.store(st, other, t.bv(63, 32), i32);
    unsigned batchCase = 0;
    auto equal = [&](Term actual, Term expected) {
      ++batchCase;
      assert((*solver)->checkSatAssuming({}) == camada::CheckResult::SAT);
      auto result = (*solver)->checkSatAssuming({t.solverTerm(t.lnot(t.eq(actual, expected)))});
      if (result != camada::CheckResult::UNSAT)
        std::fprintf(stderr, "Conditional store case %u width %u failed\n", batchCase, bits);
      assert(result == camada::CheckResult::UNSAT);
    };
    Term loaded = mem.load(st, at, ptr);
    equal(loaded, target);
    equal(mem.load(st, loaded, i32), t.bv(13, 32));
    mem.store(st, target, t.bv(19, 32), i32);
    equal(mem.load(st, loaded, i32), t.bv(19, 32));
    equal(mem.load(after, mem.load(after, at, ptr), i32), t.bv(13, 32));
    equal(mem.load(before, other, i32), t.bv(51, 32));
    equal(mem.load(st, other, i32), t.bv(63, 32));
    auto joined = mem.ite(h, st, before);
    equal(mem.load(joined, tail, i32), t.bv(37, 32));
    // An owned object's earlier snapshot still uses shared storage. The
    // conditional write must respect that snapshot's index representation.
    Term late = mem.allocate(t.bv(32, bits), 8, t.boolean(true), false);
    auto unowned = st;
    mem.own(st, late);
    Term lateAt = t.ite(h, mem.advance(late, t.bv(4, bits)),
                            mem.advance(other, t.bv(4, bits)));
    mem.store(unowned, lateAt, t.bv(71, 32), i32);
    equal(mem.load(unowned, lateAt, i32), t.bv(71, 32));
    // Conditional allocations materialize their layout immediately, even
    // when private and allocated after the base array was created.
    Term eager = mem.allocate(t.bv(32, bits), 8, h, false);
    mem.own(st, eager);
    mem.store(st, eager, t.bv(83, 32), i32);
    mem.store(st, at, eager, ptr);
    Term eagerLoaded = mem.load(st, at, ptr);
    equal(eagerLoaded, eager);
    equal(mem.load(st, eagerLoaded, i32), t.bv(83, 32));
    Term overlapping = t.ite(g, mem.advance(dst, t.bv(4, bits)),
                                mem.advance(dst, t.bv(6, bits)));
    mem.store(st, overlapping, t.bv(0xdeadbeef, 32), i32);
    equal(mem.load(st, overlapping, i32), t.bv(0xdeadbeef, 32));
    // The inactive stack destination is not a root at program exit. A
    // pointer written there must not make the heap allocation reachable
    // through the static destination on the opposite side of the choice.
    auto reachSolver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(reachSolver);
    Terms rt(**reachSolver);
    Term rg = rt.symbol("reach-choice", (*reachSolver)->mkBoolSort());
    unsigned reachCheck = 0;
    auto sameReach = [&](Term actual, Term expected) {
      ++reachCheck;
      assert((*reachSolver)->checkSatAssuming({}) == camada::CheckResult::SAT);
      auto result = (*reachSolver)->checkSatAssuming(
          {rt.solverTerm(rt.lnot(rt.eq(actual, expected)))});
      if (result != camada::CheckResult::UNSAT)
        std::fprintf(stderr, "reach check %u, bits %u\n", reachCheck, bits);
      assert(result == camada::CheckResult::UNSAT);
    };
    Memory reach(rt, dl);
    auto rs = reach.initial();
    Term staticSlot = reach.allocate(rt.bv(16, bits), 8, rt.boolean(true), true,
                                    Memory::Kind::Static);
    Term stackSlot = reach.allocate(rt.bv(16, bits), 8, rt.boolean(true), true,
                                   Memory::Kind::Stack);
    Term heap = reach.allocate(rt.bv(16, bits), 8, rt.boolean(true), true,
                              Memory::Kind::Heap);
    Term unknownOffset = rt.symbol("reach-offset", (*reachSolver)->mkBVSort(bits));
    reach.store(rs, staticSlot, heap, ptr);
    reach.load(rs, reach.advance(staticSlot, unknownOffset), llvm::Type::getInt8Ty(ctx));
    // This old shared pointer is overwritten before the conditional store.
    // It must remain overwritten when later reads flush the byte cache.
    reach.store(rs, staticSlot, reach.null(), ptr);
    reach.store(rs, stackSlot, reach.null(), ptr);
    Term staticNext = reach.advance(staticSlot, rt.bv(8, bits));
    Term stackNext = reach.advance(stackSlot, rt.bv(8, bits));
    reach.store(rs, rt.ite(rg, staticNext, stackNext), heap, ptr);
    auto lost = [&]() {
      Memory::LeakGraph graph;
      assert(reach.trackLeaks(graph, rt.boolean(true), rs, {}, {}));
      return reach.untracked(graph);
    };
    sameReach(lost(), rt.lnot(rg));
    reach.load(rs, reach.advance(staticSlot, unknownOffset), llvm::Type::getInt8Ty(ctx));
    sameReach(lost(), rt.lnot(rg));
    reach.store(rs, staticNext, reach.null(), ptr);
    sameReach(lost(), rt.boolean(true));

    // Current-array witnesses retain a heap edge precisely until a scalar
    // overwrite aliases its byte range on the taken arm. The symbolic
    // indices are deliberately distinct terms, so syntactic store pruning
    // cannot establish either implication of this equivalence.
    Term slots = reach.allocate(rt.bv(4 * bits / 8, bits), bits / 8,
                                rt.boolean(true), true, Memory::Kind::Static);
    reach.set(rs, slots, rt.bv(0, 8), 4 * bits / 8);
    Term firstIndex = rt.symbol("first-index", (*reachSolver)->mkBVSort(2));
    Term nextIndex = rt.symbol("next-index", (*reachSolver)->mkBVSort(2));
    auto indexed = [&](Term index) {
      return reach.advance(slots, rt.mul(rt.zext(index, bits - 2), rt.bv(bits / 8, bits)));
    };
    reach.store(rs, indexed(firstIndex), heap, ptr);
    // Publish this full-address partition to the shared arrays first.
    // Repartitioning those same arrays preserves the bytes exactly.
    uint64_t slotsId = rt.constant(reach.object(slots))->getZExtValue();
    auto slotArrays = *rs.separate.find({slotsId, 0});
    rs.data = slotArrays.data;
    rs.prov = slotArrays.prov;
    rs.separate.eraseObject(slotsId);
    auto retained = rs;
    // A separate partition may retain the shared provenance on one arm.
    // Its shared suffix still supplies witnesses for the partition's final
    // array, even though the shared scan excludes superseded partitions.
    rs.separate.set({slotsId, 0}, {rs.data, rs.prov});
    sameReach(lost(), rt.boolean(false));
    rs = retained;
    auto erased = rs;
    reach.havoc(erased, slots, std::nullopt, false);
    erased.separate.set({slotsId, 0}, {
        rt.ite(rg, rs.data, erased.separate.find({slotsId, 0})->data),
        rt.ite(rg, rs.prov, erased.separate.find({slotsId, 0})->prov)});
    rs = erased;
    sameReach(lost(), rt.lnot(rg));
    rs = retained;
    reach.store(rs, indexed(nextIndex), rt.bv(0, bits),
                llvm::IntegerType::get(ctx, bits));
    rs = reach.ite(rg, rs, retained);
    sameReach(lost(), rt.land(rg, rt.eq(firstIndex, nextIndex)));
    // Cached bytes are newer than symbolic stores in the arrays too.
    reach.store(rs, slots, reach.null(), ptr);
    sameReach(lost(), rt.lor(rt.eq(firstIndex, rt.bv(0, 2)),
                            rt.land(rg, rt.eq(firstIndex, nextIndex))));
    // A separate partition replaces every older shared-array store.
    reach.havoc(rs, slots, std::nullopt, false);
    sameReach(lost(), rt.boolean(true));

    // A copy reads a snapshot. Later cached writes to the source range
    // cannot erase the pointer bytes copied elsewhere in the same object.
    Term copySpace = reach.allocate(rt.bv(256, bits), bits / 8,
                                    rt.boolean(true), true, Memory::Kind::Static);
    reach.set(rs, copySpace, rt.bv(0, 8), 256);
    Term sourceSlot = reach.advance(copySpace,
        rt.mul(rt.zext(firstIndex, bits - 2), rt.bv(bits / 8, bits)));
    reach.store(rs, sourceSlot, heap, ptr);
    reach.copy(rs, reach.advance(copySpace, rt.bv(128, bits)), copySpace, 64);
    reach.set(rs, copySpace, rt.bv(0, 8), 64);
    sameReach(lost(), rt.boolean(false));

    // A projected choice publishes only its possible private objects' rows,
    // leaving an unrelated materialized private address unpublished.
    auto choiceSolver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(choiceSolver);
    Terms ct(**choiceSolver);
    Memory choiceMemory(ct, dl);
    Term cp = choiceMemory.allocate(ct.bv(16, bits), 8, ct.boolean(true), false);
    Term cq = choiceMemory.allocate(ct.bv(16, bits), 8, ct.boolean(true), false);
    Term cr = choiceMemory.allocate(ct.bv(16, bits), 8, ct.boolean(true), false);
    Term ca = choiceMemory.address(cp), cb = choiceMemory.address(cq);
    Term cc = choiceMemory.address(cr);
    Term cg = ct.symbol("base-choice-g", (*choiceSolver)->mkBoolSort());
    Term ch = ct.symbol("base-choice-h", (*choiceSolver)->mkBoolSort());
    Term chosen = ct.ite(cg, cp, ct.ite(ch, cq, cr));
    Term unrelated = choiceMemory.allocate(ct.bv(16, bits), 8, ct.boolean(true), false);
    Term unrelatedAddress = choiceMemory.address(unrelated);
    uint64_t beforeChoice = ct.constraintsEpoch();
    Term chosenAddress = choiceMemory.address(chosen);
    assert(ct.constraintsEpoch() == beforeChoice + 3);
    assert((*choiceSolver)->checkSatAssuming({}) == camada::CheckResult::SAT);
    assert((*choiceSolver)->checkSatAssuming({ct.solverTerm(ct.lnot(ct.eq(
               chosenAddress, ct.ite(cg, ca, ct.ite(ch, cb, cc)))))}) ==
           camada::CheckResult::UNSAT);

    // A larger provenance set uses only its rows, without constraining
    // unrelated materialized private addresses or future allocations.
    auto idSort = (*choiceSolver)->mkBVSort(choiceMemory.object(cp).width());
    Term ids = ct.constArray(idSort, choiceMemory.object(choiceMemory.null()));
    Term addresses = ct.constArray(idSort, ct.bv(0, bits));
    for (unsigned i = 0; i < 9; ++i) {
      Term p = choiceMemory.allocate(ct.bv(16, bits), 8, ct.boolean(true), false);
      Term index = ct.bv(i, choiceMemory.object(cp).width());
      ids = ct.store(ids, index, choiceMemory.object(p));
      addresses = ct.store(addresses, index, choiceMemory.address(p));
    }
    Term index = ct.symbol("base-row-index", idSort);
    uint64_t beforeRows = ct.constraintsEpoch();
    Term rowAddress = choiceMemory.address(
        choiceMemory.ptr(ct.select(ids, index), ct.bv(0, bits)));
    assert(ct.constraintsEpoch() == beforeRows + 10); // nine objects and null
    auto sameRow = [&](Term actual, Term expected) {
      assert((*choiceSolver)->checkSatAssuming({}) == camada::CheckResult::SAT);
      assert((*choiceSolver)->checkSatAssuming({ct.solverTerm(ct.lnot(
                 ct.eq(actual, expected)))}) == camada::CheckResult::UNSAT);
    };
    sameRow(rowAddress, ct.select(addresses, index));
    Term fresh = choiceMemory.allocate(ct.bv(16, bits), 8, ct.boolean(true), false);
    uint64_t beforeFresh = ct.constraintsEpoch();
    Term freshAddress = choiceMemory.address(fresh);
    assert(ct.constraintsEpoch() == beforeFresh + 1); // layout, no base row
    ids = ct.store(ids, ct.bv(0, choiceMemory.object(cp).width()),
                   choiceMemory.object(fresh));
    addresses = ct.store(addresses, ct.bv(0, choiceMemory.object(cp).width()), freshAddress);
    beforeRows = ct.constraintsEpoch();
    rowAddress = choiceMemory.address(
        choiceMemory.ptr(ct.select(ids, index), ct.bv(0, bits)));
    assert(ct.constraintsEpoch() == beforeRows + 1); // only the new candidate
    sameRow(rowAddress, ct.select(addresses, index));
    // Broadening an existing targeted table to an opaque ID must publish
    // the previously omitted private rows too.
    Term opaqueId = ct.symbol("base-row-opaque-id", idSort);
    Term opaqueAddress = choiceMemory.address(choiceMemory.ptr(opaqueId, ct.bv(0, bits)));
    assert((*choiceSolver)->checkSatAssuming({}) == camada::CheckResult::SAT);
    assert((*choiceSolver)->checkSatAssuming({
               ct.solverTerm(ct.eq(opaqueId, choiceMemory.object(unrelated))),
               ct.solverTerm(ct.lnot(ct.eq(opaqueAddress, unrelatedAddress)))}) ==
           camada::CheckResult::UNSAT);

    // A private address observed before the base array is created, and
    // private allocations materialized after it, obey the same lookup.
    auto baseSolver = vereda::solver::create(camada::SolverKind::Bitwuzla);
    assert(baseSolver);
    Terms bt(**baseSolver);
    Memory baseMemory(bt, dl);
    Term early = baseMemory.allocate(bt.bv(16, bits), 8, bt.boolean(true), false);
    Term earlyAddress = baseMemory.address(early);
    Term dynamicId = bt.symbol("private-base-id",
                               (*baseSolver)->mkBVSort(baseMemory.object(early).width()));
    Term lookup = baseMemory.address(baseMemory.ptr(dynamicId, bt.bv(0, bits)));
    auto sameBase = [&](Term p, Term address) {
      assert((*baseSolver)->checkSatAssuming({}) == camada::CheckResult::SAT);
      assert((*baseSolver)->checkSatAssuming({
                 bt.solverTerm(bt.eq(dynamicId, baseMemory.object(p))),
                 bt.solverTerm(bt.lnot(bt.eq(lookup, address)))}) ==
             camada::CheckResult::UNSAT);
    };
    sameBase(early, earlyAddress);
    Term exists = bt.symbol("private-late-exists", (*baseSolver)->mkBoolSort());
    Term conditional = baseMemory.allocate(bt.bv(16, bits), 8, exists, false);
    sameBase(conditional, baseMemory.address(conditional));
    Term deferred = baseMemory.allocate(bt.bv(16, bits), 8, bt.boolean(true), false);
    sameBase(deferred, baseMemory.address(deferred));
    auto objectMark = baseMemory.markObjects();
    uint64_t epoch = bt.constraintsEpoch();
    baseMemory.allocate(bt.bv(16, bits), 8, bt.boolean(true), false);
    assert(bt.constraintsEpoch() == epoch); // an unobserved private address stays deferred
    baseMemory.rollbackObjects(objectMark);
    Term replacement = baseMemory.allocate(bt.bv(16, bits), 8, bt.boolean(true), false);
    sameBase(replacement, baseMemory.address(replacement));
  }
}
