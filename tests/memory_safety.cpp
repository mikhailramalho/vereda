// Exercise the sufficient proof directly, before optimization can hide a
// rejected access. Assertions stay enabled in Release builds.
#undef NDEBUG
#include "analysis/memory_safety.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <string>

using namespace llvm;

static void check(StringRef body, bool expected, unsigned bits = 64, StringRef extraLayout = "") {
  LLVMContext context;
  SMDiagnostic error;
  std::string text = "target datalayout = \"e-p:" + std::to_string(bits) + ":" +
                     std::to_string(bits) + extraLayout.str() + "\"\n" + body.str();
  auto module = parseAssemblyString(text, error, context);
  if (!module) error.print("memory_safety", errs());
  assert(module && !verifyModule(*module, &errs()));
  bool proved = vereda::analysis::provesMemorySafety(*module->getFunction("main"));
  if (proved != expected)
    errs() << "Expected " << expected << ", got " << proved << " for " << bits
           << "-bit IR:\n" << *module;
  assert(proved == expected);
}

int main(int argc, char **argv) {
  // The audit mode consumes already-prepared IR without running passes again.
  if (argc == 2) {
    LLVMContext context;
    SMDiagnostic error;
    auto module = parseAssemblyFile(argv[1], error, context);
    if (!module || verifyModule(*module, &errs()) || !module->getFunction("main"))
      return 2;
    outs() << (vereda::analysis::provesMemorySafety(*module->getFunction("main"))
                   ? "PROVED\n" : "UNPROVED\n");
    return 0;
  }
  check("define i32 @main() { entry: br label %loop\nloop: br label %loop }", true);
  for (unsigned bits : {32u, 64u}) {
    check(R"(declare void @__vereda_uninitialised(ptr)
define i32 @main() {
 %a = alloca [4 x i8], align 16
 call void @__vereda_uninitialised(ptr %a)
 store i32 42, ptr %a, align 4
 %v = load i32, ptr %a, align 4
 ret i32 %v
})", true, bits);
    check("define i32 @main() { %a = alloca i8, align 1\n"
          "store i32 0, ptr %a, align 1\nret i32 0 }", false, bits);
    check("define i32 @main() { %a = alloca [8 x i8], align 1\n"
          "store i32 0, ptr %a, align 4\nret i32 0 }", false, bits);
    // Static lifetime, initialized local definitions only. Constant-expression
    // byte GEPs obey the same extent and alignment rules as instructions.
    check("@g = internal global i32 0\n"
          "define i32 @main() { store volatile i32 7, ptr @g\nret i32 0 }", true, bits);
    check("@g = internal global [16 x i8] zeroinitializer, align 8\n"
          "define i32 @main() { store volatile i32 7, ptr getelementptr (i8, ptr @g, i64 4), align 4\nret i32 0 }", true, bits);
    check("@g = internal global [16 x i8] zeroinitializer, align 8\n"
          "define i32 @main() { store i32 7, ptr getelementptr (i8, ptr @g, i64 14), align 1\nret i32 0 }", false, bits);
    check("@g = internal global [16 x i8] zeroinitializer, align 8\n"
          "define i32 @main() { store i8 7, ptr getelementptr (i8, ptr @g, i64 16)\nret i32 0 }", false, bits);
    check("@g = internal global [16 x i8] zeroinitializer, align 8\n"
          "define i32 @main() { store i32 7, ptr getelementptr (i8, ptr @g, i64 2), align 4\nret i32 0 }", false, bits);
    check("@g = internal global [16 x i8] zeroinitializer, align 8\n"
          "define i32 @main() { %p = getelementptr i8, ptr @g, i64 17\n"
          "%q = getelementptr i8, ptr %p, i64 -13\nstore i32 0, ptr %q\nret i32 0 }", false, bits);
    check("declare void @unknown(ptr)\n@g = internal global i32 0\n"
          "define i32 @main() { call void @unknown(ptr @g)\nret i32 0 }", false, bits);
    check("declare void @llvm.lifetime.end.p0(i64, ptr nocapture)\n"
          "@g = internal global i32 0\n"
          "define i32 @main() { %a = alloca i32\n"
          "call void @llvm.lifetime.end.p0(i64 4, ptr %a)\n"
          "store i32 1, ptr @g\nret i32 0 }", false, bits);
    for (StringRef definition : {"external global i32", "global i32 0",
                                 "internal constant i32 0", "internal thread_local global i32 0",
                                 "internal externally_initialized global i32 0",
                                 "internal global i32 0, section \"device\"",
                                 "internal global ptr null"})
      check("@g = " + definition.str() + "\n"
            "define i32 @main() { %x = load i32, ptr @g\nret i32 %x }", false, bits);
    std::string max = bits == 32 ? "2147483647" : "9223372036854775807";
    std::string over = bits == 32 ? "2147483648" : "9223372036854775808";
    check("define i32 @main() { %a = alloca [" + max + " x i8]\nret i32 0 }", true, bits);
    check("define i32 @main() { %a = alloca [" + over + " x i8]\nret i32 0 }", false, bits);
    check("define i32 @main() { %a = alloca [18446744073709551615 x i8]\nret i32 0 }", false, bits);
    check("@g = internal global [" + max + " x i8] zeroinitializer\n"
          "define i32 @main() { %x = load i8, ptr @g\nret i32 0 }", true, bits);
    check("@g = internal global [" + over + " x i8] zeroinitializer\n"
          "define i32 @main() { %x = load i8, ptr @g\nret i32 0 }", false, bits);
    std::string wrapped = bits == 32 ? "4294967300" : "18446744073709551620";
    check("@g = internal global [16 x i8] zeroinitializer, align 8\n"
          "define i32 @main() { store i32 0, ptr getelementptr (i8, ptr @g, i128 " +
          wrapped + "), align 4\nret i32 0 }", false, bits);
    std::string prefix = "define i32 @main() { %a = alloca [16 x i8], align 8\n";
    check(prefix + "%p = getelementptr i8, ptr %a, i64 4\n"
          "store i32 7, ptr %p, align 4\n%v = load i32, ptr %p, align 4\nret i32 %v }",
          true, bits);
    // One-past pointers may be formed and brought back, but not accessed.
    check(prefix + "%p = getelementptr inbounds i8, ptr %a, i64 16\n"
          "%q = getelementptr inbounds i8, ptr %p, i64 -12\n"
          "store i32 7, ptr %q, align 4\nret i32 0 }", true, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i64 16\nret i32 0 }", true, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i64 16\n"
          "store i8 7, ptr %p, align 1\nret i32 0 }", false, bits);
    // Checking only the final pointer would incorrectly admit this prefix.
    check(prefix + "%p = getelementptr inbounds i8, ptr %a, i64 17\n"
          "%q = getelementptr inbounds i8, ptr %p, i64 -13\n"
          "store i32 7, ptr %q, align 4\nret i32 0 }", false, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i64 -1\nret i32 0 }", false, bits);
    std::string truncated = bits == 32 ? "4294967300" : "18446744073709551620";
    check(prefix + "%p = getelementptr i8, ptr %a, i128 " + truncated +
          "\nstore i32 7, ptr %p, align 4\nret i32 0 }", false, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i128 4\n"
          "store i32 7, ptr %p, align 4\nret i32 0 }", true, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i64 14\n"
          "store i32 7, ptr %p, align 1\nret i32 0 }", false, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i64 2\n"
          "store i32 7, ptr %p, align 4\nret i32 0 }", false, bits);
    check(prefix + "%p = getelementptr i8, ptr %a, i64 4\n"
          "store i32 7, ptr %p, align 8\nret i32 0 }", false, bits);
    check("declare void @llvm.lifetime.end.p0(i64, ptr nocapture)\n" + prefix +
          "%p = getelementptr i8, ptr %a, i64 4\n"
          "call void @llvm.lifetime.end.p0(i64 16, ptr %a)\n"
          "store i32 7, ptr %p, align 4\nret i32 0 }", false, bits);
    check("declare void @unknown(ptr)\n" + prefix +
          "%p = getelementptr i8, ptr %a, i64 4\n"
          "call void @unknown(ptr %p)\nret i32 0 }", false, bits);
    check("define i32 @main(i64 %i) { %a = alloca [16 x i8], align 8\n"
          "%p = getelementptr i8, ptr %a, i64 %i\nret i32 0 }", false, bits);
    check("define i32 @main() { %a = alloca [" + max + " x i8]\n"
          "%p = getelementptr i8, ptr %a, i64 " + max + "\n"
          "%q = getelementptr i8, ptr %p, i64 1\nret i32 0 }", false, bits);
  }
  check("define i32 @main() { %a = alloca [16 x i8], align 8\n"
        "%p = getelementptr i8, ptr %a, i64 4\n"
        "store i32 7, ptr %p, align 4\nret i32 0 }", false, 64, ":64:32");
  // Long chains use iterative traversal and a per-function numeric memo.
  std::string chain = "define i32 @main() { %a = alloca [4 x i8], align 4\n";
  std::string previous = "%a";
  for (unsigned i = 0; i < 10000; ++i) {
    std::string next = "%p" + std::to_string(i);
    chain += next + " = getelementptr i8, ptr " + previous + ", i64 " +
             (i % 2 ? "-1\n" : "1\n");
    previous = next;
  }
  check(chain + "store i32 7, ptr " + previous + ", align 4\nret i32 0 }", true);
  check("declare void @__vereda_uninitialised(ptr byval(i32))\n"
        "define i32 @main() { %a = alloca i8\ncall void @__vereda_uninitialised(ptr byval(i32) %a)\nret i32 0 }", false);
  check("declare void @__vereda_uninitialised(ptr captures(none)) memory(argmem: write)\n"
        "define i32 @main() { %a = alloca i32\ncall void @__vereda_uninitialised(ptr %a) nounwind\nret i32 0 }", true);
  // Preferred alignment does not change byte stride. LLVM 23 itself rejects
  // a non-byte ABI alignment before the analysis can see the module.
  check("define i32 @main() { %a = alloca [4 x i8], align 16\n"
        "store i32 0, ptr %a, align 4\nret i32 0 }", true, 64, "-i8:8:16");
  {
    LLVMContext context;
    SMDiagnostic error;
    auto bad = parseAssemblyString("target datalayout = \"e-p:64:64-i8:16\"\n"
                                   "define i32 @main() { ret i32 0 }", error, context);
    assert(!bad);
  }
  check("define i32 @main() { %a = alloca [8 x i64]\nret i32 0 }", false);
  check("define i32 @main() { %a = alloca i8, i64 2\nret i32 0 }", false);
  check("define i32 @main() { %a = alloca ptr\nstore ptr null, ptr %a\nret i32 0 }", false);
  check("define i32 @main() { %a = alloca i32\n%b = getelementptr i32, ptr %a, i32 0\nret i32 0 }", false);
  check("declare void @llvm.lifetime.end.p0(i64, ptr nocapture)\n"
        "define i32 @main() { %a = alloca i32\ncall void @llvm.lifetime.end.p0(i64 4, ptr %a)\nret i32 0 }", false);
  check("declare void @free(ptr)\ndefine i32 @main() { call void @free(ptr null)\nret i32 0 }", false);
  check("declare i32 @unknown() readnone\ndefine i32 @main() { %v = call i32 @unknown()\nret i32 %v }", false);
  check("define void @__vereda_check_deref() { ret void }\n"
        "define i32 @main() { call void @__vereda_check_deref()\nret i32 0 }", false);
  check("@llvm.global_ctors = appending global [1 x {i32,ptr,ptr}] [{i32,ptr,ptr} {i32 65535, ptr @init, ptr null}]\n"
        "define void @init() { ret void }\ndefine i32 @main() { ret i32 0 }", false);
  check("define i32 @leaf(i32 %v) { %a = alloca i32\nstore i32 %v, ptr %a\n%r = load i32, ptr %a\nret i32 %r }\n"
        "define i32 @middle() { %r = call i32 @leaf(i32 7)\nret i32 %r }\n"
        "define i32 @main() { %r = call i32 @middle()\nret i32 %r }", true);
  check("declare i32 @unknown()\ndefine i32 @leaf() { %r = call i32 @unknown()\nret i32 %r }\n"
        "define i32 @middle() { %r = call i32 @leaf()\nret i32 %r }\n"
        "define i32 @main() { %r = call i32 @middle()\nret i32 %r }", false);
  check("define i32 @leaf(ptr %p) { ret i32 0 }\n"
        "define i32 @main() { %a = alloca i32\n%r = call i32 @leaf(ptr %a)\nret i32 %r }", false);
}
