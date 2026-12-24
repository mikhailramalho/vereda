// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --no-scalar-reachability
// EXPECT-NOT: during historical read
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);

struct node { struct node *next; unsigned value; };

static unsigned read_value(struct node *p) { return p->next->value; }

int main(void) {
  struct node first = {&first, 0}, *head = &first;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    p->value = read_value(head) & 7;
    if (p->value > 7) reach_error();
    head = p;
  }
}
