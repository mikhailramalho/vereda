// libm_intrinsic_logf.c with a bound logf(2) does not meet.
// EXPECT: ^VERIFICATION FAILED$
extern float logf(float);
extern void abort(void);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float v = 1.0f;
  float x = v;
  if (!(x >= 0.0f))
    abort();
  float y = logf(x + 1.0f);
  __VERIFIER_assert(y > 0x1.62e432p-1f);
  return 0;
}
