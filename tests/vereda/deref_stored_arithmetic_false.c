// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[2] = {1, 2};
  int **s = malloc(sizeof *s); if (!s) return 0;
  int take = __VERIFIER_nondet_int();
  *s = (take ? (int *)0xA000 : a) + 1;
  int r = 0;
  if (take) r = **s;
  free(s); return r;
}
