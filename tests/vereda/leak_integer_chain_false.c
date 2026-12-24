// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^FALSE_MEMTRACK$
// Cutting the chain loses the blocks behind it.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct node {
  uintptr_t next;
};
uintptr_t g;
int main(void) {
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      return 0;
    n->next = g;
    g = (uintptr_t)n;
  }
  ((struct node *)g)->next = 0;
  return 0;
}
