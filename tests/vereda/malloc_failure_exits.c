// RUN: --unwind 41
// RUN: --unwind 41 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^\[INFO\] Walk time: .*, 0 symbols,

// Each allocation is tested at once, its failure exiting, so none fails:
// its result is stored to a local, or to a field of the node before, and
// loaded back for the test.
#include <stdlib.h>

extern void __VERIFIER_assert(int);
struct node { int v; struct node *next; };

int main(void) {
  struct node *head = malloc(sizeof *head);
  if (!head)
    exit(1);
  head->v = 0;
  head->next = 0;
  struct node *tail = head;
  for (int i = 1; i < 40; ++i) {
    tail->next = malloc(sizeof *tail);
    if (tail->next == NULL)
      abort();
    tail = tail->next;
    tail->v = i;
    tail->next = 0;
  }
  int sum = 0;
  for (struct node *p = head; p; p = p->next)
    sum += p->v;
  __VERIFIER_assert(sum == 780);
  return 0;
}
