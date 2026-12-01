// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: a write past a heap array answers FALSE_DEREF.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char *p = malloc(8);
  if (!p)
    return 0;
  unsigned i = __VERIFIER_nondet_uint();
  if (i <= 8)
    p[i] = 0;
  free(p);
  return 0;
}
