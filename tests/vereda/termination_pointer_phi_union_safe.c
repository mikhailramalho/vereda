// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: Walking main
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// Both select arms must be retained as possible objects.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

int main(void) {
  char a[1000] = {0}, b[1000] = {0};
  int scan[4] = {1, 2, 0, 3};
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char *p = a;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3])
      ++j;
    if (*p)
      return j;
    p = __VERIFIER_nondet_uint() ? a : b;
  }
  return 0;
}
