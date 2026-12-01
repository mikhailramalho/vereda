__attribute__((annotate("__ESBMC_inf_size")))
_Bool __ESBMC_my_array[1];

int main()
{
  unsigned long int my_value;
  __ESBMC_my_array[my_value] = 1;
  return 0;
}
// Imported from ESBMC regression/esbmc/github_1431
// Needs: __ESBMC_ arrays of unbounded size
// EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict FAILED
