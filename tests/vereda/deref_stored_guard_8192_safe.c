// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A constant pointer stored in a heap object is replaced by a valid one
// on the paths that read it. Allocation failure is a safe exit.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct S { int *p; };
int main(void) {
  int value = 0;
  struct S *s = calloc(1, sizeof *s);
  if (!s) return 0;
  s->p = (int *)0x2000;
  int take = __VERIFIER_nondet_int();
  if (take)
    s->p = &value;
  int r = 0;
  if (take)
    r = *s->p;
  free(s);
  return r;
}
