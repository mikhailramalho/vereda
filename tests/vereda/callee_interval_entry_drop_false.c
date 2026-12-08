// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: Dropped loop invariant candidate
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// This __VERIFIER_assert does not stop the run, so the analysis's x below
// 3, which the loop keeps, is wrong where the loop is entered. The entry
// check drops it. Passing the global address hides its value from intervals.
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
static void set_initial(int *p) { *p = 7; }
int main(void) { set_initial(&initial); caller(); }
