// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static void inner(void) {
    for (unsigned h = 0; h < 3; ++h)
      for (unsigned k = 0; k < 3; k += __VERIFIER_nondet_uint() ? 1 : 2)
        __VERIFIER_assert(k < 3);
}
int main(void) {
  unsigned i = 0;
  while (i < 200) {
    for (unsigned j = 0; j < 3; j += __VERIFIER_nondet_uint() ? 1 : 2)
      __VERIFIER_assert(j < 3);
    i += __VERIFIER_nondet_uint() & 1;
  }
  __VERIFIER_assert(i == 200);
  unsigned j = 0;
  while (j < 200) {
    inner();
    j += __VERIFIER_nondet_uint() & 1;
  }
  __VERIFIER_assert(j == 200);
}
