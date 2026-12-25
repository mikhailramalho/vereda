// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer moved in a heap block, then copied from there to a global.
#include <stdlib.h>
struct node {
  char *data;
} *head;
char *g;

int main(void) {
  head = malloc(sizeof *head);
  if (!head)
    return 0;
  head->data = malloc(8);
  if (head->data)
    head->data += 7;
  g = head->data;
  free(head);
  return 0;
}
