// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: Termination not shown without a walk: SCEV cannot bound the loop
// EXPECT: Summarised 2 array loop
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
