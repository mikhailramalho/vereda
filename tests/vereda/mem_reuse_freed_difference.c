// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_FREE$
// As mem_reuse_freed_address.c, comparing the addresses' difference with 0,
// which InstCombine would turn into a comparison of the pointers (#753).
#include <stdint.h>
#include <stdlib.h>
int main(void) {
  int *y = malloc(4);
  if (!y) return 0;
  uintptr_t ay = (uintptr_t)y;
  free(y);
  int *x = malloc(4);
  if (!x) return 0;
  if ((uintptr_t)x - ay == 0)
    free(x);
  free(x);
  return 0;
}
