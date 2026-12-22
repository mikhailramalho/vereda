// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// The array prefix and the independent pointer assignment must both
// survive the unwind cut. The slot may first change after the cut.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static int a, b;
static int *slot = &a;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n > 8 && n < 1000);
  unsigned char seen[1024] = {0};
  for (unsigned long i = 0; i < n; ++i) {
    if (seen[i] || (slot == &b)) {
      for (;;) {}
    }
    seen[i] = 1;
    if (i == 6)
      slot = &b;
  }
  return 0;
}
