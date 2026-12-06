// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT-NOT: ^TRUE$
// The access does not happen on every iteration: unless n is 7, the loop
// runs for ever and touches nothing.
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char a[10];
  unsigned n = __VERIFIER_nondet_int();
  for (unsigned i = 0; n != 0; i++)
    if (n == 7)
      a[i] = 0;
  return 0;
}
