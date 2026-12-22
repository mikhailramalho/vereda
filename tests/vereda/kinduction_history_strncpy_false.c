// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; char data[4]; };

int main(void) {
  struct node first = {&first, {0}}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->next = head;
    if (i == 5) {
      char *older = head->next->data;
      strncpy(older, "a*", 3);
      if (older[1] == 42 && head->data[1] == 0) reach_error();
    }
    head = p;
  }
  return 0;
}
