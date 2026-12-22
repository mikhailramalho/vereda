// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// Distance to one-past decreases even with a variable stride.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[104];
  int *p = a;
  while (p < a + 101)
    p += __VERIFIER_nondet_int() ? 2 : 1;
  return 0;
}
