// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The tag and last are chosen independently from the same set.
#include <stdlib.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
struct record { struct record *previous; int tag; };
int main(void) {
  struct record *head = NULL;
  int last = 0;
  while (__VERIFIER_nondet_int()) {
    if (head && head->tag != last)
      reach_error();
    struct record *p = malloc(sizeof *p);
    if (!p)
      return 0;
    last = __VERIFIER_nondet_int() ? 17 : 21;
    p->previous = head;
    p->tag = __VERIFIER_nondet_int() ? 17 : 21;
    head = p;
  }
}
