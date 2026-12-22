// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --k-step 2 --max-k-step 9
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --k-step 2 --max-k-step 9
// EXPECT-NOT: Inductive step k = 3 inconclusive \(historical allocation\)
// EXPECT: ^FALSE_OVERFLOW$
// The first loop retires at depth three. The fresh step for the second
// loop can now read an arbitrary old value. The exact base must catch
// the bad shift on the iteration after storing 32.
#include <stdlib.h>
extern short __VERIFIER_nondet_short(void);

struct node {
  short shift;
  struct node *next;
};

int main(void) {
  struct node first = {0}, *head = &first;
  unsigned sum = 0;
  unsigned count = (unsigned)__VERIFIER_nondet_short() % 3;
  for (unsigned i = 0; i < count; ++i)
    sum += __VERIFIER_nondet_short();
  for (unsigned j = 0; __VERIFIER_nondet_short(); ++j) {
    struct node *n = malloc(sizeof *n);
    if (!n) return 0;
    if (head) sum >>= (unsigned short)head->shift;
    n->next = head;
    n->shift = j == 4 ? 32 : 1;
    sum += n->shift;
    head = n;
  }
  return sum;
}
