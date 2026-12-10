// Module runtime code is outside the explicit interpreter's entry walk.
#undef NDEBUG
#include "analysis/explicit_state.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <string>

static void check(llvm::StringRef suffix, bool proven, bool assembly = false) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic error;
  std::string source = std::string(R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
declare i8 @__VERIFIER_nondet_uchar()
declare void @__VERIFIER_error()
define i32 @main() {
entry: br label %loop
loop:
  %state = phi i8 [0, %entry], [%next, %body]
  %input = call i8 @__VERIFIER_nondet_uchar()
  %zero = icmp eq i8 %input, 0
  br i1 %zero, label %body, label %done
body:
  %next = xor i8 %state, 1
  br label %loop
done: ret i32 0
}
define void @runner() { call void @__VERIFIER_error() ret void }
)") + suffix.str();
  if (assembly)
    source.insert(source.find("declare"),
                  "module asm \".pushsection .init_array\\0A.quad runner\\0A.popsection\"\n");
  auto module = llvm::parseAssemblyString(source, error, ctx);
  if (!module)
    error.print("explicit_state_runtime", llvm::errs());
  assert(module && !llvm::verifyModule(*module, &llvm::errs()));
  auto result = vereda::analysis::explicitStates(*module->getFunction("main"));
  assert(result.has_value() == proven);
  if (proven)
    assert(*result == 2);
}

int main() {
  check("", true);
  check("@ordinary = global i32 0", true);
  for (const char *name : {"llvm.global_ctors", "llvm.global_dtors"})
    check(std::string("@") + name + R"( = appending global [1 x {i32, ptr, ptr}]
      [{i32, ptr, ptr} {i32 65535, ptr @runner, ptr null}])", false);
  for (const char *section : {".init_array", ".fini_array", ".ctors", ".dtors"})
    check(std::string("@hook = global ptr @runner, section \"") + section + "\"", false);
  check(R"(
    define ptr @resolve() { ret ptr @main }
    @chosen = ifunc i32 (), ptr @resolve
  )", false);
  check("", false, true);
}
