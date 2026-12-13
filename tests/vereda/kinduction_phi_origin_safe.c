// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Advancing or resetting in the array preserves the same object.
// An arbitrary pointer here would also admit other - 1.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
__attribute__((noinline)) static int run(int *a, int *other) {
  int *p = a;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p != other);
    p = p == a + 3 ? a : p + 1;
  }
  return 0;
}
int main(void) {
  int a[4], other;
  return run(a, &other);
}
