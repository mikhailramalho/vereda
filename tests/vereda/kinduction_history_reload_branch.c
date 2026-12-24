// RUN: -m32 --property unreach-call --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
struct record { struct record *previous; int tag; };
int main(void) {
  struct record *head = NULL, *saved = NULL;
  for (unsigned i = 0; __VERIFIER_nondet_int(); ++i) {
    if (i == 3 && saved) {
      struct record *old = saved->previous;
      if (__VERIFIER_nondet_int())
        __VERIFIER_nondet_int();
      if (old != saved->previous)
        reach_error();
    }
    struct record *p = malloc(sizeof *p);
    if (!p)
      return 0;
    p->previous = head;
    p->tag = 17;
    if (__VERIFIER_nondet_int())
      saved = head;
    head = p;
  }
}
