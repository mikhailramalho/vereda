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
    mem.markGarbage(st, slot);
    auto scalar = st;
    mem.havocData(scalar, slot, Memory::Provenance::KeepOrInteger);
    Term wild = mem.garbage(mem.load(scalar, slot, pointer));
    assert((*solver)->checkSatAssuming({t.solverTerm(wild)}) == camada::CheckResult::SAT);
    for (bool assembly : {false, true}) {
      auto header = st;
      if (assembly)
        mem.havocLoopCall(header, {slot});
      else
        mem.havocCall(header, {slot}, {}, true, true);
      Term invalid = mem.garbage(mem.load(header, slot, pointer));
      assert((*solver)->checkSatAssuming({t.solverTerm(invalid)}) == camada::CheckResult::SAT);
    }
    // Null's ID is absent from the call graph but can survive a skipped
    // call, including when another byte has since changed.
    mem.store(st, slot, mem.null(), pointer);
    mem.havocCall(st, {slot}, {}, true, true);
    uint64_t id = t.constant(mem.object(slot))->getZExtValue();
    Term tag = t.select(st.separate.find({id, 0})->prov, slot);
    assert((*solver)->checkSatAssuming({t.solverTerm(t.eq(tag, mem.object(mem.null())))})
           == camada::CheckResult::SAT);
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
      Term integer = t.bv(-1, objBits);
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
}
