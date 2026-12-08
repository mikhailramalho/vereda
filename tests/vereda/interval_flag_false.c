// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As interval_flag_safe.c, but the fifth iteration sets s, which then grows.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned s = 0, n = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (n == 4)
      s = 1;
    ++n;
    if (__VERIFIER_nondet_uint())
      __VERIFIER_assert(s < 3);
  }
}
