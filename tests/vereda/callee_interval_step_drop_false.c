// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: Dropped loop invariant candidate
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// This __VERIFIER_assert does not stop the run, so the analysis's x in
// [0,3], which takes the assertion to hold after it, is wrong. The step's
// check of the candidate fails and drops it; trusted, it would prove the
// program.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
static void run(void) {
  int x = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 3);
    x++;
    if (x == 6)
      __VERIFIER_error();
  }
}

static void caller(void) { run(); }
int main(void) { caller(); }
