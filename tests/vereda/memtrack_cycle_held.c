// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#764): a cycle of three nodes and a chain behind it stay
// reachable from the global that holds one of them.
#include <stdlib.h>
struct node {
  struct node *next, *tail;
};
struct node *g;
int main(void) {
  struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b), *c = malloc(sizeof *c),
              *d = malloc(sizeof *d);
  if (!a || !b || !c || !d) {
    free(a);
    free(b);
    free(c);
    free(d);
    return 0;
  }
  a->next = b;
  b->next = c;
  c->next = a;
  c->tail = d;
  d->next = 0;
  g = b;
  return 0;
}
