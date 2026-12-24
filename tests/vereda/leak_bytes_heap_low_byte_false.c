// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A nondet low byte can move a pointer out of a block of 8 bytes.
#include <stdlib.h>
#include <string.h>
extern unsigned char __VERIFIER_nondet_uchar(void);
struct node {
  int key;
  char *p;
} *n;
char **g, **h;
int main(void) {
  g = calloc(1, sizeof *g);
  h = calloc(1, sizeof *h);
  n = calloc(1, sizeof *n);
  char *a = malloc(8), *b = malloc(8), *c = malloc(8);
  if (!g || !h || !n || !a || !b || !c)
    abort();
  *g = a + 4;
  *h = b + 4;
  n->p = c + 4;
  a = b = c = 0;
  *(unsigned char *)&n->p = __VERIFIER_nondet_uchar();
  return 0;
}
