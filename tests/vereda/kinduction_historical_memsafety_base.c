// RUN: -m32 --incremental-bmc --k-induction --max-k-step 6 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 6 --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 6 --dump-smt-too --dump-dir . --property-file %S/properties/valid-memsafety.prp
// EXPECT: Historical observation is not modeled for the selected property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Pointer-domain choices must not delay the concrete memory-safety failure.
// The base must still reach the concrete use after free after the loop.
#include <stdlib.h>
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node *head = 0;
  for (unsigned i = 0; i < 3; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) {
      while (head) {
        struct node *next = head->next;
        free(head);
        head = next;
      }
      return 0;
    }
    p->next = head;
    p->value = head ? head->value + 1 : 0;
    head = p;
  }
  free(head);
  return *(volatile unsigned *)&head->value;
}
