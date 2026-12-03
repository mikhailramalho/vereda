// RUN: --unwind 41 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^\[INFO\] Walk time: .*, 0 symbols,

// valid-memsafety checks the memory still tracked at exit, but not at
// abort: an allocation whose failure aborts at once is taken to succeed.
#include <stdlib.h>

struct node { int v; struct node *next; };

void *safe_malloc(size_t size) {
  void *p = malloc(size);
  if (!p)
    abort();
  return p;
}

int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 40; ++i) {
    struct node *n = safe_malloc(sizeof *n);
    n->v = i;
    n->next = head;
    head = n;
  }
  while (head) {
    struct node *next = head->next;
    free(head);
    head = next;
  }
  return 0;
}
