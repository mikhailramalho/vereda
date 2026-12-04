// RUN: --property valid-memcleanup --unwind 41
// RUN: --property valid-memsafety --unwind 41
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As malloc_failure_spins.c, but a call between the allocation and its test
// keeps the failure possible, so the failures reach the block that branches
// into the endless loop, and the walk drops their states there unmerged.
#include <stdlib.h>

struct node { int v; struct node *next; };
int calls;
void touch(void) { calls++; }

int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 40; ++i) {
    struct node *n = malloc(sizeof *n);
    touch();
    if (n == NULL) {
      while (1) {
      }
    }
    n->v = i;
    n->next = head;
    head = n;
  }
  head = 0;
  return 0;
}
