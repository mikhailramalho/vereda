; Three objects that fit in the address space but not in its lower half have no
; placement under --user-addresses. That must not count as a proof.
; RUN: --user-addresses
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; EXPECT: objects too large for the address space
target datalayout = "e-m:e-i64:64-n8:16:32:64-S128"
declare void @__VERIFIER_assert(i32)
@a = global [4611686018427387904 x i8] zeroinitializer
@b = global [4611686018427387904 x i8] zeroinitializer
@c = global [4611686018427387904 x i8] zeroinitializer

define i32 @main() {
  %a = ptrtoint ptr @a to i64
  %b = ptrtoint ptr @b to i64
  %c = ptrtoint ptr @c to i64
  %ab = xor i64 %a, %b
  %abc = xor i64 %ab, %c
  %eq = icmp eq i64 %abc, 1
  %ok = zext i1 %eq to i32
  call void @__VERIFIER_assert(i32 %ok)
  ret i32 0
}
