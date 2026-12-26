// RUN: -m32 --k-induction --k-step 2 --max-k-step 10
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10
// EXPECT: Resuming inductive step at bound 3
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: Inductive step k = 3 holds
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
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
    // The 0, 5, 1 cycle has gcd one; the interval over them still admits 2 to 4.
    // Digit n of the table follows n. No comparison names a predecessor, so
    // only a deeper step can rule it out.
    x = 0x66164305u >> 4 * (x & 7) & 7;
  }
  // The suffix needs a new layout for each symbolic size and exit guard.
  unsigned *p = malloc(sizeof(*p) + (x & 7));
  if (p) {
    *p = x;
    __VERIFIER_assert(*p != 4);
    free(p);
  }
}
