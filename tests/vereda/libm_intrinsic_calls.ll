; Libm intrinsics the encoder has no case for become calls to the libm
; function of the same meaning and type where the models define it, so that
; linkModels links its model; the others (no model: log, log10, exp2, sinh
; and more) stay intrinsics and give UNKNOWN, as do frexp (a struct result),
; ldexp with a non-int exponent, half and fp128.
; RUN: --dump-ir-only
; EXPECT: = call float @expf\(float %f32\)
; EXPECT: = call double @llvm\.exp2\.f64\(double %f64\)
; EXPECT: = call x86_fp80 @llvm\.exp10\.f80\(x86_fp80 %f80\)
; EXPECT: = call float @logf\(float %f32\)
; EXPECT: = call double @llvm\.log\.f64\(double %f64\)
; EXPECT: = call x86_fp80 @llvm\.log\.f80\(x86_fp80 %f80\)
; EXPECT: = call float @llvm\.log2\.f32\(float %f32\)
; EXPECT: = call double @llvm\.log10\.f64\(double %f64\)
; EXPECT: = call x86_fp80 @llvm\.sin\.f80\(x86_fp80 %f80\)
; EXPECT: = call double @cos\(double %f64\)
; EXPECT: = call float @llvm\.tan\.f32\(float %f32\)
; EXPECT: = call double @asin\(double %f64\)
; EXPECT: = call x86_fp80 @acosl\(x86_fp80 %f80\)
; EXPECT: = call float @atanf\(float %f32\)
; EXPECT: = call double @llvm\.sinh\.f64\(double %f64\)
; EXPECT: = call x86_fp80 @llvm\.cosh\.f80\(x86_fp80 %f80\)
; EXPECT: = call float @tanhf\(float %f32\)
; EXPECT: = call double @atan2\(double %f64, double %f64\)
; EXPECT: = call float @powf\(float %f32, float %f32\)
; EXPECT: = call x86_fp80 @powl\(x86_fp80 %f80, x86_fp80 %f80\)
; EXPECT: = call float @ldexpf\(float %f32, i32 %i32\)
; EXPECT: = call \{ float, i32 \} @llvm\.frexp\.f32\.i32\(float %f32\)
; EXPECT: = call float @llvm\.ldexp\.f32\.i64\(float %f32, i64 %i64\)
; EXPECT: = call half @llvm\.log\.f16\(half %f16\)
; EXPECT: = call fp128 @llvm\.log\.f128\(fp128 %f128\)
; EXPECT-NOT: @llvm\.(exp\.f32|log\.f32|cos\.f64|asin\.f64|acos\.f80|atan\.f32|tanh\.f32|atan2\.f64|pow\.f32|pow\.f80)\(
; EXPECT-NOT: @llvm\.ldexp\.f32\.i32\(
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@gf16 = global half zeroinitializer
@gf32 = global float zeroinitializer
@gf64 = global double zeroinitializer
@gf80 = global x86_fp80 zeroinitializer
@gf128 = global fp128 zeroinitializer
@gi32 = global i32 zeroinitializer
@gi64 = global i64 zeroinitializer

define i32 @main() {
  %f16 = load volatile half, ptr @gf16
  %f32 = load volatile float, ptr @gf32
  %f64 = load volatile double, ptr @gf64
  %f80 = load volatile x86_fp80, ptr @gf80
  %f128 = load volatile fp128, ptr @gf128
  %i32 = load volatile i32, ptr @gi32
  %i64 = load volatile i64, ptr @gi64
  %r1 = call float @llvm.exp.f32(float %f32)
  store volatile float %r1, ptr @gf32
  %r2 = call double @llvm.exp2.f64(double %f64)
  store volatile double %r2, ptr @gf64
  %r3 = call x86_fp80 @llvm.exp10.f80(x86_fp80 %f80)
  store volatile x86_fp80 %r3, ptr @gf80
  %r4 = call float @llvm.log.f32(float %f32)
  store volatile float %r4, ptr @gf32
  %r5 = call double @llvm.log.f64(double %f64)
  store volatile double %r5, ptr @gf64
  %r6 = call x86_fp80 @llvm.log.f80(x86_fp80 %f80)
  store volatile x86_fp80 %r6, ptr @gf80
  %r7 = call float @llvm.log2.f32(float %f32)
  store volatile float %r7, ptr @gf32
  %r8 = call double @llvm.log10.f64(double %f64)
  store volatile double %r8, ptr @gf64
  %r9 = call x86_fp80 @llvm.sin.f80(x86_fp80 %f80)
  store volatile x86_fp80 %r9, ptr @gf80
  %r10 = call double @llvm.cos.f64(double %f64)
  store volatile double %r10, ptr @gf64
  %r11 = call float @llvm.tan.f32(float %f32)
  store volatile float %r11, ptr @gf32
  %r12 = call double @llvm.asin.f64(double %f64)
  store volatile double %r12, ptr @gf64
  %r13 = call x86_fp80 @llvm.acos.f80(x86_fp80 %f80)
  store volatile x86_fp80 %r13, ptr @gf80
  %r14 = call float @llvm.atan.f32(float %f32)
  store volatile float %r14, ptr @gf32
  %r15 = call double @llvm.sinh.f64(double %f64)
  store volatile double %r15, ptr @gf64
  %r16 = call x86_fp80 @llvm.cosh.f80(x86_fp80 %f80)
  store volatile x86_fp80 %r16, ptr @gf80
  %r17 = call float @llvm.tanh.f32(float %f32)
  store volatile float %r17, ptr @gf32
  %r18 = call double @llvm.atan2.f64(double %f64, double %f64)
  store volatile double %r18, ptr @gf64
  %r19 = call float @llvm.pow.f32(float %f32, float %f32)
  store volatile float %r19, ptr @gf32
  %r20 = call x86_fp80 @llvm.pow.f80(x86_fp80 %f80, x86_fp80 %f80)
  store volatile x86_fp80 %r20, ptr @gf80
  %r21 = call float @llvm.ldexp.f32.i32(float %f32, i32 %i32)
  store volatile float %r21, ptr @gf32
  %r22 = call { float, i32 } @llvm.frexp.f32.i32(float %f32)
  %m22 = extractvalue { float, i32 } %r22, 0
  store volatile float %m22, ptr @gf32
  %r23 = call float @llvm.ldexp.f32.i64(float %f32, i64 %i64)
  store volatile float %r23, ptr @gf32
  %r24 = call half @llvm.log.f16(half %f16)
  store volatile half %r24, ptr @gf16
  %r25 = call fp128 @llvm.log.f128(fp128 %f128)
  store volatile fp128 %r25, ptr @gf128
  ret i32 0
}
