// From #1755
// RUN: -m32 --max-k-step 1
// RUN: -m64 --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first zero and every earlier element must agree with later reads
// from the original array, including an independently selected index.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int a[20000];
int main(void) {
  for (int k = 0; k < 20000; ++k)
    a[k] = __VERIFIER_nondet_int();
  a[19999] = 0;
  int i = 0;
  while (a[i] != 0)
    ++i;
  unsigned j = __VERIFIER_nondet_uint();
  __VERIFIER_assert(i < 20000 && a[i] == 0 && (j >= (unsigned)i || a[j] != 0));
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
