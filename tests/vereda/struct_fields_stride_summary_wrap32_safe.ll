; EXPECT: ^VERIFICATION SUCCESSFUL$
; The two valid stores straddle the pointer-width boundary and reach different columns.
; The almost-address-space-sized source is a sparse SMT array, not host storage.
; It ends 104 bytes short of the room between the first and last pages, where
; no object lies (2^32 - 8192 bytes), leaving the slack Memory::allocate counts
; per object: the last element and the one 693 past it, which wraps to offset 8.
target datalayout = "e-p:32:32-i64:64-n8:16:32:64-S128"
target triple = "i386-unknown-linux-gnu"
%entry = type { i32, i32, i32 }
@a = global [357913250 x %entry] zeroinitializer
declare void @__VERIFIER_assert(i1)
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assume(i1)
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [357913249, %entry], [%inc, %body]
  %more = icmp ult i32 %i, 357913943
  br i1 %more, label %body, label %exit
body:
  %p = getelementptr [357913250 x %entry], ptr @a, i32 0, i32 %i, i32 0
  store i32 42, ptr %p
  %inc = add i32 %i, 693
  br label %loop
exit:
  %r = call i32 @__VERIFIER_nondet_uint()
  %zero = icmp eq i32 %r, 0
  call void @__VERIFIER_assume(i1 %zero)
  %q = getelementptr [357913250 x %entry], ptr @a, i32 0, i32 %r, i32 2
  %v = load i32, ptr %q
  %ok = icmp eq i32 %v, 42
  call void @__VERIFIER_assert(i1 %ok)
  ; The wrapped SCEV step is 8, which is not a multiple of the layout stride.
  store i32 0, ptr %q
  br label %step_loop
step_loop:
  %j = phi i32 [0, %exit], [%jnext, %step_body]
  %jmore = icmp ult i32 %j, 715827884
  br i1 %jmore, label %step_body, label %finish
step_body:
  %jp = getelementptr [357913250 x %entry], ptr @a, i32 0, i32 %j, i32 0
  store i32 42, ptr %jp
  %jnext = add i32 %j, 357913942
  br label %step_loop
finish:
  %final = load i32, ptr %q
  %finalok = icmp eq i32 %final, 42
  call void @__VERIFIER_assert(i1 %finalok)
  ret i32 0
}
