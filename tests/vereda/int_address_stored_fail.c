// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
// EXPECT: \[main\.invalid-pointer-dereference\.\d+\]
// MODE: FUTURE
// Vereda: verdict SUCCESSFUL
// A computed integer alone cannot designate outside memory.
#include <stdint.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  uintptr_t address = 0x10000u + (__VERIFIER_nondet_uint() & 255u);
  volatile uintptr_t slot = address;
  address = slot;
  (void)*(volatile unsigned char *)address;
  return 0;
}
