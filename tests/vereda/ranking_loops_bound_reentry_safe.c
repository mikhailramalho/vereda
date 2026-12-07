// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long bound = 2;
  for (unsigned outer = 0; outer < 3; ++outer) {
    unsigned long x = 10000;
    while (x > bound && x > 1)
      x -= __VERIFIER_nondet_int() ? 1 : 2;
    bound += 3;
  }
  return 0;
}
