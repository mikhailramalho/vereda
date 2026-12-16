// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^FALSE_MEMCLEANUP$
#include <stdio.h>
char *p;
int main(void) {
  scanf("%ms", &p);
  return 0;
}
