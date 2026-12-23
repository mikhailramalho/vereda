// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <stdlib.h>
#include <string.h>
static struct { void *p; unsigned char buf[65536]; } root;
int main(void) {
  void *q = malloc(8);
  root.p = malloc(4);
  memcpy(root.buf + 65536 - sizeof q, &q, sizeof q);
  abort();
}
