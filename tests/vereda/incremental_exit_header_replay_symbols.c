// RUN: --incremental-bmc --max-k-step 3 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: \(2 checks, 3 symbols,
// EXPECT: ^VERIFICATION FAILED$
// Bound 2 replays the header bound 1 evaluated. The replay names its nondet
// value as before, so the resumed solver sees the same terms, not a copy.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = 0;
  while (__VERIFIER_nondet_int())
    ++n;
  __VERIFIER_assert(n != 2);
}
