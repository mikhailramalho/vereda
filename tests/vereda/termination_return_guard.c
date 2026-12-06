// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// Returning from main ends the run; the loop's own exit to the return stays (#361).
extern int __VERIFIER_nondet_int(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  if (n % 2)
    return 0;
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
