// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static int anchor;
static struct { int *anchor; void *p; } root;
__attribute__((noinline)) static void save(void) {
  void *p = malloc(8);
  uintptr_t address = (uintptr_t)p + 9;
  memcpy(&root.p, &address, sizeof address);
}
int main(void) {
  root.anchor = &anchor;
  save();
  return 0;
}
