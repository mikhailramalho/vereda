// RUN: -m32 --dump-ir-only
// RUN: -m64 --dump-ir-only
// EXPECT: ^define .*@main\(
// EXPECT-NOT: vereda.address-compares
// Both field addresses come from one pointer. Storing their difference
// cannot distinguish a reused allocation from a fresh one.
#include <stdint.h>
#include <stdlib.h>

struct pair { int tag, left, right; };
volatile uintptr_t distance;

int main(void) {
  struct pair *p = malloc(sizeof *p);
  if (!p) return 0;
  distance = (uintptr_t)&p->right - (uintptr_t)&p->left;
  free(p);
  return 0;
}
