// RUN: -m32 --k-induction --property=valid-memcleanup --force-malloc-success
// RUN: -m64 --k-induction --property=valid-memcleanup --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Replaying cleanup input
// EXPECT: ^TRUE$
// Every list is consumed. Clean private executions leave the symbolic proof necessary.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);

struct node {
  struct node *next;
  int value;
};

int main(void) {
  unsigned count = __VERIFIER_nondet_uint();
  if (count > 2)
    return 0;
  struct node *head = 0;
  for (unsigned i = 0; i < count; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p)
      for (;;) {}
    p->next = head;
    p->value = i;
    head = p;
  }
  while (head) {
    struct node *p = head;
    head = p->next;
    free(p);
  }
  return 0;
}
