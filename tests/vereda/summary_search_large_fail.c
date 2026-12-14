// From #1755
// RUN: -m32 --max-k-step 1
// RUN: -m64 --max-k-step 1
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT: ^VERIFICATION FAILED$
// A nondeterministic prefix permits an early zero even in a large object.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int a[20000];
int main(void) {
  for (int k = 0; k < 20000; ++k)
    a[k] = __VERIFIER_nondet_int();
  a[19999] = 0;
  int i = 0;
  while (a[i] != 0)
    ++i;
  __VERIFIER_assert(i != 3);
  return 0;
}

// Vereda: unmet EXPECT: FAILED .*__VERIFIER_assert
// MODE: FUTURE
// Vereda: verdict UNKNOWN
