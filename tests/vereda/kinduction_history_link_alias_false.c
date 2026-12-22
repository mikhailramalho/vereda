// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Historical observation: load
// EXPECT: ^FALSE_DEREF$
// A write to a does not initialise the older b from the same allocation site.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
int main(void) {
  struct node *a = NULL, *b = NULL;
  while (__VERIFIER_nondet_int()) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      abort();
    p->next = NULL;
    if (a && b) {
      a->next = p;
      if (!b->next)
        ((volatile unsigned char *)p)[sizeof *p] = 0;
    }
    b = a;
    a = p;
  }
  abort();
}
