// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node first = {&first, 0}, *head = &first;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    if (head->next == head)
      p->value = head->value & 7;
    else
      p->value = head->next->value & 3;
    if (p->value > 7) reach_error();
    head = p;
  }
  return 0;
}
