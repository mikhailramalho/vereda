// RUN: --unwind 5 --termination --prune-const-writes
// RUN: --max-k-step 5 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// EXPECT-NOT: ^FAILED CHECK: non-termination$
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
