// expf gives glibc's result exactly, not only within one ulp of it, from
// 1 + 2^-20 to the largest finite and the smallest subnormal results, and
// at 0x1.44fce4p+1, where a model one ulp off glibc gave 0x1.9554aep+3.
// Known values through volatile locals, which keep clang from folding the
// calls; the expected results are glibc 2.42's.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float expf(float);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float one = 1, half = 0.5f, ten = 10, small = 0x1p-20f, mid = -3.25f,
                 top = 0x1.62e42ep6f, normal = -0x1.5d51ecp6f, sub = -100,
                 last = -0x1.9fe368p6f, off = 0x1.44fce4p+1f;
  __VERIFIER_assert(expf(one) == 0x1.5bf0a8p+1f && expf(-one) == 0x1.78b564p-2f);
  __VERIFIER_assert(expf(half) == 0x1.a61298p+0f && expf(ten) == 0x1.5829dcp+14f);
  __VERIFIER_assert(expf(-ten) == 0x1.7cd79cp-15f && expf(mid) == 0x1.3da368p-5f);
  __VERIFIER_assert(expf(small) == 0x1.00001p+0f && expf(-small) == 0x1.ffffep-1f);
  __VERIFIER_assert(expf(top) == 0x1.ffff08p+127f && expf(normal) == 0x1.01ae34p-126f);
  __VERIFIER_assert(expf(sub) == 0x1.bp-145f && expf(last) == 0x1p-149f);
  __VERIFIER_assert(expf(off) == 0x1.9554bp+3f);
  return 0;
}
