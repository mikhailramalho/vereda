// RUN: --unwind 5 --termination --prune-const-writes
// RUN: --max-k-step 5 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: repeated loop-header state
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The steps 2, 3 and 7 make each inner execution finite. The nonlinear
// update keeps the ranking shortcut from bypassing the snapshot check.
int main(void) {
  unsigned step = 2;
  for (unsigned i = 0; i < 3; ++i) {
    unsigned x = 3;
    while (x) x = x > step ? x - step : 0;
    step = step * step - step + 1;
  }
  return 0;
}
