/* #2074: --function leaves the entry point's arguments nil, and interval
 * analysis dereferenced them. */
int f(unsigned char x)
{
  __VERIFIER_assert(x <= 255); // x fits in a byte
  return x;
}
// Imported from ESBMC regression/esbmc/github_2074
// RUN: --function f
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict none
