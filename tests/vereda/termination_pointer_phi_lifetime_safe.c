// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// An argument root may be any object, so the lifetime markers of tmp in the
// loop are refused although tmp is unrelated (#376); hence UNKNOWN.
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
