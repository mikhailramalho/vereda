; RUN: --k-induction --property-file %S/properties/unreach-call.prp
; EXPECT: Finite loop state closure excludes all error calls
; EXPECT: ^TRUE$
@x = global i32 0
@y = global i32 0
declare i32 @__VERIFIER_nondet_int()
declare void @reach_error()

define void @copy() noinline {
entry:
  %v = load i32, ptr @x
  %f = freeze i32 %v
  store i32 %f, ptr @y
  ret void
}
define i1 @mismatch() noinline {
entry:
  %a = load i32, ptr @x
  %b = load i32, ptr @y
  %bad = icmp ne i32 %a, %b
  ret i1 %bad
}
define i32 @main() {
entry:
  br label %loop
loop:
  %input = call i32 @__VERIFIER_nondet_int()
  store i32 %input, ptr @x
  call void @copy()
  %bad = call i1 @mismatch()
  br i1 %bad, label %error, label %loop
error:
  call void @reach_error()
  unreachable
}
