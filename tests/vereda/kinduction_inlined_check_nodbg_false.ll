; Without debug locations, distinct source instructions still have distinct
; IDs, copied instructions share IDs, and the callee keeps its function name.
; RUN: --k-induction --max-k-step 6 --multi-property --no-summarize-array-loops
; EXPECT: ^VERIFICATION FAILED$
; EXPECT: FAILED +\[helper\.assertion\.1\]
; EXPECT: SUCCESS +\[helper\.assertion\.2\]
; EXPECT: Properties: 2 checked, 1 passed, 1 failed, 0 not checked
; EXPECT-NOT: \[main\.
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assume(i32)
declare void @__VERIFIER_assert(i32)

define void @helper(i32 %limit) {
entry:
  %n = call i32 @__VERIFIER_nondet_uint()
  %bounded = icmp ule i32 %n, 3
  %assumption = zext i1 %bounded to i32
  call void @__VERIFIER_assume(i32 %assumption)
  br label %header
header:
  %i = phi i32 [0, %entry], [%next, %body]
  %more = icmp ult i32 %i, %n
  br i1 %more, label %body, label %exit
body:
  %next = add i32 %i, 1
  %holds = icmp ule i32 %next, %limit
  %check = zext i1 %holds to i32
  call void @__VERIFIER_assert(i32 %check)
  %safe = icmp ule i32 %next, 3
  %other = zext i1 %safe to i32
  call void @__VERIFIER_assert(i32 %other)
  br label %header
exit:
  ret void
}
define i32 @main() {
  call void @helper(i32 3)
  call void @helper(i32 2)
  ret i32 0
}
