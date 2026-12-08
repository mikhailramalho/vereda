// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// Each exit assertion needs the checked exit of its own loop.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0;
  while (i < 200)
    i += __VERIFIER_nondet_uint() & 1;
  __VERIFIER_assert(i == 200);
  unsigned j = 0;
  while (j < 200)
    j += __VERIFIER_nondet_uint() & 1;
  __VERIFIER_assert(j == 200);
  unsigned k = 0;
  while (k < 200)
    k += __VERIFIER_nondet_uint() & 1;
  __VERIFIER_assert(k == 200);
}
