// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// A pointer phi rooted in a pre-loop choice between two arrays (#376): the
// inductive step's pre-state may be in either object, at any offset.
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[300] = {0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(*p == 0);
    p = p == a ? a + 1 : p == a + 1 ? a : p == b ? b + 1 : b;
  }
}
