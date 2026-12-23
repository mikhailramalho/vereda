; RUN:
; RUN: --fp2bv
; EXPECT: ^VERIFICATION SUCCESSFUL$
; Exhaust the exponent classes and check arithmetic identities by bits
; except for NaNs, whose arithmetic result need only remain a NaN.
declare float @__VERIFIER_nondet_float()
declare void @__VERIFIER_assert(i32)
declare i1 @llvm.is.fpclass.f32(float, i32 immarg)
declare float @llvm.experimental.constrained.fdiv.f32(float, float, metadata, metadata)
declare float @llvm.experimental.constrained.fmul.f32(float, float, metadata, metadata)
declare float @llvm.experimental.constrained.sitofp.f32.i32(i32, metadata, metadata)

define void @check(i1 %ok) {
  %c = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %c)
  ret void
}

define void @same(float %x, float %y) {
  %a = bitcast float %x to i32
  %b = bitcast float %y to i32
  %eq = icmp eq i32 %a, %b
  %xn = fcmp uno float %x, %x
  %yn = fcmp uno float %y, %y
  %both = and i1 %xn, %yn
  %ok = or i1 %both, %eq
  call void @check(i1 %ok)
  ret void
}

define i32 @main() {
  %x = call float @__VERIFIER_nondet_float()
  %top = call i1 @llvm.is.fpclass.f32(float %x, i32 519)
  %finite = call i1 @llvm.is.fpclass.f32(float %x, i32 504)
  %low = call i1 @llvm.is.fpclass.f32(float %x, i32 240)
  %normal = call i1 @llvm.is.fpclass.f32(float %x, i32 264)
  %either = or i1 %low, %normal
  %partition = icmp eq i1 %either, %finite
  call void @check(i1 %partition)
  %complement = xor i1 %finite, %top
  call void @check(i1 %complement)
  %s = sitofp i1 %finite to float
  %u = uitofp i1 %finite to float
  %se = select i1 %finite, float -1.0, float 0.0
  %ue = select i1 %finite, float 1.0, float 0.0
  call void @same(float %s, float %se)
  call void @same(float %u, float %ue)
  %i = select i1 %finite, i32 16777217, i32 -16777217
  %r = call float @llvm.experimental.constrained.sitofp.f32.i32(i32 %i, metadata !"round.upward", metadata !"fpexcept.ignore")
  %want = select i1 %finite, float 16777218.0, float -16777216.0
  call void @same(float %r, float %want)
  %a = call float @llvm.experimental.constrained.fdiv.f32(float %x, float -1.0, metadata !"round.downward", metadata !"fpexcept.ignore")
  %b = call float @llvm.experimental.constrained.fmul.f32(float -1.0, float %x, metadata !"round.downward", metadata !"fpexcept.ignore")
  %neg = fneg float %x
  call void @same(float %a, float %neg)
  call void @same(float %b, float %neg)
  %half = call float @llvm.experimental.constrained.fdiv.f32(float %x, float 2.0, metadata !"round.downward", metadata !"fpexcept.ignore")
  %scaled = call float @llvm.experimental.constrained.fmul.f32(float %x, float 0.5, metadata !"round.downward", metadata !"fpexcept.ignore")
  call void @same(float %half, float %scaled)
  ret i32 0
}
