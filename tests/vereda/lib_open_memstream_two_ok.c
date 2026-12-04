// Two open_memstream streams, each closed and each buffer freed once: no
// double free, use after free or leak, whichever buffers moved (#409).
// RUN: --unwind 2
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^(VERIFICATION SUCCESSFUL|TRUE)$
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char *p = 0, *q = 0;
  size_t n = 0, m = 0;
  FILE *a = open_memstream(&p, &n);
  if (!a)
    return 0;
  FILE *b = open_memstream(&q, &m);
  if (!b) {
    fclose(a);
    free(p);
    return 0;
  }
  fputs("a", a);
  fputs("b", b);
  fclose(a);
  fclose(b);
  free(p);
  free(q);
  return 0;
}
