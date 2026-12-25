// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A function whose address is taken could run in a bodyless call, but not in
// what the model of realloc calls: the check of its argument and memcpy.
#include <stdlib.h>

static int handler(void) { return 1; }
int (*volatile taken)(void) = handler;

int main(void) {
  char *p = 0;
  for (int i = 1; i < 1000; i++) {
    char *q = realloc(p, i);
    if (!q)
      break;
    p = q;
  }
  free(p);
  return taken != 0;
}
