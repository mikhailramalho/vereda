// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long x = 10000;
  while (x > 1) x -= __VERIFIER_nondet_int() ? 1 : 2;
  unsigned long y = 10000;
  while (y > 1) y -= __VERIFIER_nondet_int() ? 1 : 2;
  return 0;
}
