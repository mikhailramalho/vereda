// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned char value; };
int main(void) {
  struct node first = {0, 0}, *head = &first;
  unsigned count = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    unsigned old = __atomic_fetch_or(&head->value, 1u, __ATOMIC_SEQ_CST);
    p->value = 0u;
    __atomic_store_n(&head->value, 9u, __ATOMIC_SEQ_CST);
    if (count >= 1 && __atomic_load_n(&head->value, __ATOMIC_SEQ_CST) == 9u) reach_error();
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
