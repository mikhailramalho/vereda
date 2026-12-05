// Leak-root ownership and scope guards also work through the walker API with
// pointer checks disabled; the CLI rejects that combination with memsafety.
#undef NDEBUG
#include "encode/encoder.h"
#include "ir/load.h"
#include "solver/solver.h"
#include "walker/walker.h"
#include <cassert>
#include <llvm/IR/LLVMContext.h>
#include <llvm/Support/raw_ostream.h>
#include <string>

using namespace vereda;

static void check(const char *fixture, bool leaks) {
  llvm::LLVMContext ctx;
  auto loaded = ir::load(std::string(VEREDA_ROOT_FIXTURES) + "/" + fixture, ctx);
  assert(loaded);
  auto module = std::move(*loaded);
  auto created = solver::create(camada::SolverKind::Bitwuzla);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory mem(terms, module->getDataLayout());
  encode::Encoder enc(terms, mem);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options opts;
  opts.property = walker::Property::ValidMemSafety;
  opts.pointerCheck = false;
  opts.forceMallocSuccess = true;
  opts.showIterations = false;
  if (llvm::Error error = walker::walk(*module->getFunction("main"), opts, enc, mem, checks, trace)) {
    llvm::errs() << fixture << ": " << llvm::toString(std::move(error)) << "\n";
    assert(false && "walk failed");
  }
  encode::Term lost = terms.boolean(false);
  for (const checks::Check &c : checks)
    if (c.property == checks::Property::MemoryLeak)
      lost = terms.lor(lost, c.violated);
  auto result = solver->checkSatAssuming({terms.solverTerm(lost)});
  auto expected = leaks ? camada::CheckResult::SAT : camada::CheckResult::UNSAT;
  if (result != expected)
    llvm::errs() << fixture << ": unexpected leak reachability\n";
  assert(result == expected);
}

int main() {
  check("memtrack_exit_scope_guard.ll", false);
  check("memtrack_exit_scope_end_false.ll", true);
  check("memtrack_exit_scope_restart.ll", false);
  check("memtrack_exit_byval_active.ll", false);
  check("memtrack_exit_byval_returned_false.ll", true);
  check("memtrack_exit_varargs_active.ll", false);
  check("memtrack_exit_varargs_returned_false.ll", true);
  check("memtrack_exit_kill_fallback.ll", false);
  check("memtrack_exit_fragment_fallback.ll", false);
  check("memtrack_exit_self_record_fallback.ll", false);
  check("memtrack_exit_fallback_independent_false.ll", true);
  check("memtrack_exit_inline_roots.ll", false);
  check("memtrack_exit_used_after.ll", false);
}
