// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

struct box { int *volatile pointer; };

int main(void) {
  int value = 7;
  struct box *p = malloc(sizeof *p);
  if (!p) abort();
  p->pointer = &value;
  free(p);
  int *q = p->pointer;
  return *q;
}
