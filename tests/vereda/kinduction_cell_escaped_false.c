// An overlapping byte write must refute the proposed counter equality.
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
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
    if (__VERIFIER_nondet_int())
      ((unsigned char *)&y)[0] ^= 1;
  }
  return 0;
}
