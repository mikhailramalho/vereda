// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The bytes in reverse order form another address.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
unsigned char g[sizeof(void *)];
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  const unsigned char *s = (const unsigned char *)&p;
  for (unsigned i = 0; i < sizeof p; i++)
    g[i] = s[sizeof p - 1 - i];
  p = 0;
  return 0;
}
