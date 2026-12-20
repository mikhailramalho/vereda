; RUN: --k-induction --property-file %S/properties/unreach-call.prp
; EXPECT: ^FALSE_REACH$
; EXPECT-NOT: ^TRUE$
@x = global i32 0
@y = global i32 0
declare i32 @__VERIFIER_nondet_int()
declare void @reach_error()

define i1 @bad() noinline {
entry:
  %loaded = load i32, ptr @x
  %a = freeze i32 %loaded
  %b = load i32, ptr @y
  %p = icmp eq i32 %a, 5
  %q = icmp eq i32 %b, 1
  %r = and i1 %p, %q
  ret i1 %r
}
define i32 @main() {
entry:
  br label %loop
loop:
  %input = call i32 @__VERIFIER_nondet_int()
  store i32 %input, ptr @y
  %other = call i32 @__VERIFIER_nondet_int()
  store i32 %other, ptr @x
  %bad = call i1 @bad()
  br i1 %bad, label %error, label %loop
error:
  call void @reach_error()
  unreachable
}
