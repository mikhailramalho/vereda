// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  char *p = NULL;
  if (scanf("%ms", &p) == 1)
    free(p);
  return 0;
}
