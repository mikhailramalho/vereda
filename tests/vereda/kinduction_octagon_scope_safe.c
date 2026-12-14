// RUN: -m32 --k-induction --k-step 2 --max-k-step 10
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10
// EXPECT: Octagon analysis time:
// EXPECT: Loop invariant candidate %x.0 urem 5 in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern void *malloc(__SIZE_TYPE__);
extern void free(void *);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  while (__VERIFIER_nondet_uint()) {
    // This quotient can be reused when the checked iteration is replayed.
    __VERIFIER_assert(x / 3 <= x);
    // 0 and 5 alternate; the interval over them still admits 2 to 4.
    x = x == 0 ? 5 : x == 5 ? 0 : x == 2 ? 3 : x == 3 ? 4 : 6;
  }
  // The suffix needs a new layout for each symbolic size and exit guard.
  unsigned *p = malloc(sizeof(*p) + (x & 7));
  if (p) {
    *p = x;
    __VERIFIER_assert(*p != 4);
    free(p);
  }
}
