// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
#ifdef SANITIZER_TEST
unsigned __VERIFIER_nondet_uint(void) { return 100; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif

int main(void) {
  unsigned a[8];
  unsigned i = 0;
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u)
    return 0;
  a[i] = 0;
  while (a[i] != n) {
    int j = (int)(__VERIFIER_nondet_uint() & 3u);
    a[i] += 2;
    (a + 8)[-2 * j - 1] = 0;
  }
  return 0;
}
