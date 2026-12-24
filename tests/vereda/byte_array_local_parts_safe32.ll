; Bytes nothing wrote, read whole twice as a struct or a vector, give the same
; value each time.
; RUN:
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
declare void @__VERIFIER_assert(i32)
define i32 @main() {
  %s = alloca [8 x i8], align 4
  %v = alloca [16 x i8], align 16
  %t = load {i1, i32}, ptr %s, align 4
  %u = load {i1, i32}, ptr %s, align 4
  %t0 = extractvalue {i1, i32} %t, 0
  %u0 = extractvalue {i1, i32} %u, 0
  %same0 = icmp eq i1 %t0, %u0
  %ok0 = zext i1 %same0 to i32
  call void @__VERIFIER_assert(i32 %ok0)
  %t1 = extractvalue {i1, i32} %t, 1
  %u1 = extractvalue {i1, i32} %u, 1
  %same1 = icmp eq i32 %t1, %u1
  %ok1 = zext i1 %same1 to i32
  call void @__VERIFIER_assert(i32 %ok1)
  %w = load <4 x i32>, ptr %v, align 16
  %x = load <4 x i32>, ptr %v, align 16
  %w2 = extractelement <4 x i32> %w, i32 2
  %x2 = extractelement <4 x i32> %x, i32 2
  %same2 = icmp eq i32 %w2, %x2
  %ok2 = zext i1 %same2 to i32
  call void @__VERIFIER_assert(i32 %ok2)
  ret i32 0
}
