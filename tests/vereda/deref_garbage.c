// RUN: --property-file %S/properties/valid-memsafety.prp --unwind 3
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 3
// EXPECT: ^FALSE_DEREF$
// EXPECT: \[main\.invalid-pointer-dereference\.\d+\]  line 18 .*invalid pointer
// A pointer read from heap bytes nothing wrote holds no object (tree-2 in
// SV-COMP's heap-manipulation): following it fails where ASan stops, at the
// dereference, not later at a free. Null is still a value it may hold.
#include <stdlib.h>
struct node {
  struct node *next;
  int value;
};
int main(void) {
  struct node *head = malloc(sizeof *head), *n = head;
  if (!n)
    return 0;
  n->value = 1;
  while (n && n->value)
    n = n->next;
  free(head);
  return 0;
}
