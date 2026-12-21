// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
extern _Bool __VERIFIER_nondet_bool(void);
#ifdef NATIVE_MODE
_Bool __VERIFIER_nondet_bool(void) { return 1; }
#endif
int main(void) {
  _Bool b = __VERIFIER_nondet_bool();
  unsigned x = 0;
  while (x != (unsigned)b) x += 2;
  return 0;
}
