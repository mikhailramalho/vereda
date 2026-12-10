// RUN: -m32 --k-induction --max-k-step 31
// RUN: -m64 --k-induction --max-k-step 31
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: retrying with relational candidates
// EXPECT: Dropped loop invariant candidate .* in \[0,1\)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// An inner reset breaks the entry equality and derived lower bound.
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
        if (__VERIFIER_nondet_int()) k = -1;
      } else {
        if (k < n || k > n) __VERIFIER_error();
      }
    }
  }
}
