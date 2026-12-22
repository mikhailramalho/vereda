// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned char data[4]; };

// Return a packed SSA aggregate on both x86 ABIs.
struct record { struct node *first, *second; unsigned char code; };
__attribute__((swiftcall, noinline))
static struct record pack(struct node *p, struct node *q, unsigned char c) {
  return (struct record){p, q, c};
}

int main(void) {
  struct node first = {&first, {0}}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->next = head;
    struct record r = pack(head, head->next, i);
    if (r.code == 5 && r.first != r.second) reach_error();
    head = p;
  }
  return 0;
}
