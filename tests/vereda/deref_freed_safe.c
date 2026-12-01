// Accesses before a free, through a new allocation after it, and a list
// freed the right way (next read before free) all pass.
// RUN: -m64 --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>

struct node {
  int key;
  struct node *next;
};

int main(void) {
  int *p = malloc(sizeof(int));
  if (!p)
    return 0;
  *p = 1;
  int r = *p;
  free(p);
  p = malloc(sizeof(int));
  if (!p)
    return 0;
  *p = 2;
  r += *p;
  free(p);
  struct node *second = malloc(sizeof(struct node));
  struct node *first = malloc(sizeof(struct node));
  if (!first || !second)
    return 0;
  second->key = 2;
  second->next = 0;
  first->key = 1;
  first->next = second;
  for (struct node *n = first; n;) {
    struct node *next = n->next;
    r += n->key;
    free(n);
    n = next;
  }
  return r;
}
