// RUN: -m32 --k-induction --k-step 2 --max-k-step 5
// RUN: -m64 --k-induction --k-step 2 --max-k-step 5
// EXPECT: Octagon analysis time:
// EXPECT: Loop invariant candidate %x.0 urem 5 in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x != 4);
    // 0 and 5 alternate; the interval over them still admits 2 to 4.
    x = x == 0 ? 5 : x == 5 ? 0 : x == 2 ? 3 : x == 3 ? 4 : 6;
  }
}
