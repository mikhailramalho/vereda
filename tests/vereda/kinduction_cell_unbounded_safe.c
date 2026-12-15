// Affine equality over wrapping counters, without finite scalar bounds.
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: Loop invariant candidate .* in \[0,1\)
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
unsigned x, y;
int main(void) {
  x = y = 0;
  while (__VERIFIER_nondet_int()) {
    if (__VERIFIER_nondet_int() && x != y) reach_error();
    x = 3 * x + 1;
    y = 3 * y + 1;
  }
  return 0;
}
