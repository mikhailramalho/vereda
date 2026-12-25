; RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 8
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The Boolean accumulator guards its own update. It becomes true at n = 4.
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
target triple = "i386-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_uint()
declare void @reach_error()

define i32 @main() {
entry:
  %raw = call i32 @__VERIFIER_nondet_uint()
  %n = and i32 %raw, 7
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %latch ]
  %found = phi i1 [ false, %entry ], [ %update, %latch ]
  %more = icmp ult i32 %i, %n
  br i1 %more, label %body, label %exit
body:
  br i1 %found, label %latch, label %test
test:
  %hit = icmp eq i32 %i, 3
  br label %latch
latch:
  %update = phi i1 [ %found, %body ], [ %hit, %test ]
  %next = add i32 %i, 1
  br label %loop
exit:
  %bad = icmp ult i32 %n, 4
  %fail = and i1 %found, %bad
  br i1 %fail, label %error, label %done
error:
  call void @reach_error()
  unreachable
done:
  ret i32 0
}
