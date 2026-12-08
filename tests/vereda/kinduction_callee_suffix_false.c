// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step k = 4 inconclusive
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The assertion after the call fails once the callee's loop has run 200
// iterations: the exit of the checked iteration must reach it.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned n;
static void count(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint())
    if (i < 200)
      ++i;
  n = i;
}
int main(void) {
  count();
  __VERIFIER_assert(n != 200);
}
