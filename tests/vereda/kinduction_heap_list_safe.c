// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 4
// MODE: FUTURE
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Earlier allocations survive the backedge and remain readable. Issue 1440.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node *head = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      break;
    p->next = head;
    p->value = 7;
    head = p;
    if (head->next && head->next->value != 7)
      reach_error();
  }
  while (head) {
    struct node *next = head->next;
    free(head);
    head = next;
  }
}
