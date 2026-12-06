// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 4
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 4
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-step 1 --max-k-step 4
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-step 1 --max-k-step 4
// EXPECT: ^FALSE_MEMTRACK$
// Losing the heap link on an early exit must survive a later exit's free.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
int main(void) {
  struct node *p = malloc(sizeof *p), *q = malloc(sizeof *q);
  if (!p || !q) { free(p); free(q); return 0; }
  p->next = q;
  q->next = 0;
  q = 0;
  for (int i = 0; i < 3; ++i) {
    if (__VERIFIER_nondet_int() || i == 2) {
      if (i == 0) p->next = 0;
      if (i == 2) { free(p->next); p->next = 0; }
      exit(0);
    }
  }
  return 0;
}
