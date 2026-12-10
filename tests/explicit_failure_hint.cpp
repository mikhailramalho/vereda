// Stage analysis: failure hints remain separate from reachability proofs.
#include "analysis/explicit_state.h"
#include "driver/bounds.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cstdlib>
#include <limits>
#include <string>
using namespace llvm;
using namespace vereda;
static void require(bool p) { if (!p) std::abort(); }
static std::string fourState() {
  return R"(
    declare i32 @__VERIFIER_nondet_uint()
    declare void @reach_error()
    define void @main() {
    entry: br label %loop
    loop:
      %state = phi i32 [0, %entry], [%next, %update]
      %input = call i32 @__VERIFIER_nondet_uint()
      %one = icmp eq i32 %input, 1
      br i1 %one, label %test, label %exit
    test:
      %failed = icmp eq i32 %state, 3
      br i1 %failed, label %bad, label %update
    update:
      %zero = icmp eq i32 %state, 0
      %first = icmp eq i32 %state, 1
      %tail = select i1 %first, i32 2, i32 3
      %next = select i1 %zero, i32 1, i32 %tail
      br label %loop
    bad: call void @reach_error()
      br label %exit
    exit: ret void
    }
  )";
}
static void rewrite(std::string &text, const std::string &a, const std::string &b) {
  auto pos = text.find(a); require(pos != std::string::npos); text.replace(pos, a.size(), b);
}
static void check(std::string text, bool proof, std::optional<unsigned> expected) {
  LLVMContext context;
  SMDiagnostic error;
  auto m = parseAssemblyString(text, error, context);
  if (!m) { error.print("failure hint", errs()); std::abort(); }
  std::optional<unsigned> hint = 999;
  auto states = analysis::explicitStates(*m->getFunction("main"), &hint);
  require(bool(states) == proof && hint == expected);
  // The legacy API never returns a failure as a proof.
  require(bool(analysis::explicitStates(*m->getFunction("main"))) == proof);
}
int main() {
  check(fourState(), false, 4);
  auto text = fourState();
  rewrite(text, "%failed = icmp eq i32 %state, 3", "%failed = icmp eq i32 %state, 0");
  check(text, false, 1);
  text = fourState();
  rewrite(text, "call void @reach_error()", "call void @__VERIFIER_assert(i32 0)");
  text = "declare void @__VERIFIER_assert(i32)\n" + text;
  check(text, false, std::nullopt);
  for (auto section : {".init_array", ".fini_array", ".ctors", ".dtors"})
    check("@runner = global ptr null, section \"" + std::string(section) + "\"\n" +
          fourState(), false, std::nullopt);
  check("module asm \"nop\"\n" + fourState(), false, std::nullopt);
  text = fourState();
  rewrite(text, "declare i32 @__VERIFIER_nondet_uint()",
          "define i32 @__VERIFIER_nondet_uint() { ret i32 1 }");
  check(text, false, std::nullopt);
  text = fourState();
  rewrite(text, "declare i32 @__VERIFIER_nondet_uint()",
          "declare i32 @__VERIFIER_nondet_uint() noreturn");
  check(text, false, std::nullopt);
  text = fourState();
  rewrite(text, "%input = call i32 @__VERIFIER_nondet_uint()",
          "%input = call i32 @__VERIFIER_nondet_uint() [ \"deopt\"(i32 0) ]");
  check(text, false, std::nullopt);
  text = fourState();
  rewrite(text, "%one = icmp eq i32 %input, 1",
          "%one = icmp samesign eq i32 %input, 1");
  check(text, false, std::nullopt);
  text = fourState();
  rewrite(text, "update:\n", "update:\n call void @helper()\n");
  check("define void @helper() { ret void }\n" + text, false, std::nullopt);
  // Both boolean values are literals: the other class is empty, so its
  // apparent failure cannot provide a hint. The legacy proof stays unchanged.
  check(R"(
    declare i1 @__VERIFIER_nondet_bool()
    declare void @reach_error()
    define void @main() {
    entry: br label %loop
    loop:
      %input = call i1 @__VERIFIER_nondet_bool()
      %zero = icmp eq i1 %input, 0
      br i1 %zero, label %loop, label %test
    test:
      %one = icmp eq i1 %input, 1
      br i1 %one, label %loop, label %bad
    bad: call void @reach_error()
      ret void
    }
  )", false, std::nullopt);
  // A normal equality proof still wins, without a hint.
  check(R"(
    declare i32 @__VERIFIER_nondet_uint()
    define void @main() {
    entry: br label %loop
    loop:
      %input = call i32 @__VERIFIER_nondet_uint()
      %one = icmp eq i32 %input, 1
      br i1 %one, label %loop, label %exit
    exit: ret void
    }
  )", true, std::nullopt);
  using driver::failureStartBound;
  require(failureStartBound(4, 1, 4, false) == 4);
  require(!failureStartBound(4, 1, 3, false));
  require(failureStartBound(4, 2, 5, false) == 5);
  require(!failureStartBound(4, 2, 4, false));
  require(failureStartBound(4, 2, 1, true) == 5);
  require(!failureStartBound(4, 0, 5, false));
  require(!failureStartBound(0, 1, 5, false));
  auto max = std::numeric_limits<unsigned>::max();
  require(!failureStartBound(max, 1, max, true));
  require(!failureStartBound(4, max, max, true));
  require(!failureStartBound(max - 1, 2, max, true));
  require(failureStartBound(max - 1, 1, max, true) == max - 1);
}
