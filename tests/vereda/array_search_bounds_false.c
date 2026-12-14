// From #1264
// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array-bounds-violated
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[4] = {__VERIFIER_nondet_int() | 1, 6, 7, 8};
  int i = 0;
  while (a[i] != 0)
    ++i;
}

// Vereda: unmet EXPECT: array-bounds-violated
// MODE: FUTURE
// Vereda: verdict FAILED
