// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <stdio.h>
int main(void) {
  char *p = NULL;
  scanf("%m[ab]", &p);
  return 0;
}
