// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT-NOT: Inductive step unavailable
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
    if (head && head->value != 7) reach_error();
    head = p;
  }
  retained = head;
}
// Vereda: unmet EXPECT: Proved by k-induction
// MODE: FUTURE
// Vereda: verdict UNKNOWN
