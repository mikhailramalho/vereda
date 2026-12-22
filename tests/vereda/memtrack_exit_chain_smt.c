// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 6 --k-step 1 --dump-smt-only
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 6 --k-step 1 --dump-smt-only
// EXPECT: check-sat
// EXPECT-NOT: declare-const \|reach#
// Every allocation failure keeps the entire chain reachable through head.
#include <stdlib.h>
struct node { struct node *next; };
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 5; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      exit(0);
    p->next = head;
    head = p;
  }
  exit(0);
}
