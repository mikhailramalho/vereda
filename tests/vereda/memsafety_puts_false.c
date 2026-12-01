// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: puts of a freed string answers FALSE_DEREF.
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char *p = malloc(4);
  if (!p)
    return 0;
  p[0] = 0;
  free(p);
  puts(p);
  return 0;
}
