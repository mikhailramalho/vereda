// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// The pointer view of a union a call without a body filled with 8 is
// address 8, in the first page (natively: SEGV on address 0x8).
#include <stdint.h>
union U { uintptr_t u; int *p; };
extern void fill(union U *);
int main(void) {
  union U x;
  fill(&x);
  if (x.u != 8)
    return 0;
  if (x.p)
    return *x.p;
  return 0;
}
