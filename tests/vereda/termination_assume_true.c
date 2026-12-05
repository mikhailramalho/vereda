// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// Every admitted run ends. The proof copy exposes the assumption to SCEV;
// the original module remains available for the ordinary walk.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);

int main(void) {
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 0 && n % 2 == 0);
  for (int i = 0; i != n; i += 2)
    ;
  return 0;
}
