// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The second loop sees the first call's exact effect before finding the bug.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned first(void) {
  unsigned i = 0;
  while (i < 3)
    i += __VERIFIER_nondet_uint() & 1;
  return i;
}
static void second(unsigned a) {
  unsigned j = 0;
  while (j < 5) {
    __VERIFIER_assert(a != 3 || j != 2);
    j += __VERIFIER_nondet_uint() & 1;
  }
}
int main(void) { second(first()); }
