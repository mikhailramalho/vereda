// logf and log1pf (C17 7.12.6.7, 7.12.6.9, F.10.3) within one ulp of
// glibc's results, subnormal arguments included; logf(1) is +0 and
// logf(+-0) is -inf, log1pf keeps the sign of a zero and gives -inf at -1,
// and both give NaN below their domain. Known values through volatile
// locals, then the neural-networks tasks' NaN property for every nondet
// argument below the domain.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float logf(float);
extern float log1pf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int near(float r, float lo, float hi) { return r >= lo && r <= hi; }
int main(void) {
  volatile float one = 1, two = 2, half = 0.5f, ten = 10, max = 0x1.fffffep127f,
                 tiny = 0x1p-149f;
  volatile float fmin = 0x1p-126f, e10 = 1e-10f, big = 3e38f, edge = -0.999999f,
                 t = 0.3f;
  volatile float zero = 0, nz = -0.0f, inf = __builtin_inff(),
                 nan = __builtin_nanf("");
  float r = logf(one);
  __VERIFIER_assert(r == 0 && !__builtin_signbit(r));
  __VERIFIER_assert(near(logf(two), 0x1.62e42ep-1f, 0x1.62e432p-1f));
  __VERIFIER_assert(near(logf(half), -0x1.62e432p-1f, -0x1.62e42ep-1f));
  __VERIFIER_assert(near(logf(ten), 0x1.26bb1ap+1f, 0x1.26bb1ep+1f));
  __VERIFIER_assert(near(logf(max), 0x1.62e42ep+6f, 0x1.62e432p+6f));
  __VERIFIER_assert(near(logf(tiny), -0x1.9d1da2p+6f, -0x1.9d1d9ep+6f));
  __VERIFIER_assert(near(logf(fmin), -0x1.5d58a2p+6f, -0x1.5d589ep+6f));
  __VERIFIER_assert(logf(zero) == -inf && logf(nz) == -inf && logf(inf) == inf);
  __VERIFIER_assert(logf(-one) != logf(-one) && logf(nan) != logf(nan));
  __VERIFIER_assert(near(log1pf(e10), 0x1.b7cdfcp-34f, 0x1.b7cep-34f));
  __VERIFIER_assert(near(log1pf(-half), -0x1.62e432p-1f, -0x1.62e42ep-1f));
  __VERIFIER_assert(near(log1pf(one), 0x1.62e42ep-1f, 0x1.62e432p-1f));
  __VERIFIER_assert(near(log1pf(t), 0x1.0ca936p-2f, 0x1.0ca93ap-2f));
  __VERIFIER_assert(near(log1pf(big), 0x1.62632ap+6f, 0x1.62632ep+6f));
  __VERIFIER_assert(near(log1pf(edge), -0x1.b9ac9ap+3f, -0x1.b9ac96p+3f));
  __VERIFIER_assert(log1pf(tiny) == tiny && log1pf(-tiny) == -tiny);
  r = log1pf(nz);
  __VERIFIER_assert(r == 0 && __builtin_signbit(r) && log1pf(-one) == -inf &&
                    log1pf(inf) == inf);
  __VERIFIER_assert(log1pf(-two) != log1pf(-two) && log1pf(nan) != log1pf(nan));

  float x = __VERIFIER_nondet_float(), y = __VERIFIER_nondet_float();
  __VERIFIER_assume(__builtin_isless(x, 0.0f) && __builtin_isless(y, -1.0f));
  __VERIFIER_assert(__builtin_isnan(logf(x)) && __builtin_isnan(log1pf(y)));
  return 0;
}
