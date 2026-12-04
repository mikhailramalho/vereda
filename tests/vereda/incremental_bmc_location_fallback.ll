; No debug location still names the function, without a fictitious line 0.
; RUN: --incremental-bmc --max-k-step 3
; EXPECT: ^\[INFO\] Bound 1 too small: unwinding assertion loop 0 \[main.assertion.2\] function main$
; EXPECT-NOT: Bound .*<unknown>|Bound .*line 0
; EXPECT: ^VERIFICATION SUCCESSFUL$
declare void @__VERIFIER_assert(i32)

define i32 @main() {
entry:
  call void @__VERIFIER_assert(i32 1)
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %loop ]
  %next = add i32 %i, 1
  %more = icmp ult i32 %next, 2
  br i1 %more, label %loop, label %exit
exit:
  ret i32 0
}
