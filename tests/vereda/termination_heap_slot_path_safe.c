// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3
// EXPECT: ^TRUE$
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);

struct Box { unsigned tag; unsigned *value; };
struct Link { unsigned tag; struct Box *box; };

// A non-affine recurrence keeps the termination walk active.
static unsigned finish(unsigned k) {
  while (k)
    k = (k & 1) ? k - 1 : k / 2;
  return k;
}

static void fill(struct Link *link, unsigned n) {
  for (unsigned i = 0; i < n; ++i) {
    *link->box->value = i;
    *link->box->value += finish(2);
  }
}

int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p)
    return 0;
  struct Box box = {0, p};
  struct Link link = {0, &box};
  fill(&link, __VERIFIER_nondet_uint());
  free(p);
  return 0;
}
