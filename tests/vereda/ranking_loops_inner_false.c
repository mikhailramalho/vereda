// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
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
