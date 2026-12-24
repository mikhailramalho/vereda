// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; char data[4]; };

int main(void) {
  struct node first = {&first, {0}}, *head = &first;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    strncpy(p->data, head->data, 2);
    p->data[0] &= 7;
    if (p->data[0] > 7) reach_error();
    head = p;
  }
  return 0;
}
