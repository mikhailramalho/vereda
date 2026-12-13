// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// SV-COMP assumes malloc never fails, so with a property file the unchecked
// dereference is safe. memsafety_deref_false is the same program with
// --force-malloc-success=false, where malloc may return null.
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof(int));
  *p = 1;
  free(p);
  return 0;
}
