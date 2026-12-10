// Concrete predicate arithmetic requires a closed literal header-state domain.
#undef NDEBUG
#include "analysis/explicit_state.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <optional>
#include <string>

static std::string program(llvm::StringRef operation = "add i8 %state, %input",
                           llvm::StringRef update =
                               "%next = select i1 %condition, i8 7, i8 3",
                           llvm::StringRef initial = "0", bool filter = true) {
  return std::string(R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
declare i8 @__VERIFIER_nondet_uchar()
declare void @__VERIFIER_assert(i32)
define i32 @main() {
entry: br label %loop
loop:
  %state = phi i8 [ )") + initial.str() + R"(, %entry ], [ %next, %join ]
  %input = call i8 @__VERIFIER_nondet_uchar()
)" + (filter ? std::string(R"(
  %zero = icmp eq i8 %input, 0
  br i1 %zero, label %step, label %class1
class1:
  %one = icmp eq i8 %input, 1
  br i1 %one, label %step, label %done
done: ret i32 0
step:
)") : "") + "  %sum = " + operation.str() + R"(
  %condition = icmp eq i8 %sum, 0
  br label %join
join:
  )" + update.str() + R"(
  br label %loop
})";
}

static void check(const std::string &source, std::optional<size_t> expected) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic error;
  auto module = llvm::parseAssemblyString(source, error, ctx);
  if (!module)
    error.print("explicit_state_arithmetic", llvm::errs());
  assert(module && !llvm::verifyModule(*module, &llvm::errs()));
  auto result = vereda::analysis::explicitStates(*module->getFunction("main"));
  assert(result == expected);
}

static std::string replace(std::string text, llvm::StringRef from, llvm::StringRef to) {
  size_t position = text.find(from.str());
  assert(position != std::string::npos);
  text.replace(position, from.size(), to.str());
  return text;
}

int main() {
  check(program(), 3); // Both select alternatives and the initial state.
  check(program("sub i8 %state, %input"), 3);
  auto phi = replace(program(), "br label %join\njoin:", R"(
  br i1 %condition, label %left, label %right
left: br label %join
right: br label %join
join:)");
  phi = replace(phi, "%next = select i1 %condition, i8 7, i8 3",
                "%next = phi i8 [7, %left], [3, %right]");
  check(phi, 3); // Every incoming predecessor, not just one arm.
  for (const char *bad : {"3", "7"})
    check(replace(program(), "  %condition =", std::string(R"(
  %good = icmp ne i8 %state, )") + bad + R"(
  %arg = zext i1 %good to i32
  call void @__VERIFIER_assert(i32 %arg)
  %condition =)"), std::nullopt);

  // The concrete operation must wrap exactly, without overflow promises.
  for (const char *op : {"add i8 %state, %input", "sub i8 %state, %input"}) {
    bool add = llvm::StringRef(op).starts_with("add");
    auto wrapped = program(op, "%next = select i1 %condition, i8 255, i8 0",
                           add ? "255" : "0");
    wrapped = replace(wrapped, "  %condition =", std::string(R"(
  %at = icmp eq i8 %state, )") + (add ? "255" : "0") + R"(
  %input1 = icmp eq i8 %input, 1
  %edge = and i1 %at, %input1
  %correct = icmp eq i8 %sum, )" + (add ? "0" : "255") + R"(
  %notedge = xor i1 %edge, true
  %ok = or i1 %notedge, %correct
  %arg = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %arg)
  %condition =)");
    check(wrapped, 2);
  }
  for (const char *op : {"add nsw i8 %state, %input", "add nuw i8 %state, %input",
                         "sub nsw i8 %state, %input", "sub nuw i8 %state, %input",
                         "mul i8 %state, %input", "udiv i8 %state, 0",
                         "sdiv i8 -128, -1", "urem i8 %state, 0",
                         "srem i8 -128, -1", "shl i8 %state, 8",
                         "lshr i8 %state, 8", "ashr i8 %state, 8",
                         "add i8 %state, undef", "sub i8 %state, poison"})
    check(program(op), std::nullopt);
  check(program("add i8 %state, %input", "%next = add i8 %state, 1"), std::nullopt);
  check(program("add i8 %state, %input",
                "%next = select i1 %condition, i8 %input, i8 0"), std::nullopt);
  check(program("add i8 %state, %input", "%next = select i1 %condition, i8 7, i8 3",
                "undef"), std::nullopt);
  check(program("add i8 %state, %input", "%next = select i1 %condition, i8 7, i8 3",
                "poison"), std::nullopt);
  check(program("add i8 %state, %input", "%next = select i1 %condition, i8 poison, i8 3"),
        std::nullopt);
  check(program("add i8 %state, %input", "%next = select i1 %condition, i8 7, i8 3",
                "0", false), std::nullopt); // The other input class cannot do arithmetic.

  // Returning builtins require their real schema and cannot lend a body or
  // noreturn promise to the added interpreter path.
  auto assertion = replace(program(), "  %condition =",
                            "  call void @__VERIFIER_assert(i32 1)\n  %condition =");
  check(replace(assertion, "declare void @__VERIFIER_assert(i32)",
                "define void @__VERIFIER_assert(i32 %x) { ret void }"), std::nullopt);
  auto malformed = replace(assertion, "declare void @__VERIFIER_assert(i32)",
                            "declare i32 @__VERIFIER_assert(i32)");
  check(replace(malformed, "call void @__VERIFIER_assert(i32 1)",
                "%ignored = call i32 @__VERIFIER_assert(i32 1)"), std::nullopt);
  check(replace(assertion, "declare void @__VERIFIER_assert(i32)",
                "declare void @__VERIFIER_assert(i32) noreturn"), std::nullopt);
  check(replace(program(), "declare i8 @__VERIFIER_nondet_uchar()",
                "declare i8 @__VERIFIER_nondet_uchar() noreturn"), std::nullopt);
  check(program() + R"(
@llvm.global_ctors = appending global [1 x {i32, ptr, ptr}]
  [{i32, ptr, ptr} {i32 65535, ptr @startup, ptr null}]
define void @startup() { call void @__VERIFIER_assert(i32 0) ret void }
)", std::nullopt);
  check(replace(program(), "declare i8 @__VERIFIER_nondet_uchar()",
                "module asm \".pushsection .init_array\\0A.popsection\"\n"
                "declare i8 @__VERIFIER_nondet_uchar()"), std::nullopt);
  check(replace(program(), "define i32 @main() {",
                "define i32 @main() personality ptr @personality {") +
            "\ndeclare i32 @personality(...)\n", std::nullopt);

  // None of the new admission restrictions disables legacy bitwise proofs.
  auto legacy = replace(assertion, "add i8 %state, %input", "xor i8 %state, %input");
  check(replace(legacy, "  %input =",
                "  %other = phi i8 [0, %entry], [%other, %join]\n  %input ="), 3);
  check(replace(program(), "declare i8 @__VERIFIER_nondet_uchar()",
                "@other = global i8 0\ndeclare i8 @__VERIFIER_nondet_uchar()"), std::nullopt);
  check(replace(legacy, "declare i8 @__VERIFIER_nondet_uchar()",
                "@other = global i8 0\ndeclare i8 @__VERIFIER_nondet_uchar()"), 3);
  check(replace(program(), "done: ret i32 0",
                "done: call void @abort() unreachable") +
            "\ndeclare void @abort() noreturn\n", 3);
}
