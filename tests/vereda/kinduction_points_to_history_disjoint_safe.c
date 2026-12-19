// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct node { struct node *next; int val; };
static int g1 = 1, g2 = 2;
static int *sel[2] = { &g1, &g2 };

int main(void) {
  struct node *head = 0;
  int *q = &g1;
  while (__VERIFIER_nondet_uint()) {
    struct node *n = malloc(sizeof *n);
    if (!n) break;
    n->next = head;
    n->val = 5;
    head = n;
    q = sel[__VERIFIER_nondet_uint() & 1u];
    // Pointer equality between two non-null pointers is uncovered for
    // historical tags, but PointsTo proves q cannot alias the malloc site.
    if (q != &g1 && q != &g2)
      reach_error();
  }
}
