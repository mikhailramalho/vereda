// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 4
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 4$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A stateful callback retains allocations across dispatcher iterations. The
// property is true, but a header with only entry objects cannot model its heap.
// It stays UNKNOWN until arbitrary prior heaps are represented (#1440).
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { struct node *next; unsigned value; };
static struct node *head;
static unsigned tick;
static unsigned state = 7;
static void callback(void) {
  if (head && head->value != 7)
    reach_error();
  struct node *p = malloc(sizeof *p);
  if (!p)
    return;
  p->next = head;
  p->value = 7;
  head = p;
  state = head->value;
  tick = (tick + 1) % 8;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    switch (__VERIFIER_nondet_uint() & 1) {
    case 0: callback(); break;
    case 1: break;
    }
    if (state != 7)
      reach_error();
  }
  return 0;
}
