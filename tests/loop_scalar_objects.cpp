// Read-only candidate plans for scalar loop writes, including null guards,
// initialization, shared provenance and copied private pointers.
#undef NDEBUG
#include "memory/memory.h"
#include "solver/solver.h"
#include <llvm/IR/LLVMContext.h>
#include <cassert>

using namespace vereda;
using encode::Term;

int main() {
  llvm::LLVMContext ctx;
  llvm::DataLayout dl("e-p:64:64");
  auto created = solver::create(camada::SolverKind::Bitwuzla);
  assert(created);
  auto &s = **created;
  encode::Terms t(s);
  memory::Memory mem(t, dl, true);
  auto st = mem.initial();
  auto heap = [&](uint64_t bytes) {
    return mem.allocate(t.bv(bytes, 64), 8, t.boolean(true), false,
                        memory::Memory::Kind::Heap);
  };
  Term p = heap(8), q = heap(8), c = t.symbol("choose", s.mkBoolSort());
  mem.markUninitialised(st, p);
  Term oldData = st.data, oldProv = st.prov, oldDead = st.dead, oldInit = st.init;
  auto plan = [&](llvm::ArrayRef<Term> roots, Term guard = {}) {
    return mem.loopScalarObjects(st, roots, guard ? guard : t.boolean(true));
  };
  auto rejects = [&](llvm::ArrayRef<Term> roots, Term guard = {}) {
    try { (void)plan(roots, guard); return false; }
    catch (const Unsupported &) { return true; }
  };
  auto both = plan({t.ite(c, p, q), p});
  assert(both.size() == 2 && !both[0].garbage && !both[1].garbage);
  assert(both[0].initialised.size() == 8);
  for (Term b : both[0].initialised) assert(t.isFalse(b));
  assert(st.data == oldData && st.prov == oldProv && st.dead == oldDead && st.init == oldInit);
  assert(rejects({t.ite(c, p, mem.null())}));
  auto nullable = plan({t.ite(c, p, mem.null())}, c);
  assert(nullable.size() == 1 && nullable[0].pointer == p);
  // Entry facts must reach nested choices, without pruning a different,
  // undecided arm of the same provenance DAG.
  Term d = t.symbol("other_choice", s.mkBoolSort());
  Term nested = t.ite(d, t.ite(c, p, mem.null()), q);
  auto entryFact = [&](const Term &condition) { return condition == c ? 1 : -1; };
  assert(mem.loopScalarObjects(st, {nested}, t.boolean(true), entryFact).size() == 2);
  bool undecidedNull = false;
  try {
    (void)mem.loopScalarObjects(st, {t.ite(d, nested, mem.null())},
                                t.boolean(true), entryFact);
  } catch (const Unsupported &) { undecidedNull = true; }
  assert(undecidedNull);
  assert(rejects({mem.outside()}));
  assert(plan({mem.outside()}, t.boolean(false)).empty());
  assert(plan({t.ite(c, p, mem.outside())}, c).size() == 1);
  assert(rejects({t.ite(c, p, mem.outside())}));
  Term address = t.symbol("address", s.mkBVSort(64));
  assert(rejects({mem.fromAddress(address)}));

  // A bad later root must leave even the earlier candidate untouched.
  mem.store(st, p, t.bv(0, 32), llvm::Type::getInt32Ty(ctx));
  mem.markUninitialised(st, p);
  mem.store(st, q, p, llvm::PointerType::get(ctx, 0));
  auto snapshot = st;
  assert(rejects({p, q}));
  assert(st.data == snapshot.data && st.prov == snapshot.prov && st.dead == snapshot.dead &&
         st.init == snapshot.init);
  auto afterRejected = st;
  Term unchanged = t.eq(mem.load(afterRejected, p, llvm::Type::getInt32Ty(ctx)), t.bv(0, 32));
  assert(s.checkSatAssuming({t.solverTerm(t.lnot(unchanged))}) == camada::CheckResult::UNSAT);
  assert(t.isFalse(mem.isInitialised(afterRejected, p, 4)));
  assert(mem.load(st, q, llvm::PointerType::get(ctx, 0)) == p);
  assert(plan({p}).size() == 1); // an unrelated pointer cell is not p's

  // Garbagelike bytes are reported, never silently converted to integers.
  mem.trackGarbage = true;
  Term g = heap(8);
  mem.markUninitialised(st, g);
  mem.markGarbage(st, g);
  auto gp = plan({g});
  assert(gp.size() == 1 && gp[0].garbage);
  mem.store(st, g, t.bv(1, 32), llvm::Type::getInt32Ty(ctx));
  gp = plan({g});
  assert(gp[0].garbage);
  for (unsigned i = 0; i < 8; ++i)
    assert(i < 4 ? t.isTrue(gp[0].initialised[i]) : t.isFalse(gp[0].initialised[i]));

  // Reject unexplained arrays instead of using an exposed-only fallback.
  auto saved = st;
  st.prov = t.symbol("unknown_provenance", s.mkArraySort(mem.pointerSort(), s.mkBVSort(32)));
  assert(rejects({p}));
  st = saved;

  // Following a copy must use its captured source, not today's source state.
  Term source = heap(2048), dest = heap(2048), target = heap(8);
  mem.store(st, source, target, llvm::PointerType::get(ctx, 0));
  mem.copy(st, dest, source, 2048);
  mem.fill(st, source, t.bv(0, 8));
  assert(rejects({dest}));

  // No destination-count or array-DAG budget: more than 256 choices remain
  // complete. These objects use integer provenance and no init snapshots.
  memory::Memory many(t, dl);
  auto ms = many.initial();
  Term roots;
  for (unsigned i = 0; i < 300; ++i) {
    Term x = many.allocate(t.bv(1, 64), 1, t.boolean(true), false);
    roots = roots ? t.ite(t.symbol("choice" + std::to_string(i), s.mkBoolSort()), x, roots) : x;
  }
  assert(many.loopScalarObjects(ms, {roots}, t.boolean(true)).size() == 300);
  Term anchor = many.allocate(t.bv(8, 64), 8, t.boolean(true), false);
  Term privateTarget = many.allocate(t.bv(8, 64), 8, t.boolean(true), false);
  Term integers = ms.prov;
  ms.prov = t.store(ms.prov, anchor, many.object(privateTarget));
  for (unsigned i = 0; i < 300; ++i)
    ms.prov = t.ite(t.symbol("array_choice" + std::to_string(i), s.mkBoolSort()),
                     ms.prov, integers);
  bool hiddenPointer = false;
  try { (void)many.loopScalarObjects(ms, {anchor}, t.boolean(true)); }
  catch (const Unsupported &) { hiddenPointer = true; }
  assert(hiddenPointer); // a deep private target must not disappear at a budget

  Term unknownSize = t.symbol("size", s.mkBVSort(64));
  Term big = mem.allocate(unknownSize, 8, t.boolean(true), false);
  assert(rejects({big})); // the pre-existing init representation needs a size
  Term symbolic = many.allocate(unknownSize, 8, t.boolean(true), false);
  auto clean = many.initial();
  assert(many.loopScalarObjects(clean, {symbolic}, t.boolean(true)).size() == 1);

  llvm::DataLayout dl32("e-p:32:32");
  memory::Memory m32(t, dl32, true);
  auto state32 = m32.initial();
  Term p32 = m32.allocate(t.bv(8, 32), 4, t.boolean(true), false);
  m32.markUninitialised(state32, p32);
  auto plans32 = m32.loopScalarObjects(state32, {t.ite(c, p32, m32.null())}, c);
  assert(plans32.size() == 1 && plans32[0].initialised.size() == 8);
  for (Term bit : plans32[0].initialised) assert(t.isFalse(bit));
  Term other32 = m32.allocate(t.bv(4, 32), 4, t.boolean(true), false);
  m32.store(state32, p32, other32, llvm::PointerType::get(ctx, 0));
  bool pointer32 = false;
  try { (void)m32.loopScalarObjects(state32, {p32}, t.boolean(true)); }
  catch (const Unsupported &) { pointer32 = true; }
  assert(pointer32);

  llvm::Module module("constant", ctx);
  auto *constant = new llvm::GlobalVariable(module, llvm::Type::getInt32Ty(ctx), true,
      llvm::GlobalValue::ExternalLinkage, llvm::ConstantInt::get(llvm::Type::getInt32Ty(ctx), 1),
      "constant");
  mem.allocateGlobals(module, [](const llvm::GlobalValue *) { return false; });
  assert(rejects({mem.global(constant)}));
}
