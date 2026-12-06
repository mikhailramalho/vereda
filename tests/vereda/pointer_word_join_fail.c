// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
struct box { int *volatile pointer; };

int main(void) {
  int first = 7, second = 9;
  struct box *p = malloc(sizeof *p);
  if (!p) abort();
  p->pointer = &first;
  if (__VERIFIER_nondet_int())
    p->pointer = &second;
  if (p->pointer != &first)
    reach_error();
}
