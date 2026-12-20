; EXPECT: ^VERIFICATION SUCCESSFUL$
; The two valid stores straddle the pointer-width boundary and reach different columns.
; The almost-address-space-sized source is a sparse SMT array, not host storage.
; It ends 104 bytes short of the room between the first and last pages, where
; no object lies (2^64 - 8192 bytes), leaving the slack Memory::allocate counts
; per object: the last element and the one 693 past it, which wraps to offset 8.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
%entry = type { i32, i32, i32 }
@a = global [1537228672809128610 x %entry] zeroinitializer
declare void @__VERIFIER_assert(i1)
declare i64 @__VERIFIER_nondet_ulonglong()
declare void @__VERIFIER_assume(i1)
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i64 [1537228672809128609, %entry], [%inc, %body]
  %more = icmp ult i64 %i, 1537228672809129303
  br i1 %more, label %body, label %exit
body:
  %p = getelementptr [1537228672809128610 x %entry], ptr @a, i64 0, i64 %i, i32 0
  store i32 42, ptr %p
  %inc = add i64 %i, 693
  br label %loop
exit:
  %r = call i64 @__VERIFIER_nondet_ulonglong()
  %zero = icmp eq i64 %r, 0
  call void @__VERIFIER_assume(i1 %zero)
  %q = getelementptr [1537228672809128610 x %entry], ptr @a, i64 0, i64 %r, i32 2
  %v = load i32, ptr %q
  %ok = icmp eq i32 %v, 42
  call void @__VERIFIER_assert(i1 %ok)
  ; The wrapped SCEV step is 8, which is not a multiple of the layout stride.
  store i32 0, ptr %q
  br label %step_loop
step_loop:
  %j = phi i64 [0, %exit], [%jnext, %step_body]
  %jmore = icmp ult i64 %j, 3074457345618258604
  br i1 %jmore, label %step_body, label %finish
step_body:
  %jp = getelementptr [1537228672809128610 x %entry], ptr @a, i64 0, i64 %j, i32 0
  store i32 42, ptr %jp
  %jnext = add i64 %j, 1537228672809129302
  br label %step_loop
finish:
  %final = load i32, ptr %q
  %finalok = icmp eq i32 %final, 42
  call void @__VERIFIER_assert(i1 %finalok)
  ret i32 0
}
