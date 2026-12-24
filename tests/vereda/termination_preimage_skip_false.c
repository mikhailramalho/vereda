// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^FALSE_TERMINATION$
// The tested register can ignore the unique exit-producing update.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = 1, a = 5;
  while (x) {
    if (__VERIFIER_nondet_uint())
      x &= a ^ 1234567;
    a += 7;
  }
}
