// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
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
