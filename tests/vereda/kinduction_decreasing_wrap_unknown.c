// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --no-summarize-array-loops
// EXPECT: Dropped loop invariant candidate
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A symbolic exit keeps this candidate-rejection test on the default schedule.
// The path taking every back edge still reaches the unsigned-wrap violation.
// Unsigned arithmetic is defined. The proposed signed distance eventually
// crosses INT_MAX and must not hide the reachable violation after the loop.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  int i = 0;
  unsigned k = 0;
  while (i < 1073741825 && __VERIFIER_nondet_uint()) {
    k -= 2;
    ++i;
  }
  if (k == 2147483646u)
    reach_error();
}
