// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A constant pointer stored in a heap object is replaced by a valid one
// before the guarded read. Allocation failure is a safe exit.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct S { int *p; };
int main(void) {
  int value = 0;
  struct S *s = calloc(1, sizeof *s);
  if (!s) return 0;
  s->p = (int *)0x2000;
  s->p = &value;
  int r = 0;
  if (__VERIFIER_nondet_int())
    r = *s->p;
  free(s);
  return r;
}
