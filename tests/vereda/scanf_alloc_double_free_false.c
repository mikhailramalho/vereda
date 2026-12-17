// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_FREE$
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  char *p = NULL;
  if (scanf("%m[a-z]", &p) == 1) {
    free(p);
    free(p);
  }
  return 0;
}
