// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A constant pointer stored in a heap object, maybe replaced by a valid
// one, is read only where it is not the constant. Allocation failure is a
// safe exit.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct S { int *p; };
int main(void) {
  int value = 0;
  struct S *s = calloc(1, sizeof *s);
  if (!s) return 0;
  s->p = (int *)0x1000;
  if (__VERIFIER_nondet_int())
    s->p = &value;
  int r = 0;
  if (s->p != (int *)0x1000)
    r = *s->p;
  free(s);
  return r;
}
