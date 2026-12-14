// From #1755
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
// SCEV still declines the signed index. The search reaches zero by 63
// from any start in [0,31], so the summary proves termination without wrap.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[64];
  for (unsigned j = 0; j < sizeof a; ++j)
    a[j] = 1;
  a[63] = 0;
  int i = __VERIFIER_nondet_uint() & 31;
  while (a[i]) ++i;
  return 0;
}

// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
