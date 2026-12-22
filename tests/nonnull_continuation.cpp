// Definite contract failures end only single-property paths; symbolic raw
// contracts and uncounted checks keep their violating continuations reachable.
#undef NDEBUG
#include "encode/encoder.h"
#include "ir/load.h"
#include "solver/solver.h"
#include "walker/walker.h"
#include <cassert>
#include <cstdio>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>

using namespace vereda;

static void run(unsigned width, bool recovering, bool symbolic, bool multi,
                bool enabled, bool filtered, unsigned expected) {
  llvm::LLVMContext ctx;
  llvm::SmallString<64> path;
  int fd;
  assert(!llvm::sys::fs::createTemporaryFile("nonnull_continuation", "ll", fd, path));
  {
    llvm::raw_fd_ostream os(fd, true);
    os << "target datalayout = \"e-p:" << width << ':' << width << "\"\n";
    os << R"(@byte = global i8 0
 declare i1 @__VERIFIER_nondet_bool()
 declare void @reach_error()
 declare void @__vereda_check_nonnull(ptr)
 declare void @__ubsan_handle_nonnull_arg(ptr)
 define i32 @main() {
 entry:
  %n = call i1 @__VERIFIER_nondet_bool()
  %p = select i1 %n, ptr null, ptr @byte
)";
    os << "  call void @" << (recovering ? "__ubsan_handle_nonnull_arg" : "__vereda_check_nonnull")
       << "(ptr " << (symbolic ? "%p" : "null") << ")\n";
    os << "  call void @reach_error()\n  ret i32 0\n}\n";
  }
  auto loaded = ir::load(path, ctx, "", "main", true, false, false, false, false, true);
  llvm::sys::fs::remove(path);
  assert(loaded);
  auto m = std::move(*loaded);
  auto created = solver::create(camada::SolverKind::Bitwuzla);
  assert(created);
  auto s = std::move(*created);
  encode::Terms t(*s);
  memory::Memory mem(t, m->getDataLayout());
  encode::Encoder enc(t, mem);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options opts;
  opts.showIterations = false;
  opts.multiProperty = multi;
  opts.pointerCheck = enabled;
  if (filtered) {
    opts.selection = {false, false, "reach_error", false, false, false, false, false, false};
    opts.selection.pruneConstWrites = enabled;
    opts.pointerCheck = false;
  }
  llvm::Error error = walker::walk(*m->getFunction("main"), opts, enc, mem, checks, trace);
  assert(!error);
  if (checks.size() != expected) {
    fprintf(stderr, "width=%u recovering=%d symbolic=%d multi=%d enabled=%d "
                    "filtered=%d expected=%u got=%zu\n",
            width, recovering, symbolic, multi, enabled, filtered, expected, checks.size());
    for (const auto &c : checks)
      fprintf(stderr, "%s\n", c.comment.c_str());
  }
  assert(checks.size() == expected);
  for (const auto &check : checks)
    assert(s->checkSatAssuming({t.solverTerm(check.violated)}) == camada::CheckResult::SAT);
  if (checks.size() == 2) {
    assert(checks[0].property == checks::Property::NullDereference);
    assert(checks[1].property == checks::Property::Assertion);
    // The later assertion is still reachable on the very NULL path whose
    // contract failed. Merely finding each failure separately would miss a
    // symbolic precondition accidentally treated as an assumption.
    assert(s->checkSatAssuming({t.solverTerm(checks[0].violated),
                               t.solverTerm(checks[1].violated)}) == camada::CheckResult::SAT);
  }
}

int main() {
  for (unsigned width : {32u, 64u}) {
    run(width, true, false, false, true, false, 1);
    run(width, true, false, true, true, false, 2);
    run(width, false, false, false, true, false, 1);
    run(width, false, false, true, true, false, 2);
    run(width, false, true, false, true, false, 2);
    run(width, false, true, true, true, false, 2);
    for (bool recovering : {false, true}) {
      run(width, recovering, false, false, false, false, 1);
      run(width, recovering, false, false, true, true, 1);
    }
  }
}
