// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: Walking main
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// A masked scan forces a walk. The outer loop needs arbitrary pointer
// offsets after the unwind bound, including its one-past exit state.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

int main(void) {
  char a[1000] = {0};
  int scan[4] = {1, 2, 0, 3};
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char *p = a;
  for (unsigned i = 0; i < n; ++i, ++p) {
    unsigned j = 0;
    while (scan[j & 3])
      ++j;
    if (*p)
      return j;
  }
  return 0;
}
