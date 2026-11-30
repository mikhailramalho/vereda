// expf and expm1f (C17 7.12.6.1, 7.12.6.3, F.10.3) within one ulp of
// glibc's results, also at overflow and in the subnormal range; expf(-inf)
// is +0, expm1f keeps the sign of a zero and gives -1 for -inf. Known
// values through volatile locals, which keep clang from folding the calls,
// then the neural-networks tasks' bounds for every nondet argument.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float expf(float);
extern float expm1f(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int near(float r, float lo, float hi) { return r >= lo && r <= hi; }
int main(void) {
  volatile float one = 1, ten = 10, top = 0x1.62e42ep6f, over = 0x1.62e43p6f,
                 low = -100;
  volatile float last = -0x1.9fe368p6f, gone = -0x1.9fe36ap6f, small = 0x1p-24f,
                 tiny = 0x1p-149f;
  volatile float t = 0.3f, twenty = 20, e10 = 1e-10f, nz = -0.0f,
                 inf = __builtin_inff();
  volatile float nan = __builtin_nanf("");
  __VERIFIER_assert(near(expf(one), 0x1.5bf0a6p+1f, 0x1.5bf0aap+1f));
  __VERIFIER_assert(near(expf(-one), 0x1.78b562p-2f, 0x1.78b566p-2f));
  __VERIFIER_assert(near(expf(ten), 0x1.5829dap+14f, 0x1.5829dep+14f));
  __VERIFIER_assert(near(expf(top), 0x1.ffff06p+127f, 0x1.ffff0ap+127f) &&
                    expf(over) == inf);
  __VERIFIER_assert(near(expf(low), 0x1.ap-145f, 0x1.cp-145f));
  __VERIFIER_assert(expf(last) == 0x1p-149f && expf(gone) == 0 &&
                    expf(-inf) == 0);
  __VERIFIER_assert(expf(small) == 0x1.000002p+0f && expf(tiny) == 1 &&
                    expf(nz) == 1);
  __VERIFIER_assert(expf(inf) == inf && expf(nan) != expf(nan));
  __VERIFIER_assert(near(expm1f(e10), 0x1.b7cdfcp-34f, 0x1.b7cep-34f));
  __VERIFIER_assert(near(expm1f(t), 0x1.664162p-2f, 0x1.664166p-2f));
  __VERIFIER_assert(near(expm1f(-t), -0x1.0966f6p-2f, -0x1.0966f2p-2f));
  __VERIFIER_assert(near(expm1f(one), 0x1.b7e15p+0f, 0x1.b7e154p+0f));
  __VERIFIER_assert(near(expm1f(-one), -0x1.43a55p-1f, -0x1.43a54cp-1f));
  __VERIFIER_assert(near(expm1f(twenty), 0x1.ceb086p+28f, 0x1.ceb08ap+28f));
  __VERIFIER_assert(expm1f(-twenty) == -1 && expm1f(-inf) == -1 &&
                    expm1f(over) == inf);
  __VERIFIER_assert(expm1f(tiny) == tiny && expm1f(-tiny) == -tiny);
  float z = expm1f(nz);
  __VERIFIER_assert(z == 0 && __builtin_signbit(z) &&
                    expm1f(nan) != expm1f(nan));

  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  __VERIFIER_assert(__builtin_isgreaterequal(expf(x), 0.0f));
  __VERIFIER_assert(__builtin_isgreaterequal(expm1f(x), -1.0f));
  return 0;
}
