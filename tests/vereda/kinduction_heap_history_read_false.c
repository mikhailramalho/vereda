// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: Inductive step k = 1 inconclusive$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);

struct node { struct node *next; unsigned value; };

static unsigned read_value(struct node *p) { return p->next->value; }

int main(void) {
  struct node first = {&first, 0}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    p->value = i;
    // Two older generations share a site. Updating the newer one's
    // field leaves the older one's field unchanged.
    if (i == 5) {
      head->value = 42;
      if (read_value(head) != 42) reach_error();
    }
    head = p;
  }
}
