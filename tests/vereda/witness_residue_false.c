// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: loop_invariant
// One increment breaks the proposed residue on the first iteration.
extern void reach_error(void);
extern unsigned value;
static void inner(void) {
  for (unsigned j = 0; j < 1; ++j)
    ++value;
}
int main(void) {
  unsigned outer = 0;
  while (outer < 300) {
    inner();
    if (value % 2 != 0)
      reach_error();
    ++outer;
  }
}
unsigned value;
