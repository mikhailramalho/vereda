// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
struct box { int *volatile pointer; };

int main(void) {
  int first = 7, second = 9;
  struct box *p = malloc(sizeof *p), *q = malloc(sizeof *q);
  if (!p || !q) abort();
  p->pointer = &first;
  q->pointer = &first;
  int *volatile *alias = __VERIFIER_nondet_int() ? &p->pointer : &q->pointer;
  *alias = &second;
  if (p->pointer != &first)
    reach_error();
}
