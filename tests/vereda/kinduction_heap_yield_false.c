// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --k-step 2 --max-k-step 9
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --k-step 2 --max-k-step 9
// EXPECT: Checking base bound k = .* during historical read
// EXPECT-NOT: Solving inductive step
// EXPECT: ^FALSE_REACH$
#include <stdlib.h>
extern void reach_error(void);

struct node {
  struct node *next;
  unsigned a, b, c;
};

int main(void) {
  struct node first = {&first, 0, 1, 2}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    p->a = head->next->a + 1;
    p->b = head->next->b + 1;
    p->c = head->next->c + 1;
    head = p;
  }
  if (head->a + head->b + head->c != 11) reach_error();
}
