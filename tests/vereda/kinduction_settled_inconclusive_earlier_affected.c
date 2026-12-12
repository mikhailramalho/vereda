// Two sequential loops in main: step 0 is the second loop and evaluates both
// headers; step 1 is the first loop and evaluates only its own header.
// Step 1 drops x in [0,4) and remains inconclusive. This invalidates step 0,
// which must run again but still holds: y stays below 3 independently of x.
// The restarted round then reaches settled-inconclusive step 1 and skips it.
// Reverting the settled-inconclusive skip takes 5 solves instead of 4.
// RUN: -m32 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate %x.0 in \[0,4\)
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: (Inductive step k = 1 holds[\s\S]*){2}
// EXPECT: (Solving inductive step[\s\S]*){4}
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
    __VERIFIER_assert(y < 3);
    y = (y + 1) % 3;
    if (x >= 4 && y >= 4)
      reach_error();
  }
  return 0;
}
