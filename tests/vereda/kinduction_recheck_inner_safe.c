// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: retrying with header candidates
// EXPECT: Rechecking inner transitions at bound 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 2
// EXPECT-NOT: (?s)Rechecking inner transitions.*Reachable inner cut
// The first loop needs two steps to rule out the unreachable predecessor 2.
// Both steps reach the inner loop whose exit requires a checked upper bound.
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x != 3);
    x = x == 0 ? 5 : x == 5 ? 1 : x == 1 ? 0 : x == 2 ? 3 : 6;
  }
  for (unsigned i = 0; i < 1000; ++i) {
    unsigned n = __VERIFIER_nondet_uint();
    if (n < i || n > 1000) return 0;
    unsigned j = i;
    while (j < n) {
      if (j < i) __VERIFIER_error();
      ++j;
    }
    if (j > n) __VERIFIER_error();
  }
}
