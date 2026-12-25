; RUN: --property termination --incremental-bmc --k-induction --max-k-step 6
; EXPECT: ^FALSE_TERMINATION$
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; freeze of a value no admitted operation makes poison is that value: the
; state repeats once n is 1, 2 or 3.
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %n0 = call i32 @__VERIFIER_nondet_int()
  br label %loop
loop:
  %n = phi i32 [ %n0, %entry ], [ %m, %body ]
  %k = freeze i32 %n
  %go = icmp ne i32 %k, 0
  br i1 %go, label %body, label %exit
body:
  %m = and i32 %k, 3
  br label %loop
exit:
  ret i32 0
}
