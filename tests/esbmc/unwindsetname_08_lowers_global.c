#include <assert.h>

void compute_sum(void)
{
  int sum = 0;
  for (int i = 0; i < 10; i++)
    sum += i;
  assert(sum == 45);
}

int main(void)
{
  compute_sum();
  return 0;
}
// Imported from ESBMC regression/esbmc/unwindsetname_08_lowers_global
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Without a bound it is safe: ESBMC (incremental BMC and k-induction) and Vereda agree; its imported failure was only ESBMC's bound.
