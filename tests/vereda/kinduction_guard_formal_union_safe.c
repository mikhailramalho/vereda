// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The twin of kinduction_guard_formal_union_false: every write leaves value
// below 6, so the step proves it from any value. The step does not relate a
// value written through a formal to i, so a bound on value is checked.
extern void __VERIFIER_error(void);
static unsigned first, value;
static void advance(unsigned *p) { *p = (*p + 1) % 6; }
static void relay(unsigned *p) { advance(p); }
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    relay(&first);
    relay(&value);
    if (value == 6) __VERIFIER_error();
  }
}
