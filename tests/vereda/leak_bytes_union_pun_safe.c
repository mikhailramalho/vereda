// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer read back through a union from an integer converts the address
// (#75): it names the block now there, not the freed one (#2440).
#include <stdlib.h>
#include <stdint.h>
union { uintptr_t u; int *p; } x;
int main(void) {
  int *a = malloc(4);
  if (!a) return 0;
  x.u = (uintptr_t)a;
  free(a);
  int *b = malloc(4);
  if (!b) return 0;
  if ((uintptr_t)b == x.u) *x.p = 1;
  free(b);
  return 0;
}
