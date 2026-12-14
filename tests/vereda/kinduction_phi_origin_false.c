// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The second origin reaches the assertion twice in a row. Keeping
// only the array origin would incorrectly prove the first step.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
__attribute__((noinline)) static int run(int *a, int *other) {
  int *p = a;
  unsigned visits = 0;
  while (__VERIFIER_nondet_uint()) {
    visits = p == other ? visits + 1 : 0;
    __VERIFIER_assert(visits < 2);
    p = (p == other || p == a + 3) ? other : p + 1;
  }
  return 0;
}
int main(void) {
  int a[4], other;
  return run(a, &other);
}
