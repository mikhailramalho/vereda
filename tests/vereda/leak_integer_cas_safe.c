// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A failed compare-and-exchange returns the address.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
atomic_uintptr_t slot;
uintptr_t g, a[4];
int main(void) {
  atomic_store(&slot, (uintptr_t)malloc(4));
  uintptr_t e = 0;
  atomic_compare_exchange_strong(&slot, &e, 1);
  g = e;
  atomic_store(&slot, 0);
  return 0;
}
