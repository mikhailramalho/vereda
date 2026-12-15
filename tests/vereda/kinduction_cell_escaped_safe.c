// Escaped counter addresses are updated by a callee; the relation has no bound.
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: Loop invariant candidate .* in \[0,1\)
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
unsigned x, y;
unsigned *left = &x, *right = &y;
__attribute__((noinline)) void advance(unsigned *a, unsigned *b) {
  *a = 3 * *a + 1;
  *b = 3 * *b + 1;
}
int main(void) {
  x = y = 0;
  while (__VERIFIER_nondet_int()) {
    if (__VERIFIER_nondet_int() && x != y) reach_error();
    advance(left, right);
  }
  return 0;
}
