// Explicit input choices replace only compatible bodyless providers.
#undef NDEBUG
#include "analysis/explicit_state.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <string>
using namespace llvm;
static void check(const std::string &decl, const std::string &call, bool proved) {
  LLVMContext ctx;
  SMDiagnostic error;
  // Repeat with the provider as a dead prefix read. Ignoring its result
  // requires exactly the same checks as replacing a loop input.
  for (bool prefix : {false, true}) {
    std::string stem = prefix ? "  %unused = " + call : "";
    std::string input = prefix ? "call i32 @__VERIFIER_nondet_other()" : call;
    auto m = parseAssemblyString(decl + R"(
declare i32 @__VERIFIER_nondet_other()
define i32 @main() {
entry:
)" + stem + R"(
  br label %loop
loop:
  %x = )" + input + R"(
  %stop = icmp ne i32 %x, 0
  br i1 %stop, label %exit, label %loop
exit:
  ret i32 0
}
)", error, ctx);
    if (!m) error.print("explicit_input_provider", errs());
    assert(m && !verifyModule(*m));
    assert(vereda::analysis::explicitStates(*m->getFunction("main")).has_value() == proved);
  }
}
int main() {
  check("declare i32 @__VERIFIER_nondet_int()", "call i32 @__VERIFIER_nondet_int()", true);
  check("declare i32 @__VERIFIER_nondet_int(...)", "call i32 (...) @__VERIFIER_nondet_int()", true);
  check("define i32 @__VERIFIER_nondet_int() { ret i32 0 }", "call i32 @__VERIFIER_nondet_int()", false);
  check("declare fastcc i32 @__VERIFIER_nondet_int()", "call fastcc i32 @__VERIFIER_nondet_int()", false);
  check("declare i32 @__VERIFIER_nondet_int() noreturn", "call i32 @__VERIFIER_nondet_int()", false);
  check("declare i32 @__VERIFIER_nondet_int()", "call i32 @__VERIFIER_nondet_int() noreturn", false);
  check("declare i32 @__VERIFIER_nondet_int(...)", "call i32 (...) @__VERIFIER_nondet_int(i32 1)", false);
  check("declare i32 @__VERIFIER_nondet_int(i32)", "call i32 @__VERIFIER_nondet_int()", false);
  check("declare i64 @__VERIFIER_nondet_int()", "call i32 @__VERIFIER_nondet_int()", false);
  check("define i32 @body() { ret i32 0 }\n@__VERIFIER_nondet_int = alias i32 (), ptr @body", "call i32 @__VERIFIER_nondet_int()", false);
  check("declare i32 @__VERIFIER_nondet_int()", "call i32 @__VERIFIER_nondet_int() [\"deopt\"(i32 0)]", false);
}
