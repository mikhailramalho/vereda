; A Boolean and a byte encode the same flag across a nondeterministic toggle.
; RUN: --incremental-bmc --k-induction --max-k-step 1 --property unreach-call
; EXPECT: Proved by k-induction at bound 1
; EXPECT: ^VERIFICATION SUCCESSFUL$
declare i32 @__VERIFIER_nondet_int()
declare void @reach_error()
define i32 @main() {
entry:
  br label %loop
loop:
  %flag = phi i1 [false, %entry], [%f, %body]
  %byte = phi i8 [0, %entry], [%b, %body]
  %zero = icmp eq i8 %byte, 0
  %bad = and i1 %flag, %zero
  br i1 %bad, label %error, label %body
body:
  %n = call i32 @__VERIFIER_nondet_int()
  %toggle = trunc i32 %n to i1
  %f = xor i1 %flag, %toggle
  %mask = zext i1 %toggle to i8
  %b = xor i8 %byte, %mask
  br label %loop
error:
  call void @reach_error()
  ret i32 0
}
