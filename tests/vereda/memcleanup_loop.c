// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^TRUE$
// valid-memcleanup: each object a loop allocates it frees (#31).
#include <stdlib.h>
int main(void) {
  for (int i = 0; i < 3; ++i) {
    int *p = malloc(sizeof *p);
    free(p);
  }
  return 0;
}
