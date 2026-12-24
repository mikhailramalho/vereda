// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// EXPECT: ^VERIFICATION FAILED$
// Twin of termination_realloc_callback_safe.c: the program ends in a loop.
#include <stdlib.h>

static int handler(void) { return 1; }
int (*volatile taken)(void) = handler;
volatile int stay = 1;

int main(void) {
  char *p = realloc(0, 1);
  if (p) p = realloc(p, 2);
  while (stay) {
  }
  return taken == 0;
}
