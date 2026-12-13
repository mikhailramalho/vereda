// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct Box { unsigned tag; unsigned *value; };
struct Link { unsigned tag; struct Box *box; };

static void step(struct Link *link) {
  unsigned *p = link->box->value;
  if (*p < 3)
    ++*p;
}

int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p)
    return 0;
  *p = 0;
  unsigned other = 0;
  struct Box a = {0, p}, b = {0, &other};
  struct Link link = {0, __VERIFIER_nondet_uint() ? &a : &b};
  while (__VERIFIER_nondet_uint()) {
    step(&link);
    if (*p > 3 || other > 3)
      reach_error();
  }
  free(p);
  return 0;
}
