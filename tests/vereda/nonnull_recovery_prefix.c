// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[PROGRESS\] Checking bound k = 4$
// EXPECT-NOT: ^\[PROGRESS\] Checking bound k = 3$
// EXPECT: null pointer passed as argument
// EXPECT-NOT: VERIFICATION UNKNOWN
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
__attribute__((nonnull(1))) int contract(int *p) { return 0; }
int main(void) {
  int x = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 3 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 3 && i < n; ++i)
    contract(i == 2 ? 0 : &x);
  __VERIFIER_assume(n >= 3);
  __VERIFIER_assert(0);
  return 0;
}
