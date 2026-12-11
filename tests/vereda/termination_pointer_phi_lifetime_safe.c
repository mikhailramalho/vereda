// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// Lifetime admission permits tmp, but LLVM conservatively treats its volatile
// access as capturing the address; the scalar-write audit still refuses it.
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
__attribute__((noinline)) static int walk(char *a, unsigned n) {
  int scan[4] = {1, 2, 0, 3};
  char *p = a;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    {
      volatile int tmp[1];
      tmp[0] = 0;
    }
    if (*p) break;
    ++p;
  }
  return 0;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char a[1000] = {0};
  return walk(a, n);
}
