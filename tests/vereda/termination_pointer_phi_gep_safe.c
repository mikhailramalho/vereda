// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// A pointer phi rooted in a GEP evaluated before the loop (#376).
// EXPECT: Walking main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  unsigned k = __VERIFIER_nondet_uint();
  __VERIFIER_assume(k < 10);
  char a[1010] = {0};
  int scan[4] = {1, 2, 0, 3};
  char *p = a + k;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (*p) break;
    ++p;
  }
  return 0;
}
