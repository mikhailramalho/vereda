// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^FALSE_TERMINATION$
// A nondeterministic skip can keep the candidate counter fixed forever.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned x = 1, a = 1;
  while (x) {
    if (__VERIFIER_nondet_int())
      ++a;
    x &= a;
  }
}
