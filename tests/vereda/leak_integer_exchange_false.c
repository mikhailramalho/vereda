// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The value kept is outside the block.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
atomic_uintptr_t slot;
uintptr_t g, a[4];
int main(void) {
  atomic_store(&slot, (uintptr_t)malloc(4));
  g = atomic_exchange(&slot, 0) ^ 0xfff;
  return 0;
}
