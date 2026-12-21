// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_MODE
int __VERIFIER_nondet_int(void) { return 1; }
#endif
int main(void) {
  unsigned x = 0, y = 0;
  while (__VERIFIER_nondet_int()) {
    if (__VERIFIER_nondet_int()) { ++x; y += 2; }
    else { x += 2; ++y; }
  }
  return x == 7 && y == 9;
}
