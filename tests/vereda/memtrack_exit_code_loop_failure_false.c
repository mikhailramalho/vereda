// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success=false
// EXPECT: ^FALSE_MEMTRACK$
// As memtrack_exit_code_loop_failure.c, but the second iteration drops the
// list before it, so a failure in the third exits with the first node lost.
#include <stdlib.h>
struct node { struct node *next; };
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      exit(i);
    n->next = i == 1 ? 0 : head;
    head = n;
  }
  abort();
}
