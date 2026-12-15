// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// A constant address past the first page that names no object, read
// directly and after a trip through a heap object: both are invalid, as an
// address the program made up is no memory outside it (ASan: SEGV on
// address 0x10000).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct st { const int *c; };
int main(void) {
  const int *p = (const int *)0x10000;
  if (__VERIFIER_nondet_int())
    return *p;
  struct st *s = calloc(1, sizeof *s);
  if (!s)
    return 0;
  s->c = p;
  int r = *s->c;
  free(s);
  return r;
}
