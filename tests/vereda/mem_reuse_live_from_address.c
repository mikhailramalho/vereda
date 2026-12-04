// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A freed object's address converted back to a pointer, where a new object
// took it, points into the new object, which is alive (#753).
#include <stdint.h>
#include <stdlib.h>
int main(void) {
  int *y = malloc(4);
  if (!y) return 0;
  uintptr_t ay = (uintptr_t)y;
  free(y);
  int *x = malloc(4);
  if (!x) return 0;
  *x = 1;
  if ((uintptr_t)x == ay)
    return *(int *)ay; /* the live x's bytes: valid */
  free(x);
  return 0;
}
