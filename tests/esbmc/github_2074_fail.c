/* #2074: the nil argument must leave x unconstrained, not fix its interval. */
int f(unsigned char x)
{
  __VERIFIER_assert(x != 200); // x can be 200
  return x;
}
// Imported from ESBMC regression/esbmc/github_2074_fail
// RUN: --function f
// EXPECT: ^VERIFICATION FAILED$
// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict none
