; RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
; EXPECT: Inductive step k = 1 inconclusive \(historical allocation\)
; EXPECT: ^VERIFICATION FAILED$
; The selected older generation is observed on iteration six.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

declare ptr @malloc(i64)
declare void @reach_error()

define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %latch ]
  %old = phi ptr [ null, %entry ], [ %fresh, %latch ]
  %fresh = call ptr @malloc(i64 4)
  %ok = icmp ne ptr %fresh, null
  br i1 %ok, label %body, label %exit
body:
  store i32 %i, ptr %fresh
  %use = icmp eq i32 %i, 5
  %chosen = select i1 %use, ptr %old, ptr %fresh
  %value = load i32, ptr %chosen
  %bad = icmp ne i32 %value, %i
  br i1 %bad, label %error, label %latch
error:
  call void @reach_error()
  unreachable
latch:
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
