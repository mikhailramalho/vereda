// Two sequential loops in main: inductionHeaders orders the second loop first
// (step 0, which evaluates both headers) and the first loop second (step 1,
// which evaluates only its own header). Step 0 initially holds at bound 1 by
// assuming x in [0,4) from the first loop. Step 1 then drops x in [0,4) and is
// still inconclusive without abstracting any inner loop. Because step 0
// evaluated the first loop's header, step 0 must re-run (and drops y in [0,4)
// or fails); step 1 stays settled and is not solved again at bound 1.
// RUN: -m32 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate %x.0 in \[0,4\)
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION UNKNOWN:
// EXPECT-NOT: Resuming inductive step at bound 1
// EXPECT-NOT: (Solving inductive step[\s\S]*){5}
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 3);
    x++;
    if (x == 1000000)
      reach_error();
  }
  unsigned y = 0;
  while (__VERIFIER_nondet_uint()) {
    y++;
    if (x >= 4 && y == 1000000)
      reach_error();
  }
  return 0;
}
