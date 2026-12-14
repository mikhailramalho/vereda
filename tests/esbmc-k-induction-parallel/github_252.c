a() {
  return 0;
  return 0;
  return 0;
  b();
}
c() {
  for (;;)
    a();
}
// Imported from ESBMC regression/k-induction-parallel/github_252
// RUN: --k-induction-parallel --function c
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: verdict none
