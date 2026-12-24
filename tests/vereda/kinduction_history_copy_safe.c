// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1 --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned value; };
int main(void) {
  struct node first = {&first, 0}, *head = &first;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p), snapshot;
    if (!p) return 0;
    // Keep the bulk operation through LLVM's scalar replacement pass.
    volatile size_t bytes = sizeof snapshot;
    memcpy(&snapshot, head, bytes);
    p->next = head;
    p->value = snapshot.next->value & 7;
    if (p->value > 7) reach_error();
    head = p;
  }
  return 0;
}
