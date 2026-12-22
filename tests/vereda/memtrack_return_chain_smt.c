// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 13 --k-step 1 --dump-smt-only
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 13 --k-step 1 --dump-smt-only
// EXPECT: check-sat
// EXPECT-NOT: reach#
// At each return of check the whole chain stays reachable through head.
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
