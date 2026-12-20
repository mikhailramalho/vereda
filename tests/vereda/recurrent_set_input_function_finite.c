// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT-NOT: ^FALSE_TERMINATION$
// A program-defined function is not an existential input choice.
int __VERIFIER_nondet_int(void) { return 0; }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_int()) x += 2;
  return 0;
}
