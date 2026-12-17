; RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
; EXPECT: Proved by k-induction
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The previous allocation can pass through a select. Only the fresh arm
; is ever observed.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

declare ptr @malloc(i64)
declare i1 @__VERIFIER_nondet_bool()
declare void @reach_error()

define i32 @main() {
entry:
  br label %loop
loop:
  %old = phi ptr [ null, %entry ], [ %chosen, %latch ]
  %fresh = call ptr @malloc(i64 4)
  %ok = icmp ne ptr %fresh, null
  br i1 %ok, label %body, label %exit
body:
  store i32 7, ptr %fresh
  %use = call i1 @__VERIFIER_nondet_bool()
  %saved = freeze ptr %old
  %chosen = select i1 %use, ptr %fresh, ptr %saved
  br i1 %use, label %read, label %latch
read:
  %value = load i32, ptr %chosen
  %bad = icmp ne i32 %value, 7
  br i1 %bad, label %error, label %latch
error:
  call void @reach_error()
  unreachable
latch:
  %more = call i1 @__VERIFIER_nondet_bool()
  br i1 %more, label %loop, label %exit
exit:
  ret i32 0
}
