// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char first[2] = "A", *p = first;
  int count;
  while (__VERIFIER_nondet_uint()) {
    char *q = malloc(2);
    if (!q) break;
    snprintf(q, 2, "%.1s%n", p, &count);
    if (count > 1 || (count == 1 && q[1])) reach_error();
    p = q;
  }
}
