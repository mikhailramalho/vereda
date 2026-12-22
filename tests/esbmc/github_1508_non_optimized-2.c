float a;
main() {
  for (;;) {
    memset(&a, 0, sizeof(a)-1);
    reach_error();
    for (;;)
      ;
  }
}
// Imported from ESBMC regression/esbmc/github_1508_non_optimized-2
// RUN: --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// MODE: FUTURE
// EXPECT: ^VERIFICATION FAILED$
// Vereda: verdict none
