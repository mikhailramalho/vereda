// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DRETURN_END
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DRETURN_END -m32
// EXPECT: ^FALSE_MEMTRACK$
// EXPECT: ^VERIFICATION FAILED$
// Overwriting p retires its old value as a leak root before exit.
#include <stdlib.h>
int main(void) {
  int *p = malloc(4);
  p = malloc(4);
  free(p);
#ifdef RETURN_END
  return 0;
#else
  exit(0);
#endif
}
