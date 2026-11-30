// An access through another pointer into the freed object fails: g, a
// global, holds a or b, and only a is freed, so the read fails only where
// g was set to a.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 21  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
int *g;

int main(void) {
  int *a = malloc(sizeof(int)), *b = malloc(sizeof(int));
  if (!a || !b)
    return 0;
  *a = 1;
  *b = 2;
  g = __VERIFIER_nondet_int() ? a : b;
  free(a);
  return *g;
}
