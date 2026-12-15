// RUN: -m32 --k-induction --max-k-step 1
// RUN: -m64 --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 1$
// EXPECT: retrying with relational candidates
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Bound one preserves retry coverage; the reachable error needs a deeper base.
// Exit relations cannot justify a separate violation after the inner loop.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n >= 1000) return 0;
  int k = n;
  for (int i = 0; i < n; ++i) {
    for (int j = 2*i; j < n; ++j) {
      if (__VERIFIER_nondet_int()) {
        for (k = j; k < n; ++k)
          if (k < 2*i) __VERIFIER_error();

      } else {
        if (k < n || k > n) __VERIFIER_error();
      }
      if (i == 0 && j == 2) __VERIFIER_error();
    }
  }
}
