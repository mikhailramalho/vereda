// RUN: -m64 --property-file %S/properties/termination.prp --unwind 2
// RUN: -m32 --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
#ifdef NATIVE_MODE
unsigned __VERIFIER_nondet_uint(void) { return 9; }
#endif
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 7) {
    unsigned x = 0;
    while (x != n) x += 2;
  }
  return 0;
}
