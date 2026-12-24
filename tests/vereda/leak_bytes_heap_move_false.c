// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// memmove leaves the only copy in g[3], which is then cleared.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
void **g;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 20 || n > 300)
    n = 20;
  g = calloc(n, sizeof *g);
  if (!g)
    return 0;
  g[2] = malloc(8);
  memmove(g + 1, g, (n - 1) * sizeof *g);
  g[3] = 0;
  return 0;
}
