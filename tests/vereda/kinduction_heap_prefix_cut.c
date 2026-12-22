// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --k-step 2 --max-k-step 3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --k-step 2 --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The unbounded prefix can store 32. Its open cut must survive a deeper step.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned shift; };

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  struct node *head = 0;
  for (unsigned i = 0; i < n; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    p->shift = i;
    head = p;
  }
  unsigned result = 0;
  for (; head; head = head->next)
    result += 1u << head->shift;
  return result;
}
