// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#32): the head of a list is lost; the node after it is
// still pointed to by the head, so only the head is reported.
#include <stdlib.h>
struct node {
  struct node *next;
  int v;
};
struct node *g;
int main(void) {
  struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  if (!a || !b)
    return 0;
  b->next = 0;
  a->next = b;
  g = a;
  g = 0;
  return 0;
}
