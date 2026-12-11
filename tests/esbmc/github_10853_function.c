int g;

void count(void)
{
  unsigned i = 0;
  __ESBMC_loop_invariant(i <= 3 && g == 0);
  for (; i < 3; i++)
    ;
}

int main(void)
{
  g = 1;
  return 0;
}
// Imported from ESBMC regression/esbmc/github_10853_function
// Needs: __ESBMC_loop_invariant
// Needs: --loop-invariant-check
// RUN: --loop-invariant-check --entry count --witness -
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^  content:\n    \[\]$
