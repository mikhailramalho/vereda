// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#764): g[n] = x at a symbolic index, then g[n] = 0 at the
// same one, so nothing holds x any more.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int **g;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n >= 4)
    return 0;
  g = malloc(4 * sizeof(int *));
  if (!g)
    return 0;
  int *x = malloc(sizeof(int));
  g[n] = x;
  g[n] = 0;
  return 0;
}
