// RUN: -m32 --k-induction --max-k-step 9
// RUN: -m64 --k-induction --max-k-step 9
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The step havocs whole 64-bit elements and preserves reads through choices.
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long long a[1024] = {0};
  a[0] = 0x1122334455667788ULL;
  a[1023] = 0x8877665544332211ULL;
  for (unsigned i = 1; i < 1023; ++i) {
    a[i] = __VERIFIER_nondet_ulonglong();
    __VERIFIER_assert(a[0] == 0x1122334455667788ULL);
    __VERIFIER_assert(a[1023] == 0x8877665544332211ULL);
    if (i > 3) {
      unsigned j = __VERIFIER_nondet_uint();
      __VERIFIER_assume(j >= 3 && j < i);
      unsigned long long saved = a[j], second = a[2];
      if (__VERIFIER_nondet_uint() & 1)
        a[1] = 7;
      else
        a[1022] = 9;
      __VERIFIER_assert(a[j] == saved && a[2] == second);
      __VERIFIER_assert(a[0] == 0x1122334455667788ULL);
      __VERIFIER_assert(a[1023] == 0x8877665544332211ULL);
      __VERIFIER_assert(a[j] != 0x1234567887654321ULL || a[2] != 0xfedcba9876543210ULL);
    }
  }
  return 0;
}
