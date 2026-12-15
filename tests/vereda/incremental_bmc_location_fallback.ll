; No debug location still names the function, without a fictitious line 0.
; RUN: --incremental-bmc --max-k-step 3
; EXPECT: ^\[INFO\] Bound 1 too small: unwinding assertion loop 0 function main$
; EXPECT-NOT: Bound .*<unknown>|Bound .*line 0
; EXPECT: ^VERIFICATION SUCCESSFUL$
; u * u != 2 always holds, but the walker cannot fold it: the loop's
; iterations keep an open check, so the first bound stays cut outside the finite window.
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assert(i32)

define i32 @main() {
entry:
  %u = call i32 @__VERIFIER_nondet_uint()
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %loop ]
  %sq = mul i32 %u, %u
  %ok = icmp ne i32 %sq, 2
  %okarg = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %okarg)
  %next = add i32 %i, 1
  %more = icmp ult i32 %next, 3
  br i1 %more, label %loop, label %exit
exit:
  ret i32 0
}
