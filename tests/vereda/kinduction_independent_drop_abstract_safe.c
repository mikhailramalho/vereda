// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: Inductive step division abstraction SAT; solving exact step
// EXPECT: Dropped loop invariant candidate %z[^ ]* in
// EXPECT-NOT: Dropped loop invariant candidate %x[^ ]* in
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// The abstract remainder can leave x's [0,3) range, so only an exact model
// may drop candidates in a batch: the exact step drops z's wrong scalar range
// and keeps x's, which proves the program safe. Affine proposals may be refuted.
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  int x = 0;
  unsigned z = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 2);
    __VERIFIER_assert(z < 2);
    if (x >= 3)
      reach_error();
    x = (x + 1) % 3;
    ++z;
  }
}
