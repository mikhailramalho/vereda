// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The eighth successful callback violates safety. A refused inductive step
// must leave the base case checking later dispatcher iterations (issue 1373).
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
  p->value = tick == 7 ? 8 : 7;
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
