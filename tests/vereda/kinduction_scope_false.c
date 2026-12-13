// RUN: -m32 --k-induction --k-step 2 --max-k-step 10
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10
// EXPECT: Resuming inductive step at bound 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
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
    x = x < 5 ? x + 1 : 5;
  }
  // The suffix needs a new layout for each symbolic size and exit guard.
  unsigned *p = malloc(sizeof(*p) + (x & 7));
  if (p) {
    *p = x;
    __VERIFIER_assert(*p != 4);
    free(p);
  }
}
