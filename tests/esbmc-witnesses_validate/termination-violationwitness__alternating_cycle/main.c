int main(void)
{
  int x = 0;
  while (x < 2)
  {
    if (x == 0)
      x = 1;
    else
      x = 0;
  }
  return 0;
}
// Imported from ESBMC regression/witnesses_validate/termination-violationwitness/alternating_cycle
// RUN: --property termination --max-inductive-step 3 --k-step 2 --unlimited-k-steps --ub-pointer-check=false
// EXPECT: ^VERIFICATION FAILED$
