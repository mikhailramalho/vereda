// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A constant pointer stored in a heap object retains its provenance
// when loaded on a guarded path. Allocation failure is a safe exit.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
struct S { int *p; };
int main(void) {
  struct S *s = calloc(1, sizeof *s);
  if (!s) return 0;
  s->p = (int *)0x2000;
  int take = __VERIFIER_nondet_int();
  __VERIFIER_assume(!take);
  int r = 0;
  if (take)
    r = *s->p;
  free(s);
  return r;
}
