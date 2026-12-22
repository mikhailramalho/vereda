// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    struct record r = pack(head, head->next, head->data[0] & 7);
    r.second->data[0] = r.code;
    if (r.code > 7) reach_error();
    head = p;
  }
  return 0;
}
