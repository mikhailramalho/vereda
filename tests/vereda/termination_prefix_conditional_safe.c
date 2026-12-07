// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// A write prefix must leave every unreached byte at its entry value.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n > 8 && n < 1000);
  unsigned char a[1024] = {0};
  for (unsigned long i = 0; i < n; ++i) {
    if (a[i]) { for (;;) {} }
    if (__VERIFIER_nondet_uint()) a[i] = 1;
    if (__VERIFIER_nondet_uint()) a[i] = 2;
  }
  return 0;
}
