// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --k-step 1
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --k-step 1
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 4
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 4
// EXPECT: ^TRUE$
// The cycle stays rooted on every exit, including allocation failure.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
static struct node *root;

int main(void) {
  for (int i = 0; i < 3; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      return 0;
    if (root) {
      p->next = root->next;
      root->next = p;
    } else {
      root = p;
      p->next = p;
    }
    if (__VERIFIER_nondet_int()) {
#ifdef DROP_ROOT
      if (i == 1)
        root = 0;
#endif
      return 0;
    }
  }
  return 0;
}
