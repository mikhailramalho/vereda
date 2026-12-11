; RUN: --k-induction --max-k-step 3
; RUN: --unwind 2 --no-unwinding-assertions
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; A missing pointer formal has the same unknown-address semantics as a
; nondet pointer. It is not fixed to null. The C equivalent is undefined.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
declare void @__VERIFIER_assert(i32)
define ptr @identity(ptr %value) {
entry:
  ret ptr %value
}
define i32 @main() {
entry:
  %pointer = call ptr () @identity()
  %is_null = icmp eq ptr %pointer, null
  %condition = zext i1 %is_null to i32
  call void @__VERIFIER_assert(i32 %condition)
  ret i32 0
}
