// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// Both the second write and a fresh nondeterministic result are necessary.
#include <stdlib.h>
void reach_error(void) { exit(1); }
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned calls;
static void bump(void) { ++calls; }
static void update(void) { bump(); }
static unsigned choose(void) { return __VERIFIER_nondet_uint(); }
static unsigned sample(void) { return choose(); }

int main(void) {
  update();
  update();
  unsigned a = sample();
  unsigned b = sample();
  for (unsigned i = 0; i < 100; ++i)
    if (i == 3 && calls == 2 && a != b)
      reach_error();
}
