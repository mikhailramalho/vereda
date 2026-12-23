// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// The byte alias overlaps the link, so the original representation cannot
// be forwarded across the partial store.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
int main(void) {
  struct node *last = NULL;
  while (__VERIFIER_nondet_int()) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      abort();
    if (last) {
      last->next = p;
      unsigned char *byte = (unsigned char *)&last->next;
      unsigned char first = *(unsigned char *)&p;
      *byte = first ^ 1;
      if (*byte != first)
        ((volatile unsigned char *)p)[sizeof *p] = 0;
    }
    last = p;
  }
  abort();
}
