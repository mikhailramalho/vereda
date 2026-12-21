// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; };
__attribute__((noinline)) size_t unknown_size(void *p) {
  return __builtin_object_size(p, 0);
}
int main(void) {
  struct node first = {0}, *head = &first;
  unsigned count = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    if (unknown_size(head) != (size_t)-1) reach_error();
    head = p;
    ++count;
  }
  while (head != &first) {
    struct node *next = head->next;
    free(head);
    head = next;
  }
  return 0;
}
