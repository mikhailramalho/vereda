// The buffer of an open_memstream stream may move at each fflush and at
// fclose, but *ptr always holds where it is, or null where fclose could not
// reallocate it: reading through *ptr after each, and freeing it, is valid,
// and the buffers it left were freed (#409).
// RUN: --unwind 2
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^(VERIFICATION SUCCESSFUL|TRUE)$
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char *p = 0;
  size_t n = 0;
  FILE *o = open_memstream(&p, &n);
  if (!o)
    return 0;
  fputs("hello", o);
  fflush(o);
  char c = p[0];
  fflush(o);
  c += p[0];
  fclose(o);
  if (p)
    c += p[0];
  free(p);
  return c;
}
