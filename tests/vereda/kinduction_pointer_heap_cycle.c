// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

struct node {
  int value;
  struct node *next;
};

int main(void) {
  struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  if (!a || !b)
    return 0;
  a->value = 10;
  b->value = 15;
  a->next = b;
  b->next = a;
  struct node *p = a;
  for (unsigned i = 0; __VERIFIER_nondet_int(); ++i) {
    if (i == 9 && p->value < 10)
      reach_error();
    p = p->next;
  }
}
