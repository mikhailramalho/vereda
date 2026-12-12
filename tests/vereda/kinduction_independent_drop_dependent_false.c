// RUN: -m32 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate %a\.0 in \[0,3\)\n(?:.*\n)+?.*Dropped loop invariant candidate %b\.0 in \[0,2\)
// EXPECT-NOT: Dropped loop invariant candidate %b\.0 in \[0,2\)\n.*Dropped loop invariant candidate %a
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// b's [0,2) range holds only while a's [0,3) range does. The step refutes a's
// and queries b's under both hypotheses, where it holds; b's must still be
// checked again without a's, which drops it, and the program fails.
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  unsigned a = 0, b = 0;
  while (__VERIFIER_nondet_uint()) {
    if (b == 2)
      reach_error();
    b = a >> 1;
    __VERIFIER_assert(a < 2);
    ++a;
  }
}
