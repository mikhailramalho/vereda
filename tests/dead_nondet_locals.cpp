// Check that loader-created dead choices disappear without changing live or
// debug-visible choices, or source functions that use the reserved spelling.
#undef NDEBUG
#include "ir/load.h"
#include <llvm/IR/DebugInfo.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>

using namespace llvm;

static void check(StringRef body, unsigned expected, bool debugOnly = false) {
  int fd;
  SmallString<128> path;
  assert(!sys::fs::createTemporaryFile("vereda-dead-nondet", "ll", fd, path));
  {
    raw_fd_ostream out(fd, true);
    out << "target datalayout = \"e-p:64:64\"\n"
           "target triple = \"x86_64-unknown-linux-gnu\"\n" << body;
  }
  LLVMContext context;
  auto loaded = vereda::ir::load(path, context);
  if (!loaded) errs() << toString(loaded.takeError()) << '\n';
  assert(loaded && !verifyModule(**loaded, &errs()));
  unsigned count = 0;
  for (Function &f : **loaded)
    for (Instruction &inst : instructions(f))
      if (auto *call = dyn_cast<CallInst>(&inst))
        if (Function *callee = call->getCalledFunction(); callee &&
            callee->getName().starts_with("__VERIFIER_nondet_uninitialised.")) {
          ++count;
          if (debugOnly) {
            SmallVector<DbgVariableRecord *, 2> users;
            findDbgUsers(call, users);
            assert(call->use_empty() && !users.empty());
          }
        }
  assert(count == expected);
  assert(!sys::fs::remove(path));
}

int main() {
  // Neither of the stores alone dominates the load, so the initial choice
  // is inserted first. Promotion then proves it unused.
  check(R"(declare i1 @__VERIFIER_nondet_bool()
define i32 @main() {
 %slot = alloca i32
 %c = call i1 @__VERIFIER_nondet_bool()
 br i1 %c, label %yes, label %no
yes: store i32 1, ptr %slot
 br label %end
no: store i32 2, ptr %slot
 br label %end
end: %v = load i32, ptr %slot
 ret i32 %v
})", 0);
  check(R"(define i32 @main() {
 %slot = alloca i32
 %v = load i32, ptr %slot
 ret i32 %v
})", 1);
  // Pointer and FP choices are deliberately outside the integer-only cleanup.
  check(R"(declare i1 @__VERIFIER_nondet_bool()
define ptr @choose(i1 %c) {
 %slot = alloca ptr
 br i1 %c, label %yes, label %no
yes: store ptr null, ptr %slot
 br label %end
no: store ptr inttoptr (i64 7 to ptr), ptr %slot
 br label %end
end: %v = load ptr, ptr %slot
 ret ptr %v
}
define i32 @main() {
 %c = call i1 @__VERIFIER_nondet_bool()
 %unused = call ptr @choose(i1 %c)
 ret i32 0
})", 1);
  check(R"(declare i1 @__VERIFIER_nondet_bool()
define double @choose(i1 %c) {
 %slot = alloca double
 br i1 %c, label %yes, label %no
yes: store double 1.000000e+00, ptr %slot
 br label %end
no: store double 2.000000e+00, ptr %slot
 br label %end
end: %v = load double, ptr %slot
 ret double %v
}
define i32 @main() {
 %c = call i1 @__VERIFIER_nondet_bool()
 %unused = call double @choose(i1 %c)
 ret i32 0
})", 1);
  // An unused source call is not one of the calls the loader inserted.
  check(R"(declare i32 @__VERIFIER_nondet_uninitialised.i32()
define i32 @main() {
 %unused = call i32 @__VERIFIER_nondet_uninitialised.i32()
 ret i32 0
})", 1);
  check(R"(@effect = global i32 0
define i32 @__VERIFIER_nondet_uninitialised.i32() {
 store i32 42, ptr @effect
 ret i32 7
}
declare i1 @__VERIFIER_nondet_bool()
define i32 @choose(i1 %c) {
 %slot = alloca i32
 br i1 %c, label %yes, label %no
yes: store i32 1, ptr %slot
 br label %end
no: store i32 2, ptr %slot
 br label %end
end: %v = load i32, ptr %slot
 ret i32 %v
}
define i32 @main() {
 %unused = call i32 @__VERIFIER_nondet_uninitialised.i32()
 %c = call i1 @__VERIFIER_nondet_bool()
 %result = call i32 @choose(i1 %c)
 %v = load i32, ptr @effect
 ret i32 %v
})", 2);
  // Promotion leaves a copy's debug record even though no SSA use remains.
  check(R"(define i32 @main() !dbg !5 {
 %slot = alloca i32
 #dbg_declare(ptr %slot, !8, !DIExpression(), !10)
 %v = load i32, ptr %slot
 #dbg_value(i32 %v, !9, !DIExpression(), !10)
 ret i32 0
}
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!3, !4}
!0 = distinct !DICompileUnit(language: DW_LANG_C99, file: !1, producer: "test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "copy.c", directory: "/")
!2 = !DISubroutineType(types: !7)
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = !{i32 7, !"Dwarf Version", i32 5}
!5 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 1, type: !2, scopeLine: 1, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !6)
!6 = !{!8, !9}
!7 = !{!11}
!8 = !DILocalVariable(name: "source", scope: !5, file: !1, line: 1, type: !11)
!9 = !DILocalVariable(name: "copy", scope: !5, file: !1, line: 2, type: !11)
!10 = !DILocation(line: 2, column: 1, scope: !5)
!11 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
)", 1, true);
}
