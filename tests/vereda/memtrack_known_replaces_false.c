// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#764): the store through e moves head's bytes, &p->l
// among them, into the arrays; head.next = &head replaces that byte, so
// head no longer holds the node.
#include <stdlib.h>
struct list {
  struct list *next, *prev;
};
struct list head = {&head, &head};
struct A {
  int data;
  struct list l;
};
int main(void) {
  struct A *p = malloc(sizeof *p);
  if (p)
    head.next = &p->l;
  struct list *e = head.next;
  e->prev = 0;
  head.next = &head;
  head.prev = &head;
  return 0;
}
