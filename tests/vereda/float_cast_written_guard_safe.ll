; RUN: --ub-float-cast-overflow-check
; EXPECT: ^VERIFICATION SUCCESSFUL$
; Any double above -129 and below 128 fits signed char once truncated.
declare double @__VERIFIER_nondet_double()
declare void @use(i8)

define i32 @main() {
  %x = call double @__VERIFIER_nondet_double()
  %low = fcmp ogt double %x, -1.290000e+02
  %high = fcmp olt double %x, 1.280000e+02
  %both = select i1 %low, i1 %high, i1 false
  br i1 %both, label %in, label %out

in:
  %y = fptosi double %x to i8
  call void @use(i8 %y)
  br label %out

out:
  ret i32 0
}
