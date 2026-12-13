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
  // Check mixed predicates against enumeration, including a literal on the
  // left. In unsigned order the signed test can change inside a literal gap.
  for (unsigned width = 1; width <= 5; ++width) {
    unsigned size = 1u << width;
    std::string t = "i" + std::to_string(width);
    for (unsigned a = 0; a < size; ++a)
      for (unsigned b = 0; b < size; ++b) {
        std::string body = " %lower = icmp ult " + t + " " + std::to_string(a) +
            ", %x\n br i1 %lower, label %upper, label %exit\nupper:\n"
            " %higher = icmp slt " + t + " %x, " + std::to_string(b) +
            "\n br i1 %higher, label %bad, label %exit";
        auto signedValue = [size](int x) {
          return x < int(size / 2) ? x : x - int(size);
        };
        bool any = false;
        for (unsigned x = 0; x < size; ++x)
          any |= a < x && signedValue(x) < signedValue(b);
        require(proves(body, width) == !any);
        ++cases;
      }
  }
  // Even a one-element gap or the sign boundary must not count as a literal
  // when the path continues to the next header.
  require(!proves(" %a = icmp sge i8 %x, -127\n %b = icmp ult i8 %x, 1\n"
                  " br i1 %a, label %exit, label %loop", 8));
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
  std::cout << cases << " exhaustive interval cases passed\n";
}
