// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// A constant pointer stored in a heap object keeps its mark when memcpy
// copies it to a global and an element past it is read on a guarded path.
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
struct S { int *p; };
struct S g;
int main(void) {
  struct S *s = malloc(sizeof *s);
  if (!s) return 0;
  s->p = (int *)0x2000;
  memcpy(&g, s, sizeof g);
  int r = 0;
  if (__VERIFIER_nondet_int())
    r = g.p[1];
  free(s);
  return r;
}
