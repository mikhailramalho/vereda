// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#764): g[n] is written over on one side of the branch
// only, where x is freed; on the other g[n] still holds x.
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
  if (__VERIFIER_nondet_int()) {
    g[n] = 0;
    free(x);
  }
  return 0;
}
