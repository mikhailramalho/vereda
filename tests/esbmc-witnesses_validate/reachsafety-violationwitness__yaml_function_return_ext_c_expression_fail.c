extern int __VERIFIER_nondet_int(void);

int main(void)
{
  int x = __VERIFIER_nondet_int();
  if (x < 100)
    x = x + 1;
  return x;
}
// Imported from ESBMC regression/witnesses_validate/reachsafety-violationwitness/yaml_function_return_ext_c_expression_fail
// RUN: --ub-signed-overflow-check --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --no-assertions --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
