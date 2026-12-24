// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The address an atomic exchange returns is kept in a variable or an array.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
extern unsigned __VERIFIER_nondet_uint(void);
atomic_uintptr_t slot;
uintptr_t g, a[4];
int main(void) {
  atomic_store(&slot, (uintptr_t)malloc(4));
  if (__VERIFIER_nondet_uint())
    g = atomic_exchange(&slot, 0);
  else
    a[__VERIFIER_nondet_uint() % 4] = atomic_exchange(&slot, 0);
  return 0;
}
