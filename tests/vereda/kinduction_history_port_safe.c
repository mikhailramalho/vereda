// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned char data[4]; };

static void insw(int port, void *addr, unsigned long count) {
  __asm__ volatile ("rep; insw" : "+D"(addr), "+c"(count) : "d"(port));
}

static void outsw(int port, const void *addr, unsigned long count) {
  __asm__ volatile ("rep; outsw" : "+S"(addr), "+c"(count) : "d"(port));
}

int main(void) {
  struct node first = {&first, {0}}, *head = &first;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) return 0;
    p->next = head;
    insw(1, head->data, 1);
    outsw(1, head->data, 1);
    p->data[0] = head->data[1] & 7;
    if (p->data[0] > 7) reach_error();
    head = p;
  }
  return 0;
}
