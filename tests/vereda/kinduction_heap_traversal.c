// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 3
// EXPECT: Inductive step unavailable: .*loading a pointer through a historical heap link
// EXPECT: ^VERIFICATION UNKNOWN
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { struct node *next; unsigned value; };
struct node *retained;
int main(void) {
  struct node *head = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    p->value = 7;
    if (head && head->next && head->next->value != 7) reach_error();
    head = p;
  }
  retained = head;
}
