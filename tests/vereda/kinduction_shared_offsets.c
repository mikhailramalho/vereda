// RUN: -m32 --k-induction --max-k-step 1
// RUN: -m64 --k-induction --max-k-step 1
// EXPECT: Loop invariant candidate .* urem 2 in \[0,1\)
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each conditional addition doubles the path count but adds only one
// distinct offset. Projection also leaves the constant row untouched.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#define STEP x += __VERIFIER_nondet_uint() ? 2 : 0
#define FOUR STEP; STEP; STEP; STEP
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    FOUR;
    FOUR;
    FOUR;
    FOUR;
    FOUR;
  }
  __VERIFIER_assert(x % 2 == 0);
}
