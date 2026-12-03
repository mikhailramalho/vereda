// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#764): nodes linked into a global list through pointers
// read from memory stay held by it at exit; one unlinked node is freed.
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
  for (int i = 0; i < 3; ++i) {
    struct A *p = malloc(sizeof *p);
    if (p)
      add(&p->l, &head, head.next);
  }
  struct list *e = head.next;
  if (e != &head) {
    del(e);
    free((struct A *)((char *)e - __builtin_offsetof(struct A, l)));
  }
  return 0;
}
