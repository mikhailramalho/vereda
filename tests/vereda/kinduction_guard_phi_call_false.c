// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
static int first, second;
static int *change(void) { return &second; }
int main(void) {
  int *p = &first;
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 0) p = change();
    if (i == 5 && p == &second) __VERIFIER_error();
  }
}
