; malloc's noalias and allocsize stay on the program's own definition, and on
; its calls, in optimized IR. Both calls return the same block, so p never holds 1.
; RUN: --incremental-bmc
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@pool = internal global i32 0

define noalias ptr @malloc(i64 %n) noinline allocsize(0) memory(none) {
  ret ptr @pool
}

define i32 @main() {
  %p = call noalias ptr @malloc(i64 4) allocsize(0)
  %q = call noalias ptr @malloc(i64 4) allocsize(0)
  store i32 1, ptr %p
  store i32 2, ptr %q
  %v = load i32, ptr %p
  %bad = icmp eq i32 %v, 1
  br i1 %bad, label %error, label %end

error:
  call void @__assert_fail(ptr null, ptr null, i32 0, ptr null)
  unreachable

end:
  ret i32 0
}

declare void @__assert_fail(ptr, ptr, i32, ptr) noreturn
