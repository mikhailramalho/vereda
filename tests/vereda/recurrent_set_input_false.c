// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
extern _Bool __VERIFIER_nondet_bool(void);
#ifdef NATIVE_MODE
_Bool __VERIFIER_nondet_bool(void) { return 1; }
#endif
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_bool()) x += 2;
  return x == 2;
}
