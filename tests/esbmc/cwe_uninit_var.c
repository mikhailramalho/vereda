extern int __VERIFIER_nondet_int(void);

int main(void)
{
  int x;
  if (__VERIFIER_nondet_int())
    x = 1;
  return x;
}
// Imported from ESBMC regression/esbmc/cwe_uninit_var
// RUN: --ub-uninit-check --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  use of uninitialized variable: x$
