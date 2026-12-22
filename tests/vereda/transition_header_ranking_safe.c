// RUN: -m32 --max-k-step 6 --termination --prune-const-writes
// RUN: -m64 --max-k-step 6 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// The inner header chooses complete pointers, including their fixed offsets.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned a[2];
  unsigned *q = a + 1;
  unsigned n = 10000;
  while (n > 2) {
    a[0] = 1;
    a[1] = 2;
    unsigned *p = a;
    for (unsigned i = 0; i < 3; ++i)
      p = __VERIFIER_nondet_int() ? a : q;
    n -= *p;
  }
  return 0;
}
