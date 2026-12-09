// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0;
  while (i < 200) {
    for (unsigned j = 0; j < 3; j += __VERIFIER_nondet_uint() ? 1 : 2) {
      __VERIFIER_assert(j < 3);
      __VERIFIER_assert(j != 2);
    }
    i += __VERIFIER_nondet_uint() & 1;
  }
  __VERIFIER_assume(i == 200);
  if (i != 200) {
    unsigned j = 0;
    while (j < 200) {
      __VERIFIER_assert(0);
      j += __VERIFIER_nondet_uint() & 1;
    }
  }
}
