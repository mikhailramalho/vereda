// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: memcpy into a pointer that may be null answers FALSE_DEREF.
#include <stdlib.h>
#include <string.h>
int main(void) {
  char s[8] = "abcdefg";
  char *p = malloc(8);
  memcpy(p, s, 8);
  free(p);
  return 0;
}
