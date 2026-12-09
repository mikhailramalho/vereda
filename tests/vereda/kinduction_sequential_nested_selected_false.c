// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static void inner(void) {
    for (unsigned j = 0; j < 5; ++j)
      for (unsigned h = 0; h < 5; h += __VERIFIER_nondet_uint() ? 1 : 2)
        __VERIFIER_assert(h != 3);
}
int main(void) {
  for (unsigned i = 0; i < 5; i += __VERIFIER_nondet_uint() ? 1 : 2) {
    for (unsigned j = 0; j < 5; ++j)
      for (unsigned h = 0; h < 5; h += __VERIFIER_nondet_uint() ? 1 : 2)
        __VERIFIER_assert(h < 5);
  }
  for (unsigned i = 0; i < 5; i += __VERIFIER_nondet_uint() ? 1 : 2) {
    inner();
  }
}
