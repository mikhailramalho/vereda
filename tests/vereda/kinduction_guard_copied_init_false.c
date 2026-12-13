// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops --ub-uninit-check
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops --ub-uninit-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: use of uninitialized variable: x
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The callee's store copies uninitialised bytes into x, which the havoc must
// not keep initialised just because x was initialised before the loop.
static void copy(int *d, const int *s) { *d = *s; }
int main(void) {
  int u;
  int x = 0;
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 0) copy(&x, &u);
    if (i == 5 && x == 7) return 1;
  }
  return 0;
}
