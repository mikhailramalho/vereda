// RUN: -m64
// RUN: -m32
// RUN: -m64 --k-induction
// RUN: -m32 --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Incremental BMC checks the first open loop cut alone before the others.
// The cut of the building loop fails until the bound covers n <= 3; the
// cuts of the traversals must still be proved at that bound.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct node {
  struct node *next;
  unsigned v;
};
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 3)
    return 0;
  struct node *head = NULL;
  for (unsigned i = 0; i < n; i++) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      break;
    p->v = __VERIFIER_nondet_uint() % 4;
    p->next = head;
    head = p;
  }
  unsigned s = 0;
  for (struct node *p = head; p; p = p->next)
    s += p->v;
  __VERIFIER_assert(s <= 9);
  while (head) {
    struct node *next = head->next;
    free(head);
    head = next;
  }
  return 0;
}
