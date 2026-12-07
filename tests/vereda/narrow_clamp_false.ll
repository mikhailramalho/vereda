; EXPECT: ^VERIFICATION FAILED$
; A defined, bounded float conversion followed by an integer clamp.
; AggressiveInstCombine may introduce fptosi.sat, which needs encoder support.
source_filename = "narrow_clamp.ll"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
declare float @__VERIFIER_nondet_float()
declare void @__VERIFIER_assume(i32)
declare void @__VERIFIER_assert(i32)
declare i32 @llvm.smax.i32(i32, i32)
declare i32 @llvm.smin.i32(i32, i32)
define i32 @clamp(float %x) {
  %v = fptosi float %x to i32
  %lo = call i32 @llvm.smax.i32(i32 %v, i32 -128)
  %hi = call i32 @llvm.smin.i32(i32 %lo, i32 127)
  ret i32 %hi
}
define i32 @main() {
  %x = call float @__VERIFIER_nondet_float()
  %lower = fcmp oge float %x, -1.000000e+04
  %upper = fcmp ole float %x, 1.000000e+04
  %bounded = and i1 %lower, %upper
  %assumption = zext i1 %bounded to i32
  call void @__VERIFIER_assume(i32 %assumption)
  %result = call i32 @clamp(float %x)
  %ge = icmp sge i32 %result, -128
  %le = icmp sle i32 %result, 127
  %ok = and i1 %ge, %le
  %bad = xor i1 %ok, true
  %assertion = zext i1 %bad to i32
  call void @__VERIFIER_assert(i32 %assertion)
  ret i32 0
}
