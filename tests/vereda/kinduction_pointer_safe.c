// RUN: -m32 --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 2 --no-summarize-array-loops
// A pointer phi rooted in one stack array (#1043) gives the inductive step a
// pre-state at any offset of it; the hypotheses keep it in bounds.
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0};
  int *p = a;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(*p == 0);
    p = p == a ? a + 1 : a;
  }
}
