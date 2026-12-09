int main(void)
{
  int x = 5; // dead store: overwritten below before any read
  x = 6;
  return x;
}
// Imported from ESBMC regression/esbmc/cwe_dead_store_sarif
// Needs: --dead-store-check
// RUN: --dead-store-check
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: verdict none
