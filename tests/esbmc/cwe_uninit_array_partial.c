int main(void)
{
  int a[5];
  a[0] = 1;
  return a[1];
}
// Imported from ESBMC regression/esbmc/cwe_uninit_array_partial
// RUN: --ub-uninit-check --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  use of uninitialized variable: a$
