// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long bound = 2, step = 1;
  for (unsigned outer = 0; outer < 3; ++outer) {
    unsigned long x = 10000;
    while (x > bound && x > 1) x -= step;
    bound += 3;
    step = 0;
  }
  return 0;
}
