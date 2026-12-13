// RUN: -m32 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$

#include <stdlib.h>

void reach_error(void) { __builtin_trap(); }

struct node {
  struct node *next;
  int h;
};

int main(void) {
  struct node *head = NULL;
  for (int i = 0; i < 3; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      break;
    p->next = head;
    head = p;
    if (p->next)
      p->next->h = 1;
  }
  if (head)
    head->h = 1;

  // Update the middle allocation through a link from the newest one.
  if (head && head->next && head->next->next)
    head->next->h = 1;
  while (head) {
    if (head->h != 1)
      reach_error();
    struct node *next = head->next;
    free(head);
    head = next;
  }
  return 0;
}
