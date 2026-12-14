// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// On these little-endian targets a byte store resets the counter. The
// static array lets the walker witness the repeated state.
#ifdef SANITIZER_TEST
unsigned __VERIFIER_nondet_uint(void) { return 100; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u)
    return 0;
  static unsigned a[2];
  a[0] = n;
  a[1] = 0;
  while (a[1] != a[0]) {
    a[1] += 2;
    ((unsigned char *)&a[1])[0] = 0;
  }
  return 0;
}
