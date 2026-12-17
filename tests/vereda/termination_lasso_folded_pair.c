// RUN: --property termination --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// The initial decrement may overflow. The backedge decrement cannot,
// so preparation can merge an overflow intrinsic with a rebuilt pair.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  int i = n - 1;
  while (i >= 0) {
    i = n + 1;
    while (i < 5)
      ++i;
    --i;
  }
}
