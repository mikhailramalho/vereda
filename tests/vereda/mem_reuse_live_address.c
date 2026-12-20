// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A larger allocation can reuse the start, but must miss both an
// existing live neighbor and a local laid out later.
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
  char *big = malloc(64);
  char local[4];
  if (big && (intptr_t)big == old) {
    assert((uintptr_t)b - (uintptr_t)big >= 64);
    assert((uintptr_t)local - (uintptr_t)big >= 64);
  }
  assert((intptr_t)local != old && (intptr_t)local != (intptr_t)b);
  free(b);
  free(big);
  return 0;
}
