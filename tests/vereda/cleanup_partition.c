// RUN: -m32 --k-induction --k-step 2 --max-k-step 7 --property=valid-memcleanup --force-malloc-success
// RUN: -m64 --k-induction --k-step 2 --max-k-step 7 --property=valid-memcleanup --force-malloc-success
// RUN: -m32 --k-induction --k-step 2 --max-k-step 7 --property=valid-memsafety --force-malloc-success
// RUN: -m64 --k-induction --k-step 2 --max-k-step 7 --property=valid-memsafety --force-malloc-success
// EXPECT: Checking remaining inputs outside \[0,
// EXPECT: Proved by exhaustive input partitions
// EXPECT: ^TRUE$
// The same input determines the list length and a later cleanup decision.
// Every list is consumed unless we deliberately keep the longest one.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);

struct node {
  struct node *next;
  int value;
};

int main(void) {
  unsigned count = __VERIFIER_nondet_uint();
  if (count > 5)
    return 0;
  struct node *head = NULL;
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
#ifdef MISS_LAST
    if (count >= 5)
      continue;
#endif
    free(p);
  }
  return 0;
}
