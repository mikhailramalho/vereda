// Freeing a list the wrong way: n->next is read after free(n). The pointer
// to the second node comes from memory, and the check holds there; only
// the read of a freed node's field fails.
// RUN: -m64 --unwind 3 --multi-property
// RUN: -m32 --unwind 3 --multi-property
// RUN: --incremental-bmc
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.\d+\]  line 28  dereference failure: invalidated dynamic object$
// EXPECT-NOT: line 2[0-7]  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

struct node {
  int key;
  struct node *next;
};

int main(void) {
  struct node *second = malloc(sizeof(struct node));
  struct node *first = malloc(sizeof(struct node));
  if (!first || !second)
    return 0;
  second->key = 2;
  second->next = 0;
  first->key = 1;
  first->next = second;
  for (struct node *n = first; n;) {
    free(n);
    n = n->next;
  }
  return 0;
}
