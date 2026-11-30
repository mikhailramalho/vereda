// InstCombine turns logf(x + 1) into llvm.log.f32 once the guard shows the
// argument is positive (so errno is not set), as in sv-benchmarks'
// neural-networks/log_2_safe; the intrinsic becomes a logf call again and
// the model gives logf(2), within one ulp of glibc's 0x1.62e430p-1.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float logf(float);
extern void abort(void);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float v = 1.0f;
  float x = v;
  if (!(x >= 0.0f))
    abort();
  float y = logf(x + 1.0f);
  __VERIFIER_assert(y >= 0x1.62e42ep-1f && y <= 0x1.62e432p-1f);
  return 0;
}
