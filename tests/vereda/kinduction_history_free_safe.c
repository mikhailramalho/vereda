// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { unsigned value; };
int main(void) {
  struct node *head = malloc(sizeof *head);
  if (!head) return 0;
  head->value = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->value = head->value & 7;
    free(head);
    head = p;
    if (head->value > 7) reach_error();
  }
  free(head);
  return 0;
}
