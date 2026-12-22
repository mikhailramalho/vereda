// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --multi-property
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// EXPECT: function check
// The second node is lost before the walk, so check's first return leaks it.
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
  head->next = head->next->next;
  for (struct node *p = head; p; p = p->next)
    check(p->v);
  while (head) {
    struct node *n = head->next;
    free(head);
    head = n;
  }
  return 0;
}
