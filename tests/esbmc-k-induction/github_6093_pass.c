int main()
{
  int i, s = 0;
  for (i = 0; i < 3; i++)
    s++;
  __VERIFIER_assert(s == 3); // s_eq_3
}
// Imported from ESBMC regression/k-induction/github_6093_pass
// RUN: --k-induction --max-k-step 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
