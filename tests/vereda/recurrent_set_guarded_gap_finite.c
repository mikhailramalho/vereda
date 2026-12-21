// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT-NOT: ^FALSE_TERMINATION$
extern unsigned __VERIFIER_nondet_uint(void);
#ifdef NATIVE_MODE
unsigned __VERIFIER_nondet_uint(void) { return 8; }
#endif
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 7u, a = 0, b = n;
  while (a != b) { ++a; b += n < 8 ? 0u : 1u; }
  return 0;
}
