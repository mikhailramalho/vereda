// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Only a freed object's address is taken again (#753): live objects, a
// larger object after a free, and a local never get it.
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

int main(void) {
  char *a = malloc(4), *b = malloc(4);
  if (!a || !b)
    return 0;
  assert((intptr_t)a != (intptr_t)b);
  intptr_t old = (intptr_t)a;
  free(a);
  char *big = malloc(8);
  char local[4];
  assert(!big || (intptr_t)big != old);
  assert((intptr_t)local != old && (intptr_t)local != (intptr_t)b);
  free(b);
  free(big);
  return 0;
}
