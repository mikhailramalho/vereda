// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node first = {0, 0}, *head = &first;
  unsigned count = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    unsigned old = 0;
    __atomic_compare_exchange_n(&head->value, &old, 1u, 0,
                                __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    p->value = old & 7u;
    if (p->value > 7u) reach_error();
    head = p;
    ++count;
  }
  while (head != &first) {
    struct node *next = head->next;
    free(head);
    head = next;
  }
  return 0;
}
