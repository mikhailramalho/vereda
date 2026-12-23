// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^FALSE_MEMTRACK$
// EXPECT: Inductive step k = \d+ inconclusive \(same query as before\)
// The step of the short hash loop havocs the allocation loop before it, so
// its formula is the same at every bound and stays inconclusive; it is solved
// once more to learn that, then skipped. The base case alone decides the
// leak of the list once main drops its head.
#include <stdlib.h>
struct node {
  struct node *next;
  int key;
};
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 60; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      exit(1);
    n->key = i;
    n->next = head;
    head = n;
  }
  unsigned h = 0;
  int key = head->key;
  const unsigned char *p = (const unsigned char *)&key;
  for (unsigned len = sizeof(int); len-- != 0;)
    h = h * 33 + *p++;
  head = 0;
  return h == 7;
}
