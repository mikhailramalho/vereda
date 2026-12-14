; RUN: --k-induction --max-k-step 3 --no-summarize-array-loops
; EXPECT: Proved by k-induction
; EXPECT: ^VERIFICATION SUCCESSFUL$
; Both select arms preserve the original allocation. Keep the select
; explicit because the C frontend emits branches and a second PHI.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assert(i32)

define i32 @main() {
entry:
  %a = alloca [4 x i32]
  %other = alloca i32
  %r = call i32 @walk(ptr %a, ptr %other)
  ret i32 %r
}

define i32 @walk(ptr %a, ptr %other) noinline {
entry:
  %last = getelementptr i32, ptr %a, i32 3
  br label %header
header:
  %p = phi ptr [ %a, %entry ], [ %next, %body ]
  %n = call i32 @__VERIFIER_nondet_uint()
  %go = icmp ne i32 %n, 0
  br i1 %go, label %body, label %done
body:
  %ok = icmp ne ptr %p, %other
  %arg = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %arg)
  %reset = icmp eq ptr %p, %last
  %advanced = getelementptr i32, ptr %p, i32 1
  %next = select i1 %reset, ptr %a, ptr %advanced
  br label %header
done:
  ret i32 0
}
