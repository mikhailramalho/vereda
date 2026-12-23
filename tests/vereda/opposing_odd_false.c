// RUN: -m32 --unwind 16
// RUN: -m64 --unwind 16
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// An odd extent leaves the middle element untouched.
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int a[25];
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 21 || n > 25)
    return 0;
  for (int i = 0; i < n / 2; ++i) {
    a[n - 1 - i] = 1;
    a[i] = 1;
  }
  __VERIFIER_assert(a[n / 2] == 1);
}
