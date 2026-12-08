// A resumed step has the same check formula as a fresh step at that bound,
// for a loop in the entry function, a callee, and each of two sequential loops.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include "walker/walker.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

using namespace vereda;

static void compare(bool safe, bool callee, bool sequential = false, unsigned target = 0) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  std::string ir = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assert(i32)
@g = global i32 0
)";
  ir += callee ? "define void @count() {\n" : "define i32 @main() {\n";
  ir += R"(entry:
  br label %loop
loop:
  %x = phi i32 [0, %entry], [%next, %body]
  %choice = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %choice, 0
  br i1 %more, label %body, label %exit
body:
  %ok = icmp ne i32 %x, 3
  %assert = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %assert)
  %zero = icmp eq i32 %x, 0
  %one = icmp eq i32 %x, 1
  %two = icmp eq i32 %x, 2
  %tail = select i1 %two, i32 3, i32 4
  %mid = select i1 %one, i32 0, i32 %tail
)";
  ir += safe ? "  %next = select i1 %zero, i32 1, i32 %mid\n"
             : "  %next = add i32 %x, 1\n";
  ir += R"(
  store i32 %x, ptr @g
  br label %loop
exit:
)";
  if (callee)
    ir += R"(  ret void
}
define i32 @main() {
entry:
  call void @count()
)";
  if (sequential)
    ir += R"(  br label %second
second:
  %j = phi i32 [0, %exit], [%inc, %secondbody]
  %again = call i32 @__VERIFIER_nondet_uint()
  %continue = icmp ne i32 %again, 0
  br i1 %continue, label %secondbody, label %secondexit
secondbody:
  %inc = add i32 %j, 1
  br label %second
secondexit:
)";
  ir += R"(  %value = load i32, ptr @g
  %exitok = icmp ne i32 %value, 3
  %exitassert = zext i1 %exitok to i32
  call void @__VERIFIER_assert(i32 %exitassert)
  ret i32 0
}
)";
  // Keep the arrival walk alive through bound 7 in the unsafe variant too.
  if (sequential)
    ir.replace(ir.find("[0, %entry]"), 11, "[10, %entry]");
  auto module = llvm::parseAssemblyString(ir, diagnostic, ctx);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options opts;
  opts.induction = 1;
  opts.summarise = false;
  opts.showIterations = false;
  auto &entry = *module->getFunction("main");
  auto headers = walker::inductionHeaders(entry);
  if (sequential) {
    assert(headers.size() == 2);
    opts.inductionHeader = headers[target];
  }
  walker::Incremental walk(entry, opts, encoder, memory, checks, trace);
  for (unsigned k : {1u, 2u, 4u, 7u}) {
    auto error = walk.advance(k);
    assert(!error);
    assert(walk.resumable());
    memory::Memory freshMemory(terms, module->getDataLayout());
    encode::Encoder freshEncoder(terms, freshMemory);
    checks::Checks freshChecks;
    walker::Trace freshTrace;
    opts.induction = k;
    error = walker::walk(entry, opts, freshEncoder, freshMemory, freshChecks, freshTrace);
    assert(!error);
    assert(checks.size() == freshChecks.size());
    for (size_t i = 0; i < checks.size(); ++i) {
      assert(checks[i].property == freshChecks[i].property);
      auto different = terms.lnot(terms.eq(checks[i].violated, freshChecks[i].violated));
      assert(solver->checkSatAssuming({terms.solverTerm(different)}) == camada::CheckResult::UNSAT);
    }
    // No suffix constraint may silently make that equivalence vacuous.
    assert(terms.constraintsEpoch() == 0);
  }
}

int main() {
  for (unsigned target : {0u, 1u}) {
    compare(true, false, true, target);
    compare(false, false, true, target);
  }
  for (bool callee : {false, true}) {
    compare(true, callee);
    compare(false, callee);
  }
}
