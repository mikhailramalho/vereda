; RUN: --k-induction --max-k-step 3 --multi-property
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT: SUCCESS +\[f\.division-by-zero\.1\]
; EXPECT-NOT: \[f\.division-by-zero\.2\]
; EXPECT: Properties: 1 checked, 1 passed, 0 failed, 0 not checked
; A defined sanitizer handler lets the callee be copied, while the walker
; still intercepts the handler. Each copy has a different divisor SSA value.
@type = constant { i16, i16, [6 x i8] } { i16 0, i16 11, [6 x i8] c"'int'\00" }
@data = global { { ptr, i32, i32 }, ptr } { { ptr, i32, i32 } zeroinitializer, ptr @type }
@result = global i32 0
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assume(i32)
define void @__ubsan_handle_divrem_overflow_abort(ptr %info, i64 %x, i64 %d) {
  ret void
}
define void @f(i32 %x) {
entry:
  %n = call i32 @__VERIFIER_nondet_uint()
  %bounded = icmp ule i32 %n, 1
  %assumption = zext i1 %bounded to i32
  call void @__VERIFIER_assume(i32 %assumption)
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %cont]
  %more = icmp ult i32 %i, %n
  br i1 %more, label %body, label %exit
body:
  %d = call i32 @__VERIFIER_nondet_uint()
  %range = icmp ule i32 %d, 1
  %condition = zext i1 %range to i32
  call void @__VERIFIER_assume(i32 %condition)
  %odd = and i32 %d, 1
  call void @__VERIFIER_assume(i32 %odd)
  %zero = icmp eq i32 %d, 0
  br i1 %zero, label %handler, label %cont
handler:
  %wide = zext i32 %d to i64
  call void @__ubsan_handle_divrem_overflow_abort(ptr @data, i64 12, i64 %wide)
  unreachable
cont:
  %q = udiv i32 %x, %d
  store i32 %q, ptr @result
  %next = add i32 %i, 1
  %again = icmp ult i32 %next, %n
  br i1 %again, label %loop, label %exit
exit:
  ret void
}
define i32 @main() {
  call void @f(i32 12)
  call void @f(i32 24)
  ret i32 0
}
