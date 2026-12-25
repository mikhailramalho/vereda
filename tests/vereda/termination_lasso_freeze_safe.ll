; RUN: --property termination --unwind 12
; EXPECT: ^TRUE$
; EXPECT-NOT: ^FALSE_TERMINATION$
; The twin of termination_lasso_freeze_false that always ends: n starts at
; most 7 and each turn takes one from it.
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %n0 = call i32 @__VERIFIER_nondet_int()
  %start = and i32 %n0, 7
  br label %loop
loop:
  %n = phi i32 [ %start, %entry ], [ %m, %body ]
  %k = freeze i32 %n
  %go = icmp ne i32 %k, 0
  br i1 %go, label %body, label %exit
body:
  %m = sub i32 %k, 1
  br label %loop
exit:
  ret i32 0
}
