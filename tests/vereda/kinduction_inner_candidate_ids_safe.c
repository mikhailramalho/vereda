// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: retrying with comparison candidates
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: retrying with relational candidates
// EXPECT-NOT: Dropped loop invariant candidate %i.0 \+ -1\*%call in \[-2147483648,0\)
// i < n holds at every inner header, including the exit. Its inverse must
// have a separate claim so rejecting it preserves the true comparison.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 2 || n > 100) return 0;
  for (int outer = 0; outer < 1000; ++outer) {
    int i = 0;
    while (i != n - 1) {
      if (__VERIFIER_nondet_int()) break;
      if (i < 0 || i >= n) return 0;
      if (__VERIFIER_nondet_int()) ++i;
      else {
        ++i;
        if (i != n - 1) ++i;
      }
    }
    if (i < 0 || i >= n) reach_error();
  }
  return 0;
}
