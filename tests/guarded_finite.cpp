// Proven-finite tails use the existing next-bound window without allowances.
// Guarded execution preserves earlier failures, nested cuts and hard bounds.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include "walker/walker.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <cstdio>

using namespace vereda;

struct Case {
  bool nested = false, hard = false, innerCut = false, allChecks = false,
       collecting = false, assumedBound = false;
  unsigned rounds = 4, budget = 0;
};

static void run(unsigned width, Case config = {}) {
  auto [nested, hard, innerCut, allChecks, collecting, assumedBound, rounds, budget] = config;
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diag;
  std::string ir = "target datalayout = \"e-p:" + std::to_string(width) + ":" +
                   std::to_string(width) + "\"\n";
  ir += R"(
declare i1 @__VERIFIER_nondet_bool()
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assume(i1)
declare void @reach_error()
@g = global i32 0
define void @helper(i1 %ok) {
entry:
  br i1 %ok, label %good, label %bad
bad:
  call void @reach_error()
  unreachable
good:
)";
  if (nested)
    ir += R"(
  br label %inner
inner:
  %j = phi i32 [0, %good], [%inc, %innerbody]
  %more = icmp ult i32 %j, 4
  br i1 %more, label %innerbody, label %done
innerbody:
  store volatile i32 %j, ptr @g
  %inc = add nuw i32 %j, 1
  br label %inner
done:
)";
  // Defined callees execute their ordinary effects in every round.
  for (unsigned i = 0; i < 260; ++i)
    ir += "  store volatile i32 " + std::to_string(i) + ", ptr @g\n";
  ir += R"(
  ret void
}
define i32 @main() {
entry:
  %ok = call i1 @__VERIFIER_nondet_bool()
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %more = icmp ult i32 %i, 4
  br i1 %more, label %body, label %exit
body:
  call void @helper(i1 %ok)
  %next = add nuw i32 %i, 1
  br label %loop
exit:
  call void @reach_error()
  ret i32 0
}
)";
  auto count = ir.find("%more = icmp ult i32 %i, 4");
  ir.replace(count, std::string("%more = icmp ult i32 %i, 4").size(),
             "%more = icmp ult i32 %i, " + std::to_string(rounds));
  if (innerCut) {
    auto test = ir.find("%more = icmp ult i32 %j, 4");
    ir.replace(test, std::string("%more = icmp ult i32 %j, 4").size(),
               "%more = call i1 @__VERIFIER_nondet_bool()");
  }
  if (assumedBound) {
    // SCEV has only the counter type's maximum. The path assumption, rather
    // than a separate traversal allowance, must discharge the ordinary cut.
    auto entry = ir.find("  %ok = call i1 @__VERIFIER_nondet_bool()");
    ir.insert(entry, "  %limit = call i32 @__VERIFIER_nondet_uint()\n"
                     "  %inrange = icmp ule i32 %limit, " + std::to_string(rounds) +
                     "\n  call void @__VERIFIER_assume(i1 %inrange)\n");
    auto test = ir.find("%more = icmp ult i32 %i, ");
    ir.replace(test, ir.find('\n', test) - test,
               "%more = icmp ult i32 %i, %limit");
  }
  if (allChecks) {
    // Default-property assertions get the same finite continuation.
    ir += "declare void @__VERIFIER_assert(i1)\n";
    const std::string call = "call void @reach_error()";
    for (size_t pos = 0; (pos = ir.find(call, pos)) != std::string::npos;)
      ir.replace(pos, call.size(), "call void @__VERIFIER_assert(i1 false)");
  }
  auto m = llvm::parseAssemblyString(ir, diag, ctx);
  assert(m);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto s = std::move(*created);
  encode::Terms terms(*s);
  memory::Memory memory(terms, m->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options opts;
  if (!allChecks) {
    opts.selection = {false, false, "reach_error", false, false, false, false, false, false};
    opts.selection.pruneConstWrites = true;
    opts.pointerCheck = false;
  }
  opts.summarise = opts.showIterations = false;
  opts.maxBoundedUnroll = budget;
  opts.nextBound = [](unsigned bound) { return 2 * bound; };
  if (hard)
    opts.loopBounds[{"main", 0}] = 1;
  walker::Candidates candidates;
  if (collecting)
    opts.candidates = &candidates;
  std::set<const llvm::BasicBlock *> finished;
  opts.finishedLoops = &finished;
  auto &main = *m->getFunction("main");
  walker::Incremental walk(main, opts, encoder, memory, checks, trace);
  auto verify = [&](bool expectLate, bool expectCut) {
    bool cut = false, late = false, early = false;
    for (const auto &c : checks) {
      bool sat = s->checkSatAssuming({terms.solverTerm(c.violated)}) == camada::CheckResult::SAT;
      if (c.isUnwinding())
        cut |= sat;
      else if (c.loc.function == "main")
        late |= sat;
      else
        early |= sat;
    }
    assert(early); // A later continuation never erases a prior failing round.
    if (late != expectLate || cut != expectCut)
      fprintf(stderr, "width=%u nested=%d hard=%d rounds=%u innerCut=%d late=%d cut=%d\n",
              width, nested, hard, rounds, innerCut, late, cut);
    assert(late == expectLate);
    assert(cut == expectCut);
    if (expectCut)
      assert(!finished.contains(&*std::next(main.begin())));
  };
  assert(!walk.advance(1));
  if (budget) {
    // The first symbolic check needs exact-count eligibility. Once it is
    // available, constant inner rounds do not spend iteration units. The
    // explicit bound and ineligible exact-count cases still retain their cuts.
    bool complete = !hard && budget > rounds;
    verify(complete, !complete);
    if (!hard && !complete) {
      assert(!walk.advance(rounds + 1));
      verify(true, false);
    }
    return;
  }
  verify(assumedBound, true);
  if (hard)
    return;
  // An absolute maximum at or beyond the next bound must cut: the final
  // header test belongs strictly before that bound, including after resume.
  unsigned boundary = rounds / 2;
  assert(!walk.advance(boundary));
  verify(assumedBound, true);
  // The whole run, including its final header test, now fits.
  unsigned bound = rounds / 2 + 1;
  assert(!walk.advance(bound));
  verify(assumedBound || !collecting,
         innerCut || collecting || assumedBound);
  if (collecting || assumedBound) {
    assert(!walk.advance(rounds + 1));
    verify(true, false);
  }

}
int main() {
  for (unsigned width : {32u, 64u}) {
    for (bool nested : {false, true}) {
      run(width, {.nested = nested});
      run(width, {.nested = nested, .hard = true});
      run(width, {.nested = nested, .allChecks = true});
      run(width, {.nested = nested, .collecting = true});
      if (nested)
        run(width, {.nested = true, .innerCut = true});
    }
    run(width, {.assumedBound = true});
    run(width, {.collecting = true, .budget = 5});
    run(width, {.collecting = true, .budget = 4});
    run(width, {.hard = true, .budget = 5});
    run(width, {.nested = true, .collecting = true, .budget = 5});
  }
  // Larger runs exercise the same scheduling rule with defined callees.
  run(64, {.rounds = 65});
  run(64, {.rounds = 1600});
}
