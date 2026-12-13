// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops --ub-uninit-check
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops --ub-uninit-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: use of uninitialized variable: x
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// x is written only late in the loop; the havoc must leave it possibly
// uninitialised at the header.
int main(void) {
  int x;
  int *p = &x;
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 50) *p = 1;
    if (i == 5 && *p == 7) return 1;
  }
  return 0;
}
