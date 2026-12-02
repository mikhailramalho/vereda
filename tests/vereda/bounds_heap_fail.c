// A write one element past a heap array fails, worded as ESBMC's check for
// a heap array; the elements below it pass (the index is nondet, at most 4).
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.heap-array-bounds-violated\.1\]  line 17  dereference failure: array bounds violated: heap object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  int *p = malloc(4 * sizeof(int));
  if (!p)
    return 0;
  unsigned i = __VERIFIER_nondet_uint();
  if (i <= 4)
    p[i] = 1;
  free(p);
  return 0;
}
