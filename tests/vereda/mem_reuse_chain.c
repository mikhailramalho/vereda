// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two objects that may each take a freed object's start never share it
// while both live, and the later one may take it only once the earlier is
// freed too (#1236).
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

int main(void) {
  char *a = malloc(4);
  if (!a)
    return 0;
  intptr_t oa = (intptr_t)a;
  free(a);
  char *b = malloc(4), *c = malloc(4);
  if (!b || !c)
    return 0;
  assert((intptr_t)b != (intptr_t)c);
  assert(!((intptr_t)b == oa && (intptr_t)c == oa));
  free(b);
  char *d = malloc(4);
  if (!d)
    return 0;
  assert((intptr_t)d != (intptr_t)c);
  free(c);
  free(d);
  return 0;
}
