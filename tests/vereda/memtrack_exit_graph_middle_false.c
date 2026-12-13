// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-step 1 --max-k-step 4 --force-malloc-success=false
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-step 1 --max-k-step 4 --force-malloc-success=false
// EXPECT: ^FALSE_MEMTRACK$
// Only the second loop failure exit drops the list; other exits retain it.
#define LOSE_ROOT
#include <stdlib.h>
struct node { struct node *next; };
struct node *head;
int main(void) {
  head = malloc(sizeof *head);
  if (!head) return 0;
  head->next = 0;
  for (int i = 0; i < 3; ++i) {
    struct node *n = malloc(sizeof *n);
    if (!n) {
#ifdef LOSE_ROOT
      if (i == 1) head = 0;
#endif
      exit(0);
    }
    n->next = head;
    head = n;
  }
  return 0;
}
