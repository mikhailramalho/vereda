// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node first = {&first, 0}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = malloc(sizeof *p), snapshot;
    if (!p) return 0;
    p->next = head;
    p->value = i;
    if (i == 5) {
      volatile size_t bytes = sizeof snapshot;
      memcpy(&snapshot, head, bytes);
      snapshot.next->value = 42;
      // Writing a different generation does not update head's contents.
      memcpy(&snapshot, head, bytes);
      if (snapshot.value != 42) reach_error();
    }
    head = p;
  }
  return 0;
}
