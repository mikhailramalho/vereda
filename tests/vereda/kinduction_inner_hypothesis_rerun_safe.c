// The first transition can exit with arbitrary y. A checked entry and
// one back-edge hypothesis suffice once the outer relation is available.
// RUN: -m32 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Retrying with inner back-edge hypotheses at bound 1
// EXPECT-NOT: Inductive step k = 1 inconclusive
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
      for (int j = k; j < n; ++j)
        y = 1;
      if (y != 0)
        reach_error();
    }
  }
  return 0;
}
