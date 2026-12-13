// Stage analysis: check exact comparison-only input partitions.
#include "analysis/explicit_state.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace llvm;
using namespace vereda;
static bool proves(std::string body, unsigned width, std::string globals = "") {
  LLVMContext context;
  SMDiagnostic error;
  std::string type = "i" + std::to_string(width);
  std::string text = globals + "\ndeclare " + type + " @__VERIFIER_nondet_uint()\n"
      "declare void @__VERIFIER_error()\ndefine void @main() {\nentry: br label %loop\n"
      "loop:\n %x = call " + type + " @__VERIFIER_nondet_uint()\n" + body +
      "\nexit: ret void\nbad: call void @__VERIFIER_error()\n br label %loop\n}\n";
  auto module = parseAssemblyString(text, error, context);
  if (!module) { error.print("explicit input test", errs()); std::abort(); }
  return analysis::explicitStates(*module->getFunction("main")).has_value();
}
static void require(bool value) { if (!value) std::abort(); }
int main() {
  unsigned cases = 0;
  // Every ordered pair of endpoints at small widths. The open interval must
  // contain an error exactly when enumeration says it contains a bitvector.
  for (unsigned width = 1; width <= 5; ++width)
    for (bool sign : {false, true}) {
      unsigned size = 1u << width;
      for (unsigned lo = 0; lo < size; ++lo)
        for (unsigned hi = lo; hi < size; ++hi) {
          auto value = [&](unsigned ordered) {
            return std::to_string(sign ? (ordered + size / 2) % size : ordered);
          };
          std::string t = "i" + std::to_string(width), order = sign ? "s" : "u";
          std::string body = " %lower = icmp " + order + "le " + t + " %x, " + value(lo) +
            "\n br i1 %lower, label %exit, label %upper\nupper:\n %higher = icmp " + order +
            "ge " + t + " %x, " + value(hi) +
            "\n br i1 %higher, label %exit, label %bad";
          bool any = false;
          for (unsigned x = 0; x < size; ++x) any |= lo < x && x < hi;
          require(proves(body, width) == !any);
          ++cases;
        }
    }
  for (unsigned width : {8u, 32u, 64u})
    for (bool sign : {false, true}) {
      uint64_t max = width == 64 ? UINT64_MAX : (uint64_t(1) << width) - 1;
      uint64_t minimum = sign ? uint64_t(1) << (width - 1) : 0;
      uint64_t maximum = sign ? minimum - 1 : max;
      for (bool upper : {false, true})
        for (unsigned gap : {1u, 2u}) {
          uint64_t lo = upper ? maximum - gap : minimum;
          uint64_t hi = upper ? maximum : minimum + gap;
          std::string t = "i" + std::to_string(width), order = sign ? "s" : "u";
          std::string body = " %lower = icmp " + order + "le " + t + " %x, " +
              std::to_string(lo) + "\n br i1 %lower, label %exit, label %upper\nupper:\n"
              " %higher = icmp " + order + "ge " + t + " %x, " + std::to_string(hi) +
              "\n br i1 %higher, label %exit, label %bad";
          require(proves(body, width) == (gap == 1));
          ++cases;
        }
    }
  // Computed comparison values cannot refine an abstract interval.
  require(!proves(" %state = xor i8 1, 2\n %cmp = icmp ult i8 %x, %state\n"
                  " br i1 %cmp, label %exit, label %loop", 8));
  // Mixed order declines the new proof even when each comparison is safe.
  require(!proves(" %a = icmp slt i8 %x, 1\n %b = icmp ult i8 %x, 1\n"
                  " br i1 %a, label %exit, label %next\nnext:\n"
                  " br i1 %b, label %exit, label %loop", 8));
  // The old equality proof ignores unrelated signed/unsigned state comparisons.
  require(proves(" %a = icmp slt i8 1, 2\n %b = icmp ult i8 1, 2\n"
                 " %eq = icmp eq i8 %x, 3\n br i1 %eq, label %loop, label %exit", 8));

  std::string relational = " %lt = icmp ult i8 %x, 3\n br i1 %lt, label %exit, label %equal\n"
      "equal:\n %eq = icmp eq i8 %x, 3\n br i1 %eq, label %loop, label %exit";
  require(proves(relational, 8));
  for (auto section : {".init_array", ".fini_array", ".ctors", ".dtors"})
    require(!proves(relational, 8, "@runner = global ptr null, section \"" +
                    std::string(section) + "\""));
  require(!proves(relational, 8, "module asm \"nop\""));
  require(!proves(" call void @helper()\n" + relational, 8,
                  "define void @helper() { ret void }"));
  require(!proves(" call void @__VERIFIER_assume(i8 1)\n" + relational, 8,
                  "declare void @__VERIFIER_assume(i8)"));
  require(!proves(" call void @__VERIFIER_assume(i32 1) [ \"deopt\"(i32 0) ]\n" +
                  relational, 8, "declare void @__VERIFIER_assume(i32)"));
  require(!proves(" call void @__VERIFIER_assume(i32 1)\n" + relational, 8,
                  "define void @__VERIFIER_assume(i32 %a) { ret void }"));
  require(!proves(" call void @__VERIFIER_assume(i32 1)\n" + relational, 8,
                  "declare void @__VERIFIER_assume(i32) noreturn"));
  require(!proves(" %p = icmp samesign ult i8 %x, 3\n"
                  " br i1 %p, label %exit, label %loop", 8));
  // Abstract representatives cannot be written into state or computed on.
  require(!proves(" %p = icmp ult i8 %x, 3\n %v = xor i8 %x, 1\n"
                  " br i1 %p, label %exit, label %loop", 8));
  require(!proves(" %p = icmp ult i8 %x, 3\n store i8 %x, ptr @state\n"
                  " br i1 %p, label %exit, label %loop", 8, "@state = global i8 0"));
  require(!proves(" %p = icmp ult i32 %x, 3\n"
                  " br i1 %p, label %exit, label %stop\nstop:\n"
                  " call void @exit(i32 %x)\n br label %loop", 32,
                  "declare void @exit(i32)"));
  require(proves(" %p = icmp ult i32 %x, 3\n"
                 " br i1 %p, label %exit, label %stop\nstop:\n"
                 " call void @_Exit(i32 0)\n br label %loop", 32,
                 "declare void @_Exit(i32)"));
  // Different prefix lengths and widths, including a path bypassing the
  // loop. Only the inner read's two equality classes reach the header.
  auto prefix = [](StringRef bypass, StringRef after, bool expected) {
    LLVMContext context;
    SMDiagnostic error;
    std::string text = R"(
      declare i8 @__VERIFIER_nondet_uchar()
      declare i32 @__VERIFIER_nondet_int()
      declare void @reach_error()
      define void @main() {
      entry:
        %x = call i8 @__VERIFIER_nondet_uchar()
        %go = icmp eq i8 %x, 3
        br i1 %go, label %start, label %skip
      skip:
        )" + bypass.str() + R"(
        ret void
      start:
        %y = call i32 @__VERIFIER_nondet_int()
        call void @react(i32 %y)
        )" + after.str() + R"(
        ret void
      }
      define void @react(i32 %y) {
      entry: br label %loop
      loop:
        %i = call i8 @__VERIFIER_nondet_uchar()
        %again = icmp eq i8 %i, 1
        br i1 %again, label %loop, label %exit
      exit:
        %test = icmp eq i32 %y, 5
        br i1 %test, label %done, label %other
      other: br label %done
      done: ret void
      }
    )";
    auto module = parseAssemblyString(text, error, context);
    if (!module) { error.print("prefix test", errs()); std::abort(); }
    auto states = analysis::explicitStates(*module->getFunction("main"));
    require(expected ? states == 2 : !states);
  };
  prefix("", "", true);
  prefix("call void @reach_error()", "", false);
  prefix("", "call void @reach_error()", false);
  prefix("", "call void @react(i32 0)", false);
  std::cout << cases << " exhaustive interval cases passed\n";
}
