// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct item { volatile int count; };

int main(void) {
  struct item *cur = malloc(sizeof *cur);
  if (!cur) return 0;
  cur->count = 0;
  while (__VERIFIER_nondet_uint()) {
    struct item *next = malloc(sizeof *next);
    if (!next) break;
    int v = cur->count;
    next->count = v + 1;
    if (v == 3)
      reach_error();
    free(cur);
    cur = next;
  }
  free(cur);
}
