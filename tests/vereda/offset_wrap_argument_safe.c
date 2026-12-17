// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The callee steps back from a pointer into the array, within it.
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int get(int *p, long j) { return p[j]; }
int main(void) {
  int a[4] = {5, 5, 5, 5};
  long i = __VERIFIER_nondet_long();
  __VERIFIER_assume(i >= 0 && i <= 4);
  __VERIFIER_assert(get(a + i, -i) == 5);
}
