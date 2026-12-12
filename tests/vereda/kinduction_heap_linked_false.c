// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// The default check set remains outside private heap induction (#1108, #1440).
// A delayed traversal observes an allocation retained from an earlier iteration.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
struct node { struct node *next; int value; };
int main(void) {
  struct node *head = 0;
  for (unsigned i = 0; i < 200; ++i) {
    struct node *p = malloc(sizeof(struct node));
    if (!p) return 0;
    p->next = head;
    p->value = 7;
    head = p;
    if (i == 100) {
      struct node *older = head->next;
      free(older);
      __VERIFIER_assert(older->value == 7);
    }
  }
}
