// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// An arbitrary final inner iteration covers every exit and preserves x.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long x = 10000;
  while (x > 1) {
    for (unsigned inner = 0; inner < 3; ++inner) {
      if (__VERIFIER_nondet_int()) break;
    }
    x -= __VERIFIER_nondet_int() ? 1 : 2;
  }
  return 0;
}
