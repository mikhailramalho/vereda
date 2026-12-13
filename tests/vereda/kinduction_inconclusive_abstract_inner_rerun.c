// At bound 1 the first inductive step abstracts both inner loops, proposes
// relational candidates for the outer header, and still ends inconclusive
// (restoring a suspended candidate too). Because abstractInner was non-empty,
// the driver must not settle the inconclusive step: retrying at bound 1 from
// abstractInner = {} with the new outer candidates keeps the second inner loop
// unreachable and proves safety at bound 1.
// RUN: -m32 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: Inductive step k = 1 holds
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n >= 1000)
    return 0;
  int k = n;
  for (int i = 0; i < n; ++i) {
    if (__VERIFIER_nondet_int()) {
      for (k = 0; k < n; ++k) {}
    } else {
      int y = 0;
      // An arbitrary y = 1 can persist for any number of visits, so even
      // inner back-edge hypotheses need the retry from the actual entry.
      for (int j = k; j < n || (y && __VERIFIER_nondet_int()); j = n)
        y = 1;
      if (y != 0)
        reach_error();
    }
  }
  return 0;
}
