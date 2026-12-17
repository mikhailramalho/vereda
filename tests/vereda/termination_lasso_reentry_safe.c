// RUN: --property termination --unwind 5
// RUN: --property termination --max-k-step 5
// EXPECT: ^TRUE$
// EXPECT: repeated loop-header state
// EXPECT-NOT: ^FALSE_TERMINATION$
// Each entry repeats the initial inner phi. The step is an
// invariant of one activation, but changes across the outer backedge.
int main(void) {
  unsigned step = 2;
  for (unsigned i = 0; i < 3; ++i) {
    unsigned x = 3;
    while (x) x = x > step ? x - step : 0;
    step ^= 3;
  }
  return 0;
}
