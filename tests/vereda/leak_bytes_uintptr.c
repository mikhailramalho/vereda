// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: KNOWNBUG
// Needs #2440: an integer store keeps no pointer provenance.
// expect SUCCESSFUL (valid-memtrack): a global uintptr_t holds the pointer
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
uintptr_t g;
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  g = (uintptr_t)p;
  p = 0;
  return 0;
}
