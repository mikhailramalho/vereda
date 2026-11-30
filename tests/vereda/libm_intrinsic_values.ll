; Libm intrinsics the encoder has no case for become calls to the libm
; function of the same type (f32 to expf, f64 to pow, x86_fp80 to powl),
; whose models give the values. Volatile loads keep the calls from folding.
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@zero = global float 0.0
@one = global float 1.0
@onehalf = global float 1.5
@d0 = global double 0.0
@d1 = global double 1.0
@d2 = global double 2.0
@d3 = global double 3.0
@l2 = global x86_fp80 0xK40008000000000000000
@l3 = global x86_fp80 0xK4000C000000000000000

declare void @__VERIFIER_assert(i32)

define i32 @main() {
  %z = load volatile float, ptr @zero
  %o = load volatile float, ptr @one
  %h = load volatile float, ptr @onehalf
  %e = call float @llvm.exp.f32(float %z)
  %c1 = fcmp oeq float %e, 1.0
  %a1 = zext i1 %c1 to i32
  call void @__VERIFIER_assert(i32 %a1)
  %l = call float @llvm.log.f32(float %o)
  %lb = bitcast float %l to i32
  %c2 = icmp eq i32 %lb, 0
  %a2 = zext i1 %c2 to i32
  call void @__VERIFIER_assert(i32 %a2)
  %s = call float @llvm.sin.f32(float %z)
  %sb = bitcast float %s to i32
  %c3 = icmp eq i32 %sb, 0
  %a3 = zext i1 %c3 to i32
  call void @__VERIFIER_assert(i32 %a3)
  %co = call float @llvm.cos.f32(float %z)
  %c4 = fcmp oeq float %co, 1.0
  %a4 = zext i1 %c4 to i32
  call void @__VERIFIER_assert(i32 %a4)
  %ld = call float @llvm.ldexp.f32.i32(float %h, i32 3)
  %c5 = fcmp oeq float %ld, 12.0
  %a5 = zext i1 %c5 to i32
  call void @__VERIFIER_assert(i32 %a5)
  %x0 = load volatile double, ptr @d0
  %x1 = load volatile double, ptr @d1
  %x2 = load volatile double, ptr @d2
  %x3 = load volatile double, ptr @d3
  %p = call double @llvm.pow.f64(double %x2, double %x3)
  %c6 = fcmp oeq double %p, 8.0
  %a6 = zext i1 %c6 to i32
  call void @__VERIFIER_assert(i32 %a6)
  %at = call double @llvm.atan2.f64(double %x0, double %x1)
  %atb = bitcast double %at to i64
  %c7 = icmp eq i64 %atb, 0
  %a7 = zext i1 %c7 to i32
  call void @__VERIFIER_assert(i32 %a7)
  %y2 = load volatile x86_fp80, ptr @l2
  %y3 = load volatile x86_fp80, ptr @l3
  %lp = call x86_fp80 @llvm.pow.f80(x86_fp80 %y2, x86_fp80 %y3)
  %c8 = fcmp oeq x86_fp80 %lp, 0xK40028000000000000000
  %a8 = zext i1 %c8 to i32
  call void @__VERIFIER_assert(i32 %a8)
  ret i32 0
}
