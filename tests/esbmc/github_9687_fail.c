extern int __VERIFIER_nondet_int(void);
int main(void)
{
  int x = __VERIFIER_nondet_int();
  int y = x + 1;
  return y;
}
// Imported from ESBMC regression/esbmc/github_9687_fail
// RUN: --ub-signed-overflow-check --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --no-assertions --witness -
// MODE: FUTURE
// EXPECT: ^    format_version: "2\.1"$
// EXPECT: ^              format: "ext_c_expression"$
// EXPECT: ^VERIFICATION FAILED$
// Vereda: verdict FAILED
