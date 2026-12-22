; RUN:
; RUN: --fp2bv
; EXPECT: ^VERIFICATION SUCCESSFUL$
; A symbolic floating assumption excludes either signed zero.
declare double @__VERIFIER_nondet_double()
declare void @__VERIFIER_assume(double)
declare void @__VERIFIER_assert(i32)

define i32 @main() {
  %x = call double @__VERIFIER_nondet_double()
  call void @__VERIFIER_assume(double %x)
  %nz = fcmp une double %x, 0.0
  %ok = zext i1 %nz to i32
  call void @__VERIFIER_assert(i32 %ok)
  ret i32 0
}
