// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_MODE
int __VERIFIER_nondet_int(void) { return 101; }
#endif
int main(void) {
  int x = 101;
  unsigned y = 0;
  while (x > 100) { x = __VERIFIER_nondet_int(); y += 2; }
  return y == 2;
}
