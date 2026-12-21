// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <stdint.h>
extern void reach_error(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node first = {&first, 0}, *head = &first;
  struct node *temporary = malloc(sizeof *temporary);
  if (!temporary) return 0;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    p->value = i;
    uintptr_t released = (uintptr_t)temporary;
    free(temporary);
    temporary = malloc(sizeof *temporary);
    if (!temporary) return 0;
    temporary->value = 99;
    if (i == 5 && (uintptr_t)temporary == released &&
        head->next != head && head->next->value != 99)
      reach_error();
    head = p;
  }
  free(temporary);
  return 0;
}
