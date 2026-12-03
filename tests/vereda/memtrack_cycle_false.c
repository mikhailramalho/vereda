// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#764): two nodes point to each other, and the global
// that held the cycle drops it; each is held only by the other, lost one.
#include <stdlib.h>
struct node {
  struct node *next;
};
struct node *g;
int main(void) {
  struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  if (!a || !b) {
    free(a);
    free(b);
    return 0;
  }
  a->next = b;
  b->next = a;
  g = a;
  g = 0;
  return 0;
}
