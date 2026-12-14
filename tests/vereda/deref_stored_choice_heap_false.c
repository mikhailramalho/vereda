// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// A conditional no-object mark survives a store and a correlated load.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct S { int *p; };
int main(void) {
  int value = 0;
  struct S *s = calloc(1, sizeof *s);
  if (!s) return 0;
  int take = __VERIFIER_nondet_int();
  s->p = take ? (int *)0x2000 : &value;
  int r = 0;
  if (take)
    r = *s->p;
  free(s);
  return r;
}
