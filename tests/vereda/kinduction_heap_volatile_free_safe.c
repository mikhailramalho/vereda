// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct item { volatile int count; };

int main(void) {
  struct item *cur = malloc(sizeof *cur);
  if (!cur) return 0;
  cur->count = 1;
  while (__VERIFIER_nondet_uint()) {
    struct item *next = malloc(sizeof *next);
    if (!next) break;
    next->count = 1;
    int v = cur->count;
    if (v != 1)
      reach_error();
    free(cur);
    cur = next;
  }
  free(cur);
}
