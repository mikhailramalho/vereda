// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// A constant pointer stored in a heap object retains its provenance
// when loaded on a guarded path. Allocation failure is a safe exit.
#include <stdlib.h>
struct S { int *p; };
int main(void) {
  struct S *s = calloc(1, sizeof *s);
  if (!s) return 0;
  s->p = (int *)0x1000;
  int r = 0;
  if (s->p)
    r = *s->p;
  free(s);
  return r;
}
