// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  for (unsigned outer = 0; outer < 3; ++outer) {
    unsigned long x = 10000;
    while (x > 1) x -= __VERIFIER_nondet_int() ? 0 : 2;
  }
  return 0;
}
