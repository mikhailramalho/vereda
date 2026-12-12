// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// An environment pointer can travel through a pointer-sized integer.
#include <stdint.h>

extern void *__VERIFIER_nondet_pointer(void);

int main(void) {
  uintptr_t address = (uintptr_t)__VERIFIER_nondet_pointer();
  if (address < 0x10000u)
    return 0;
  volatile uintptr_t slot = address;
  address = slot;
  (void)*(volatile unsigned char *)address;
  return 0;
}
