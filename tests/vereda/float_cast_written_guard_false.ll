; RUN: --ub-float-cast-overflow-check
; EXPECT: FAILED +\[main\.assertion\.1\].*floating-point conversion out of range
; EXPECT: ^VERIFICATION FAILED$
; The program's range is int's, too wide for the cast to signed char, so the
; cast keeps its check.
declare double @__VERIFIER_nondet_double()
declare void @use(i8)

define i32 @main() {
  %x = call double @__VERIFIER_nondet_double()
  %low = fcmp ogt double %x, 0xC1E0000000200000
  %high = fcmp olt double %x, 0x41E0000000000000
  %both = select i1 %low, i1 %high, i1 false
  br i1 %both, label %in, label %out

in:
  %y = fptosi double %x to i8
  call void @use(i8 %y)
  br label %out

out:
  ret i32 0
}
