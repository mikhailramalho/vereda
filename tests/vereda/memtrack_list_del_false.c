// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#764), as ldv-memsafety/memleaks_test13_2: a node is
// linked into a global list and unlinked without being freed. The links go
// through pointers read from memory, which hold the node only where they
// point to it.
#include <stdlib.h>
struct list {
  struct list *next, *prev;
};
struct list head = {&head, &head};
struct A {
  int data;
  struct list l;
};
static void add(struct list *n, struct list *prev, struct list *next) {
  next->prev = n;
  n->next = next;
  n->prev = prev;
  prev->next = n;
}
static void del(struct list *e) {
  struct list *prev = e->prev, *next = e->next;
  next->prev = prev;
  prev->next = next;
}
int main(void) {
  struct A *p = malloc(sizeof *p);
  if (p)
    add(&p->l, &head, head.next);
  struct list *e = head.next;
  if (e != &head)
    del(e);
  head.next = &head;
  head.prev = &head;
  return 0;
}
