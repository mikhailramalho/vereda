; RUN: --k-induction --max-k-step 3
; EXPECT: ^VERIFICATION UNKNOWN
; EXPECT: malformed allocation call in induction
; The malformed call is beyond the base bound but visible to the write scan.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

declare void @malloc()

declare i32 @__VERIFIER_nondet_uint()

define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %latch ]
  %late = icmp eq i32 %i, 10
  br i1 %late, label %bad, label %latch
bad:
  call void @malloc()
  br label %latch
latch:
  %next = add i32 %i, 1
  %more = icmp ult i32 %next, 20
  %choice = call i32 @__VERIFIER_nondet_uint()
  %chosen = icmp ne i32 %choice, 0
  %again = and i1 %more, %chosen
  br i1 %again, label %loop, label %exit
exit:
  ret i32 0
}
