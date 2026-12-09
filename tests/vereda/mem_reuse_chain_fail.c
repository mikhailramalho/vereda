// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// A freed object's start may be taken again and again: by b once a is
// freed, then by c once b is freed too (#1236).
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

int main(void) {
  char *a = malloc(4);
  if (!a)
    return 0;
  intptr_t oa = (intptr_t)a;
  free(a);
  char *b = malloc(4);
  if (!b)
    return 0;
  intptr_t ob = (intptr_t)b;
  free(b);
  char *c = malloc(4);
  if (!c)
    return 0;
  assert(!(ob == oa && (intptr_t)c == oa));
  free(c);
  return 0;
}
