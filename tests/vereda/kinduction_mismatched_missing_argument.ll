; RUN: --k-induction --max-k-step 3
; RUN: --unwind 2 --no-unwinding-assertions
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; The missing formal is unknown to interval analysis and fresh in the walker.
; Express this in IR because the corresponding C call is undefined.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
@flag = global i32 0
declare void @__VERIFIER_assert(i32)
define void @set_flag(i32 %value) {
entry:
  store i32 %value, ptr @flag
  ret void
}
define i32 @main() {
entry:
  call void () @set_flag()
  br label %loop
loop:
  %value = load i32, ptr @flag
  %ok = icmp eq i32 %value, 0
  %condition = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %condition)
  br label %loop
}
