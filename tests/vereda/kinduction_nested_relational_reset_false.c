// RUN: -m32 --k-induction --max-k-step 31
// RUN: -m64 --k-induction --max-k-step 31
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: retrying with relational candidates|Checking base bound k = .* between inductive retries
// EXPECT: Dropped loop invariant candidate .* in \[0,1\)|Checking base bound k = .* between inductive retries
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The base may find the error before the step finishes this refinement.
// An inner reset breaks the entry equality and derived lower bound.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_error(void);
unsigned g[2] = {0, 1};
int main(void) {
  g[__VERIFIER_nondet_int() & 1] = 1;
  int n = __VERIFIER_nondet_int();
  if (n >= 1000) return 0;
  int k = n;
  // g[u & 1] != 2 always holds, as g only ever holds 0 and 1, but the walker
  // cannot fold the read at a nondet index: the j loop's iterations keep an
  // open check, so the loop stays cut at the bound (#1325). It has no product,
  // which the inductive step treats as unknown (#1349).
  unsigned u = __VERIFIER_nondet_uint();
  for (int i = 0; i < n; ++i) {
    for (int j = 2*i; j < n; ++j) {
      __VERIFIER_assert(g[u & 1] != 2);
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
