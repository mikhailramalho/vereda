// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
char a[4];
char b[4];
int main(void) {
  uintptr_t x = (uintptr_t)a + sizeof a;
  if (x == (uintptr_t)b)
    *(char *)x = 1;    /* PNVI-ae-udi: ambiguous, resolved as b by use: valid */
  return 0;
}
