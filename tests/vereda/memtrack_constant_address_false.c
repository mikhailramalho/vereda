// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// Integer bytes in a declared pointer slot still need exact address recovery.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern void __VERIFIER_assume(int);
static int anchor;
static struct { int *anchor; void *p; } root;
__attribute__((noinline)) static void save(void) {
  void *p = malloc(8);
  __VERIFIER_assume((uintptr_t)p == 0x10000000u);
  uintptr_t address = 0x10000009u;
  memcpy(&root.p, &address, sizeof address);
}
int main(void) {
  root.anchor = &anchor;
  save();
  abort();
}
