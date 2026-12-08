// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step k = 4 inconclusive
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The assertion in the callee's loop fails in iteration 201.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static void count(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(i != 200);
    if (i < 1000)
      ++i;
  }
}
static void run(void) { count(); }
int main(void) { run(); }
