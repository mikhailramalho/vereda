// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --k-step 2 --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --k-step 2 --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
#include <limits.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);

struct node { int value; struct node *next; };

int main(void) {
  struct node first = { INT_MAX - 1, 0 }, *head = &first;
  while (__VERIFIER_nondet_int()) {
    struct node *n = malloc(sizeof *n);
    if (!n) break;
    int prior = head->value;
    __VERIFIER_assume(prior < INT_MAX);
    n->value = prior + 1;
    n->next = head;
    head = n;
  }
  return 0;
}
