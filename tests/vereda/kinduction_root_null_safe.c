// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// A pointer phi rooted in a pre-loop choice between a local and null (#376).
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int x = 0;
  int *p = __VERIFIER_nondet_uint() ? &x : 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(!p || p == &x);
    p = p ? 0 : &x;
  }
}
