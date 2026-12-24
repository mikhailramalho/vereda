// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// Returning pointers must not hide an unrelated loss at the same checkpoint.
#include <stdlib.h>
#include <string.h>
static char bytes[sizeof(void *)];
struct result { void *p; void *q; };
static struct result make(void) {
  void *lost = malloc(10);
  memcpy(bytes, &lost, sizeof lost);
  bytes[0] ^= 0xff; // no longer an address in the block
  return (struct result){malloc(12), malloc(14)};
}
int main(void) {
  struct result r = make();
  free(r.p); free(r.q);
}
