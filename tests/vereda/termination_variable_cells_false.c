// RUN: -m32 --property-file %S/properties/termination.prp --unwind 4
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Changing the column allows the variable write to reset the fixed counter.
#ifdef SANITIZER_TEST
unsigned __VERIFIER_nondet_uint(void) { return 100; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif

int main(void) {
  unsigned a[2][4];
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u)
    return 0;
  a[0][2] = 0; a[0][3] = 0;
  a[1][0] = 0; a[1][1] = 0; a[1][2] = 0; a[1][3] = 0;
  a[0][0] = 0;
  a[0][1] = n;
  while (a[0][0] != a[0][1]) {
    a[0][0] += 2;
    a[__VERIFIER_nondet_uint() & 1u][0] = 0;
  }
  return 0;
}
