int main()
{
  const int ARRAY_SIZE = 10;
  long packet[ARRAY_SIZE];
  return 0;
}
// Imported from ESBMC regression/esbmc/github_5007
// RUN: --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
