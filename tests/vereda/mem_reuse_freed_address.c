// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_FREE$
// A heap object may take the address of one freed before it (#753), so the
// integers of the two pointers can be equal and x is then freed twice.
#include <stdint.h>
#include <stdlib.h>

int main(void) {
  int *y = malloc(sizeof(int));
  if (!y)
    return 0;
  intptr_t ay = (intptr_t)y;
  free(y);
  int *x = malloc(sizeof(int));
  if (!x)
    return 0;
  if ((intptr_t)x == ay)
    free(x);
  free(x);
  return 0;
}
