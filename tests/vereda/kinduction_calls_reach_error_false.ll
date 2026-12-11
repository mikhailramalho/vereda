; RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; A defined reach_error is still a property violation at its call boundary.
; Expanding its two calls must not replace that meaning by its harmless body.
source_filename = "kinduction_calls_reach_error_false.ll"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

declare i1 @__VERIFIER_nondet_bool()

define void @reach_error() {
entry:
  br label %loop
loop:
  %more = call i1 @__VERIFIER_nondet_bool()
  br i1 %more, label %loop, label %exit
exit:
  ret void
}

define i32 @main() {
entry:
  call void @reach_error()
  call void @reach_error()
  ret i32 0
}
