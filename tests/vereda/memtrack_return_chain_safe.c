// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Twin of memtrack_return_chain_false.c: every node stays reachable.
#include <stdlib.h>
struct node { struct node *next; int v; };
void check(int v) { if (v < 0) abort(); }
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 5; ++i) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      exit(0);
    n->next = head;
    n->v = i;
    head = n;
  }
  for (struct node *p = head; p; p = p->next)
    check(p->v);
  while (head) {
    struct node *n = head->next;
    free(head);
    head = n;
  }
  return 0;
}
