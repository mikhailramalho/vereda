// RUN: -m32 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
int main(void) {
  long x = __VERIFIER_nondet_int();
  while (x > 0) x -= __VERIFIER_nondet_int() ? 1 : 2;
  return 0;
}
