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
  unsigned i = __VERIFIER_nondet_uint() & 6u;
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u)
    return 0;
  a[i] = 0;
  while (a[i] != n) {
    unsigned k = __VERIFIER_nondet_uint() & 3u;
    a[i] += 2;
    a[((k & 3u) << 1) | 1u] = 0;
  }
  return 0;
}
