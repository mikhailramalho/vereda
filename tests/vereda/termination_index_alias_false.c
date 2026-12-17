// RUN: -m32 --property-file %S/properties/termination.prp --unwind 4
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// An even index allows the variable write to reset the fixed counter.
#ifdef SANITIZER_TEST
unsigned __VERIFIER_nondet_uint(void) { return 100; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif

int main(void) {
  unsigned a[8];
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u)
    return 0;
  a[2] = 0; a[3] = 0;
  a[4] = 0; a[5] = 0; a[6] = 0; a[7] = 0;
  a[0] = 0;
  a[1] = n;
  while (a[0] != a[1]) {
    a[0] += 2;
    a[__VERIFIER_nondet_uint() & 6u] = 0;
  }
  return 0;
}
