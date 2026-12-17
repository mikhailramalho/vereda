; EXPECT: ^VERIFICATION FAILED$
; Saturating conversions, scalar and vector (which the scalarizer splits):
; NaN gives 0, out of range the nearest bound, else toward zero.
; The assertion below wrongly claims s is not -128 at or below -128.5.
source_filename = "fptosi_sat.ll"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
declare float @__VERIFIER_nondet_float()
declare void @__VERIFIER_assert(i32)
declare i8 @llvm.fptosi.sat.i8.f32(float)
declare <2 x i8> @llvm.fptoui.sat.v2i8.v2f32(<2 x float>)
define i32 @main() {
  %x = call float @__VERIFIER_nondet_float()
  %s = call i8 @llvm.fptosi.sat.i8.f32(float %x)
  %v0 = insertelement <2 x float> poison, float %x, i32 0
  %v = insertelement <2 x float> %v0, float 0x7FF8000000000000, i32 1
  %u = call <2 x i8> @llvm.fptoui.sat.v2i8.v2f32(<2 x float> %v)
  %u0 = extractelement <2 x i8> %u, i32 0
  %u1 = extractelement <2 x i8> %u, i32 1
  ; x >= 200 gives s = 127 and u0 = 200..255; x <= -1 gives u0 = 0
  %big = fcmp oge float %x, 2.000000e+02
  %smax = icmp eq i8 %s, 127
  %ubig = icmp uge i8 %u0, 200
  %both = and i1 %smax, %ubig
  %ok1 = select i1 %big, i1 %both, i1 true
  %neg = fcmp ole float %x, -1.000000e+00
  %uzero = icmp eq i8 %u0, 0
  %ok2 = select i1 %neg, i1 %uzero, i1 true
  %nan = fcmp uno float %x, %x
  %szero = icmp eq i8 %s, 0
  %low = fcmp ole float %x, -1.285000e+02
  %smin = icmp ne i8 %s, -128
  %lowok = select i1 %low, i1 %smin, i1 true
  %ok3 = select i1 %nan, i1 %szero, i1 true
  %u1zero = icmp eq i8 %u1, 0
  %a = and i1 %ok1, %ok2
  %b0 = and i1 %ok3, %u1zero
  %b = and i1 %b0, %lowok
  %ok = and i1 %a, %b
  %assertion = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %assertion)
  ret i32 0
}
