// RUN: -m32 --k-induction --k-step 2 --max-k-step 10
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Resuming inductive step
// The allocation after the loop adds a global constraint, so the step
// cannot resume and is walked again from scratch at each bound.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void *malloc(__SIZE_TYPE__);
extern void free(void *);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x <= 6);
    x = x < 6 ? x + 1 : 6;
  }
  int *p = malloc(sizeof(int));
  if (p) {
    *p = (int)x;
    __VERIFIER_assert(*p <= 6);
    free(p);
  }
  return 0;
}
