// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: Walking main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
// The volatile pointer is loaded once before entering the loop.
static char *volatile seed;
int main(void) {
  char a[1000] = {0};
  seed = a;
  char *snapshot = seed;
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  int scan[4] = {1, 2, 0, 3};
  char *p = snapshot;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    {
      int tmp[1];
      tmp[0] = 0;
    }
    if (p) {
      if (*p) break;
      ++p;
    }
  }
  return 0;
}
