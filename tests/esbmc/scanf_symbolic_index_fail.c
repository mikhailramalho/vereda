#include <assert.h>
#include <stdio.h>

int main()
{
  int arr[3] = {1, 2, 3};
  unsigned i;
  __VERIFIER_assume(i < 3);
  int r = sscanf("5", "%d", &arr[i]);
  if (r == 1)
    assert(arr[i] == 5);
  return 0;
}
// Imported from ESBMC regression/esbmc/scanf_symbolic_index_fail
// EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict SUCCESSFUL
// The program is safe: sscanf writes exactly what the source string gives, so the assertion holds. ESBMC's FAILED comes from its havoc of scanf destinations.
