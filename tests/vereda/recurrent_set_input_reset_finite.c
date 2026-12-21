// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT-NOT: ^FALSE_TERMINATION$
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_MODE
int __VERIFIER_nondet_int(void) { return 101; }
#endif
int main(void) {
  int x = 101;
  while (x > 100) x = __VERIFIER_nondet_int() & 63;
  return 0;
}
