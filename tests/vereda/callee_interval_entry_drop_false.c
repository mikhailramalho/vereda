// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: Dropped loop invariant candidate
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// This __VERIFIER_assert does not stop the run, so the analysis's x below
// 3, which the loop keeps (x == 100 cannot hold there), is wrong where the loop is entered. The check on
// the entry arrival drops it; trusted, it would prove the program.
extern unsigned __VERIFIER_nondet_uint(void);
static int initial;
extern void __VERIFIER_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
static void run(int input) {
  int x = input;
  __VERIFIER_assert(x < 3);
  unsigned n = 0;
  while (__VERIFIER_nondet_uint()) {
    n++;
    if (x == 100)
      x = 1;
    if (x == 7 && n == 6)
      __VERIFIER_error();
  }
}

static void caller(void) { run(initial); }
int main(void) { initial = 7; caller(); }
