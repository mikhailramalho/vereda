int main()
{
  unsigned int a;

  if(a < 10)
  {
    __VERIFIER_assert(a > 10);
  }

  return 0;
}
// Imported from ESBMC regression/esbmc/github_1054
// EXPECT: ^VERIFICATION FAILED$
