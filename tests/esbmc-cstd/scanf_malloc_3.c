#include <stdlib.h>
int main(int argc, char *argv[])
{
  int *arr = (int *)malloc(3 * sizeof(int));
  for(int i = 0; i < 3; i++)
  {
    scanf("%10d", &arr[i]);
  }
  for(int i = 0; i < 3; i++)
  {
    printf("%d", &arr[i]);
  }
}
// Imported from ESBMC regression/cstd/scanf_malloc_3
// RUN: --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: ESBMC does not check where scanf writes; malloc may fail, and scanf then stores through a null pointer (#718)
// MODE: KNOWNBUG
// Vereda: verdict FAILED
