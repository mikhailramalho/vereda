// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate
// Recursive summaries converge for bounded recursion.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int status;
volatile unsigned depth;
int recurse(unsigned n) {
  if (n) { int result = recurse(n - 1); depth = n; return result; }
  return 1;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 3);
  status = recurse(n);
  for (unsigned i = 0; i < 2; ++i) {
    if (status < 2) ++status;
    __VERIFIER_assert(status < 3);
  }
  return 0;
}
