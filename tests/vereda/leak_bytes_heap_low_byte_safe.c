// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A low byte written over a pointer leaves it inside its block.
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
  char *a = malloc(1024), *b = malloc(1024), *c = malloc(1024);
  if (!g || !h || !n || !a || !b || !c)
    abort();
  *g = a + 512;
  *h = b + 512;
  n->p = c + 512;
  a = b = c = 0;
  *(unsigned char *)g = 0x10;
  memset(h, 0, 1);
  *(unsigned char *)&n->p = __VERIFIER_nondet_uchar();
  return 0;
}
