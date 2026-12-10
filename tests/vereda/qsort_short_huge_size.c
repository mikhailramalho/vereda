// RUN: -m32 --unwind 3
// RUN: -m64 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// qsort of no elements may name any element size: nothing is compared or
// swapped, so the model must not make a buffer of that size. (One element
// of SIZE_MAX bytes is an invalid array, which ASan reports.)
#include <stdint.h>
#include <stdlib.h>

static int cmp(const void *a, const void *b) {
  (void)a;
  (void)b;
  return 0;
}

int main(void) {
  char x = 0;
  qsort(&x, 0, SIZE_MAX, cmp);
  return x;
}
