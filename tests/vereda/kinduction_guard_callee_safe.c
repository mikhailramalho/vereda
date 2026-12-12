// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The twin of kinduction_guard_callee_false: value never passes 100, which
// the step proves from value == i + 1. A volatile value, as in the twin,
// would make the step refuse the object as one that may hold pointers.
extern void __VERIFIER_error(void);
static unsigned value;
static void advance(void) { ++value; }
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    advance();
    if (value == 101) __VERIFIER_error();
  }
}
