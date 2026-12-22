// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// One branch can leave the pointer unchanged.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[104];
  int *p = a;
  while (p < a + 101)
    p += __VERIFIER_nondet_int() ? 0 : 1;
  return 0;
}
