// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT-NOT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
#ifdef NATIVE_MODE
unsigned __VERIFIER_nondet_uint(void) { return 9; }
#endif
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 14u;
  unsigned x = 0;
  while (x != n) x += 2;
  return 0;
}
