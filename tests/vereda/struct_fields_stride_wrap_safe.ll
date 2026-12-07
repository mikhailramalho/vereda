; EXPECT: ^VERIFICATION SUCCESSFUL$
; All four allowed element indices wrap to valid byte offsets in this stack array.
; Keep the index symbolic so GEP eligibility sees the actual struct stride.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
%entry = type { i32, i32, i32 }
declare i64 @__VERIFIER_nondet_ulonglong()
declare void @__VERIFIER_assume(i1)
declare void @__VERIFIER_assert(i1)
define i32 @main() {
  %a = alloca [4 x %entry], align 4
  %p0 = getelementptr [4 x %entry], ptr %a, i64 0, i64 0, i32 1
  %p1 = getelementptr [4 x %entry], ptr %a, i64 0, i64 1, i32 0
  %p2 = getelementptr [4 x %entry], ptr %a, i64 0, i64 1, i32 2
  %p3 = getelementptr [4 x %entry], ptr %a, i64 0, i64 2, i32 1
  store i32 10, ptr %p0
  store i32 20, ptr %p1
  store i32 30, ptr %p2
  store i32 40, ptr %p3
  %index = call i64 @__VERIFIER_nondet_ulonglong()
  %c0 = icmp eq i64 %index, 0
  %c1 = icmp eq i64 %index, 1537228672809129302
  %c2 = icmp eq i64 %index, 3074457345618258604
  %c3 = icmp eq i64 %index, 4611686018427387906
  %a01 = or i1 %c0, %c1
  %a23 = or i1 %c2, %c3
  %allowed = or i1 %a01, %a23
  call void @__VERIFIER_assume(i1 %allowed)
  %p = getelementptr [4 x %entry], ptr %a, i64 0, i64 %index, i32 1
  %v = load i32, ptr %p
  %e23 = select i1 %c2, i32 30, i32 40
  %e123 = select i1 %c1, i32 20, i32 %e23
  %expected = select i1 %c0, i32 10, i32 %e123
  %ok = icmp eq i32 %v, %expected
  call void @__VERIFIER_assert(i1 %ok)
  store i32 77, ptr %p
  %written = load i32, ptr %p
  %writtenok = icmp eq i32 %written, 77
  call void @__VERIFIER_assert(i1 %writtenok)
  %first = load i32, ptr %p0
  %expectedfirst = select i1 %c0, i32 77, i32 10
  %firstok = icmp eq i32 %first, %expectedfirst
  call void @__VERIFIER_assert(i1 %firstok)
  ret i32 0
}
