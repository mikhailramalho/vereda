extern int __VERIFIER_nondet_int(void);

int main(void)
{
  int x = __VERIFIER_nondet_int();
  for (int i = 0; i < x + 1; i++)
    break;
  return 0;
}
// Imported from ESBMC regression/esbmc/github_9885_yaml_target_for_condition
// RUN: --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "target"\n.*\n.*\n.*\n\s*line: 6\n\s*column: 19$
// Vereda: unmet EXPECT: type: "target"\n.*\n.*\n.*\n\s*line: 6\n\s*column: 19$
// MODE: FUTURE
// Vereda: verdict FAILED
