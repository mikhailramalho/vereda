// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
#include <stdio.h>
#include <stdlib.h>
extern void reach_error(void);
// Old C prototype shared with the linked formatter.
extern unsigned __VERIFIER_nondet_uint();

struct record { char text[2]; int count; };

int main(void) {
  struct record first = {{0}, 0}, *p = &first;
  while (__VERIFIER_nondet_uint()) {
    struct record *q = malloc(sizeof *q);
    if (!q) break;
    if (snprintf(p->text, 2, "x%n", &p->count) != 1) reach_error();
    p = q;
  }
}
