// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// A symbolic exit keeps the first base bound open so induction must exercise
// the guard before the scheduled base reaches the error.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Both calls must contribute destinations, including the second actual.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
static volatile unsigned first, value;
static void advance(volatile unsigned *p) { ++*p; }
static void relay(volatile unsigned *p) { advance(p); }
int main(void) {
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    relay(&first);
    relay(&value);
    if (value == 6) __VERIFIER_error();
  }
}
