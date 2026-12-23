// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
// Every new allocation is linked from the previous, still-live tail.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
struct node *head;
int main(void) {
  struct node *last = NULL;
  while (__VERIFIER_nondet_int()) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      abort();
    p->next = NULL;
    if (!last)
      head = p;
    else
#ifdef BAD
      last[1].next = p;
#else
      last->next = p;
#endif
    last = p;
  }
  abort();
}
