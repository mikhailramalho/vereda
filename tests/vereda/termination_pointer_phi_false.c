// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// The infinite branch first becomes reachable after the unwind bound.
// Fixing the pointer to its entry offset would miss it.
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
    if (p == a + 17)
      for (;;) {}
  }
  return 0;
}
