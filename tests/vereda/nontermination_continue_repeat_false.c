// RUN: -m64 --property-file %S/properties/termination.prp --unwind 8
// RUN: -m32 --property-file %S/properties/termination.prp --unwind 8
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// A run whose nondet always takes the continue branch keeps every local as it
// is and never ends. loop-simplify would make that branch an inner loop, and
// t ends and starts again on every iteration; neither may hide the repeated
// loop-header state.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  while (x < y) {
    if (__VERIFIER_nondet_int())
      continue;
    y--;
    unsigned t = a;
    a = b * 3 + 1;
    b = t;
  }
  return (a ^ b) == 7;
}
