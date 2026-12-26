// main's loop holds at bound 1; count's loop drops y in [0,4) and is still
// inconclusive without abstracting any inner loop. The restarted round must
// not solve count's step a second time with the same candidate list. The
// branch fact learner solves main's step once more for its transition.
// RUN: -m32 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate %y.0 in \[0,4\)
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION UNKNOWN:
// EXPECT-NOT: Resuming inductive step at bound 1
// EXPECT-NOT: (Solving inductive step[\s\S]*){5}
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
static void count(void) {
  unsigned y = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(y < 3);
    y++;
    if (y == 1000000)
      reach_error();
  }
}
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x)
      reach_error();
  }
  count();
}
