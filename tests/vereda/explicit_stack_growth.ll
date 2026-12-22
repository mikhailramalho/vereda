; From #1790
; RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
; EXPECT: ^FAILED CHECK: assertion$
; Equal arguments and globals do not mean equal stacks.
declare i32 @__VERIFIER_nondet_uint()
declare void @reach_error()
@last = global i32 0
define i32 @grow() {
  %x = call i32 @__VERIFIER_nondet_uint()
  %stop = icmp eq i32 %x, 0
  br i1 %stop, label %base, label %more
more:
  %a = call i32 @grow()
  store i32 %a, ptr @last
  %result = add i32 %a, 1
  ret i32 %result
base:
  ret i32 0
}
define i32 @main() {
  %n = call i32 @grow()
  %bad = icmp eq i32 %n, 8
  br i1 %bad, label %error, label %exit
error:
  call void @reach_error()
  br label %exit
exit:
  ret i32 0
}
