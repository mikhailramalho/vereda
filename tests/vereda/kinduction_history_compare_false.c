// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
struct node { struct node *next; volatile unsigned value; };
int main(void) {
  struct node first = {&first, 0}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    p->value = i;
    if (i == 5) {
      struct node *alias = head;
      alias->value = 42;
      if (head->next != alias && head->next->value != 42)
        reach_error();
    }
    head = p;
  }
  return 0;
}
