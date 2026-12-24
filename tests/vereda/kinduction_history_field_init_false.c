// RUN: -m32 --property unreach-call --k-induction --max-k-step 5
// RUN: -m64 --property unreach-call --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
struct record { struct record *previous; int tag; };
int main(void) {
  struct record *head = NULL, *saved = NULL;
  for (unsigned i = 0; __VERIFIER_nondet_int(); ++i) {
    if (i == 3 && saved && saved->tag != 17)
      reach_error();
    struct record *p = calloc(1, sizeof *p);
    if (!p)
      return 0;
    p->previous = head;
    if (__VERIFIER_nondet_int())
      p->tag = 17;
    if (__VERIFIER_nondet_int())
      saved = head;
    head = p;
  }
}
