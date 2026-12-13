// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The arbitrary iteration must forget the global value written by the body.
extern void __VERIFIER_error(void);
static volatile unsigned value;
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    ++value;
    if (value == 6) __VERIFIER_error();
  }
}
