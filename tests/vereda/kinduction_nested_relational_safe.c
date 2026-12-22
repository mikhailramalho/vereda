// RUN: -m32 --k-induction --max-k-step 31
// RUN: -m64 --k-induction --max-k-step 31
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Checking base bound k = 2 between inductive retries
// EXPECT-NOT: Checking base bound k = (?!2 )\d+ between inductive retries
// EXPECT: retrying with relational candidates
// EXPECT: Proved by k-induction at bound 1\b
// Nested exits must carry k == n through the middle and outer headers.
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
    }
  }
}
