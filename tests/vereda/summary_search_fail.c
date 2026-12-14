// From #1755
// RUN: -m32 --max-k-step 1
// RUN: -m64 --max-k-step 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// Index zero is before the start. The zero at 7 is never the first one.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int a[] = {0, 1, 2, 3, __VERIFIER_nondet_int(), 5, 0, 0};
  int i = 1 + (__VERIFIER_nondet_int() & 1);
  while (a[i] != 0)
    ++i;
  __VERIFIER_assert(i != (a[4] == 0 ? 4 : 6));
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
