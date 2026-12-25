// RUN: -m32 --property-file %S/properties/termination.prp --unwind 2
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// The loop runs for ever on the path that never calls the program's own bcmp.
extern int __VERIFIER_nondet_int(void);
unsigned char g;
void bcmp(void) { g = 1; }
int main(void) {
  while (g < 2) {
    if (__VERIFIER_nondet_int())
      bcmp();
  }
  return 0;
}
