// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_FREE$
// As mem_reuse_freed_address.c, with the freed address one of two a select
// picks, which InstCombine would turn into a select of the pointers (#753).
#include <stdint.h>
#include <stdlib.h>
int __VERIFIER_nondet_int(void);
int main(void) {
  int *p = malloc(4), *q = malloc(4);
  if (!p || !q) return 0;
  uintptr_t a = __VERIFIER_nondet_int() ? (uintptr_t)p : (uintptr_t)q;
  free(p);
  int *x = malloc(4);
  if (!x) return 0;
  if ((uintptr_t)x == a)
    free(x);
  free(x);
  free(q);
  return 0;
}
