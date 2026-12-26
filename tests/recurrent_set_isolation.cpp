// Scalar closure is independent of prefix assertions, and rollback retries it.
#undef NDEBUG
#include "encode/encoder.h"
#include "ir/recurrent.h"
#include "solver/solver.h"
#include "walker/walker.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
using namespace vereda;

static void isolated(unsigned width) {
  auto source = solver::create(camada::SolverKind::Bitwuzla, true);
  auto target = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(source && target);
  encode::Terms t(**source), u(**target);
  auto x = t.symbol("x", (*source)->mkBVSort(width));
  auto y = u.symbol("y", (*target)->mkBVSort(width));
  llvm::DenseMap<const void *, encode::Term> copies{{x.id(), y}};
  auto even = t.eq(t.extract(x, 0, 0), t.bv(0, 1));
  auto stays = t.eq(t.extract(t.add(x, t.bv(2, width)), 0, 0), t.bv(0, 1));
  auto breaks = t.eq(t.extract(t.add(x, t.bv(1, width)), 0, 0), t.bv(0, 1));
  auto other = t.symbol("other", (*source)->mkBVSort(width));
  llvm::DenseMap<const void *, encode::Term> swapped{{x.id(), other}, {other.id(), x}};
  auto difference = t.sub(x, other);
  assert(t.copyScalar(difference, t, swapped) == t.sub(other, x));
  t.addConstraint(t.boolean(false));
  auto ask = [&](encode::Term formula) {
    auto copied = t.copyScalar(formula, u, copies);
    assert(copied);
    return (*target)->checkSatAssuming({u.solverTerm(copied)});
  };
  assert(ask(t.land(even, t.lnot(stays))) == camada::CheckResult::UNSAT);
  // Prefix inconsistency must never turn this non-closed set into a certificate.
  assert(ask(t.land(even, t.lnot(breaks))) == camada::CheckResult::SAT);
  // Counterexample pruning evaluates further scalar formulas in this model,
  // including formulas constructed after the SAT query.
  auto extra = t.land(even, t.lnot(t.eq(t.extract(t.add(x, t.bv(3, width)), 0, 0),
                                       t.bv(0, 1))));
  auto copied = t.copyScalar(extra, u, copies);
  assert(copied);
  auto value = (*target)->getBool(u.solverTerm(copied));
  assert(value && value.value());
  solver::Model model(**target, u);
  const auto *concrete = model.value(y);
  assert(concrete);
  llvm::DenseMap<const void *, encode::Term> point{{x.id(), u.bv(*concrete)}};
  assert(u.isTrue(t.copyScalar(extra, u, point)));
  assert(ask(t.boolean(true)) == camada::CheckResult::SAT);
  auto unknown = t.symbol("unknown", (*source)->mkBVSort(width));
  assert(!t.copyScalar(t.eq(x, unknown), u, copies));
  auto array = t.symbol("array", (*source)->mkArraySort((*source)->mkBVSort(width),
                                                     (*source)->mkBVSort(width)));
  assert(!t.copyScalar(t.select(array, x), u, copies));
}

static void claimsAcrossBounds(const char *program) {
  llvm::LLVMContext context;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(program, diagnostic, context);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  encode::Terms t(**created);
  memory::Memory memory(t, module->getDataLayout());
  encode::Encoder encoder(t, memory);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options options;
  options.property = walker::Property::Termination;
  options.summarise = false;
  options.showIterations = false;
  walker::Incremental walk(*module->getFunction("main"), options, encoder, memory, checks, trace);
  for (unsigned k : {1u, 2u, 3u}) {
    assert(!walk.advance(k));
    assert(walk.resumable());
    bool reachableSet = false;
    for (const auto &check : checks)
      if (check.comment == "reachable closed recurrent set")
        reachableSet |= (*created)->checkSatAssuming({t.solverTerm(check.violated)}) ==
                        camada::CheckResult::SAT;
    assert(reachableSet);
  }
}
static void pointerUnderInduction() {
  llvm::LLVMContext context;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(R"(
    @slot = global ptr null
    define i32 @main() {
    entry:
      %p = load ptr, ptr @slot
      %used = icmp eq ptr %p, null
      %result = zext i1 %used to i32
      ret i32 %result
    }
  )", diagnostic, context);
  assert(module);
  auto &entry = *module->getFunction("main");
  for (bool induction : {false, true}) {
    llvm::DenseMap<llvm::Function *, bool> audited;
    ir::RecurrentAudit audit{.induction = induction, .unreachCall = true};
    assert(ir::auditRecurrentProgram(entry, audited, /*prepared=*/true, audit) == !induction);
  }
}

int main() {
  pointerUnderInduction();
  isolated(32);
  isolated(64);
  // A rollback drops the second loop's claim and must recreate it.
  claimsAcrossBounds(R"(
    target datalayout = "e-p:64:64"
    declare i32 @__VERIFIER_nondet_uint()
    define i32 @main() #0 {
    entry:
      %n = call i32 @__VERIFIER_nondet_uint()
      br label %first
    first:
      %i = phi i32 [ 0, %entry ], [ %next, %body ]
      %test = icmp ult i32 %i, %n
      br i1 %test, label %body, label %second
    body:
      %next = add i32 %i, 1
      br label %first
    second:
      %x = phi i32 [ 0, %first ], [ %xn, %spin ]
      %keep = icmp ne i32 %x, 1
      br i1 %keep, label %spin, label %end
    spin:
      %xn = add i32 %x, 2
      br label %second
    end:
      ret i32 0
    }
    attributes #0 = { "vereda.recurrent.registers" }
  )");
  // y feeds the guard through x. Its bound must remain a candidate even
  // though y itself does not occur in the continuing guard.
  claimsAcrossBounds(R"(
    target datalayout = "e-p:64:64"
    declare i32 @__VERIFIER_nondet_uint()
    define i32 @main() #0 {
    entry:
      %bound = call i32 @__VERIFIER_nondet_uint()
      %allowed = icmp uge i32 %bound, 8
      br i1 %allowed, label %head, label %early
    head:
      %x = phi i32 [ 0, %entry ], [ %y, %body ]
      %y = phi i32 [ 0, %entry ], [ %nexty, %body ]
      %t = phi i32 [ 0, %entry ], [ %nextt, %body ]
      %keep = icmp ult i32 %x, %bound
      br i1 %keep, label %body, label %exit
    body:
      %small = icmp ult i32 %y, 7
      %inc = add i32 %y, 1
      %nexty = select i1 %small, i32 %inc, i32 0
      %nextt = add i32 %t, 1
      br label %head
    exit:
      ret i32 %t
    early:
      ret i32 0
    }
    attributes #0 = { "vereda.recurrent.registers" }
  )");
}
