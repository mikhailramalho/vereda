; RUN: --k-induction --max-k-step 3
; RUN: --unwind 2 --no-unwinding-assertions
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; Each activation chooses a new value for a missing formal. Reusing the
; formal's first value would hide this violation. The C equivalent is undefined.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
declare void @__VERIFIER_assert(i32)
define i32 @identity(i32 %value) {
entry:
  ret i32 %value
}
define i32 @main() {
entry:
  %first = call i32 () @identity()
  %second = call i32 () @identity()
  %same = icmp eq i32 %first, %second
  %condition = zext i1 %same to i32
  call void @__VERIFIER_assert(i32 %condition)
  ret i32 0
}
