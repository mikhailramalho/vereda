// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12 --force-malloc-success=false
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12 --force-malloc-success=false
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node *head = 0;
  for (unsigned i = 0; i < 4; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    p->value = i;
    head = p;
  }
  unsigned count = 0;
  while (head) {
    struct node *next = head->next;
    count += head->value;
    free(head);
    head = next;
  }
  if (count > 6) reach_error();
}
