// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1 --no-summarize-array-loops
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// Keep the LP64 signed-index policy unchanged pending the overflow decision.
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
