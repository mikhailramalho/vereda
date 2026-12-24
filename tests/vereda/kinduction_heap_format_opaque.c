// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --no-scalar-reachability
// EXPECT: inconclusive \(historical allocation\)
// EXPECT: ^VERIFICATION UNKNOWN
#include <stdio.h>
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char first[2] = "a", *p = first;
  while (__VERIFIER_nondet_uint()) {
    char *q = malloc(2);
    if (!q) break;
    q[0] = 'a';
    q[1] = 0;
    printf("%s", p);
    if ((__VERIFIER_nondet_uint() & 7) > 7) reach_error();
    p = q;
  }
}
