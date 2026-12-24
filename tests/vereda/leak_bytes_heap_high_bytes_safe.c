// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The top bytes of a 64-bit pointer rewritten with the zeros they hold.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
char **g;
int main(void) {
  g = malloc(sizeof *g);
  if (!g)
    return 0;
  char *p = malloc(8);
  if (!p || (uint64_t)(uintptr_t)p >> 48) {
    free(p);
    free(g);
    return 0;
  }
  *g = p;
  p = 0;
  if (sizeof *g == 8)
    memset((char *)g + 6, 0, 2);
  return 0;
}
