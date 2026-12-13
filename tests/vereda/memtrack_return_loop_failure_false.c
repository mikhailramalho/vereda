// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success=false
// EXPECT: ^FALSE_MEMTRACK$
// As memtrack_return_loop_failure.c, but a failure returns without putting
// the list in the global: once main returns, nothing points to it.
#include <stdlib.h>
struct node { struct node *next; };
struct node *kept;
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      return -1;
    n->next = head;
    head = n;
  }
  kept = head;
  return 0;
}
