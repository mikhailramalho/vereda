// Guarded finite unrolling retains failures and cuts, shares work across calls,
// and resumes without replenishing the allowance or losing its prefix claims.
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

static void run(unsigned width, unsigned work, bool nested, bool hard, unsigned trips = 1024) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diag;
  std::string ir = "target datalayout = \"e-p:" + std::to_string(width) + ":" +
                   std::to_string(width) + "\"\n";
  ir += R"(
declare i1 @__VERIFIER_nondet_bool()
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
  // Enough callee work to exhaust a small allowance in a granted round.
  for (unsigned i = 0; i < 20; ++i)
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
  opts.property = walker::Property::UnreachCall;
  opts.summarise = opts.showIterations = false;
  opts.maxBoundedUnroll = trips;
  opts.maxGuardedInstructions = work;
  if (hard)
    opts.loopBounds[{"main", 0}] = 1;
  std::set<const llvm::BasicBlock *> finished;
  opts.finishedLoops = &finished;
  auto &main = *m->getFunction("main");
  walker::Incremental walk(main, opts, encoder, memory, checks, trace);
  auto verify = [&](bool complete) {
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
    if (late != complete)
      fprintf(stderr, "width=%u work=%u nested=%d hard=%d trips=%u late=%d expected=%d cut=%d\n",
              width, work, nested, hard, trips, late, complete, cut);
    assert(late == complete);
    assert(cut != complete);
    if (!complete)
      assert(!finished.contains(&*std::next(main.begin())));
  };
  assert(!walk.advance(1));
  // The nested fixture charges 21 initial inner instructions and 56 for
  // each of three outer rounds, then needs permission for the exiting header.
  // With 190 units it finishes; double charging inner work would cut early.
  bool complete = work >= 190 && trips > (nested ? 20u : 4u);
  verify(complete && !hard);
  if (complete && !hard)
    return; // The driver never resumes a completed walk.
  if (!hard) {
    // Bound two still needs more guarded rounds; a resume must not refill work.
    assert(!walk.advance(2));
    verify(complete);
    assert(!walk.advance(5));
    verify(true);
  }
}
int main() {
  for (unsigned width : {32u, 64u})
    for (bool nested : {false, true}) {
      run(width, 262144, nested, false);
      run(width, 1, nested, false);
      run(width, 30, nested, false);
      run(width, 262144, nested, true);
      run(width, 262144, nested, false, 3);
      if (nested) {
        run(width, 262144, nested, false, 8);
        run(width, 189, nested, false);
        run(width, 190, nested, false);
      }
    }
}
