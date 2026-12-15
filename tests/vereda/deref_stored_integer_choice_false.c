// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
#include <stdint.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = 0;
  int **s = malloc(sizeof *s); if (!s) return 0;
  uintptr_t u = __VERIFIER_nondet_int() ? 0x3000 : 0x5000;
  *s = (int *)u;
  int r = **s;
  free(s); return r;
}
