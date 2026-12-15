// RUN: -m32 --k-induction --max-k-step 31
// RUN: -m64 --k-induction --max-k-step 31
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: retrying with relational candidates|Checking base bound k = .* between inductive retries
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Exit relations cannot justify a separate violation after the inner loop.
// The base may find the error before the step finishes this refinement.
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
