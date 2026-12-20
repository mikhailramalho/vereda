// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct node { struct node *next; int val; };

int main(void) {
  struct node *head = 0;
  unsigned step = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *n = malloc(sizeof *n);
    if (!n) break;
    n->next = head;
    n->val = (int)step;
    head = n;
    if (step == 3 && head->next && head->next->val == 2)
      reach_error();
    ++step;
  }
}
