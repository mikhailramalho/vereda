// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION FAILED
// The same header is called once outside a loop and through a wrapper in
// its body. A short outside call and a short inner call precede a long one.
#include <stdlib.h>
void reach_error(void) { exit(1); }
extern unsigned __VERIFIER_nondet_uint(void);

static void check(unsigned limit, unsigned tag) {
  unsigned x = 0;
  for (unsigned i = 0; i < 100000; ++i) {
    if (i == limit)
      return;
    if (__VERIFIER_nondet_uint())
      x = tag - x;
    if (i == 2 && x > 1)
      reach_error();
  }
}
static void wrapper(unsigned limit, unsigned tag) { check(limit, tag); }

int main(void) {
  wrapper(1, 1);
  for (unsigned j = 0; j < 2; ++j)
    wrapper(j ? 100000 : 1, 1);
  return 0;
}
