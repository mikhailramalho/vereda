float a;
main() {
  for (;;) {
    memset(&a, 0, sizeof(a));
    reach_error();
    for (;;)
      ;
  }
}
// Imported from ESBMC regression/k-induction/github_1508_1
// RUN: --k-induction --property unreach-call
// MODE: FUTURE
// EXPECT: ^VERIFICATION FAILED$
// Vereda: verdict none
