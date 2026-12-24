// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --folded-term-budget 0
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --folded-term-budget 0
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: (?s)(Inductive step k = 1 holds.*?){3}
// The return values of both calls feed the caller. The scalar loop
// checks must still hold for each of the two distinct inputs in main.
#include <stdlib.h>
void reach_error(void) { exit(1); }

static unsigned count(unsigned n, unsigned tag) {
  for (unsigned i = 0; i < n; ++i)
    if (i == 3 && tag == 4)
      reach_error();
  return tag;
}

static unsigned wrapper(unsigned n, unsigned tag) { return count(n, tag); }
#define PAIR(name, callee) \
  static unsigned name(unsigned n, unsigned tag) { \
    return callee(n, tag) + callee(n, tag); \
  }
PAIR(pair, wrapper)
PAIR(four, pair)
PAIR(eight, four)
PAIR(sixteen, eight)
PAIR(thirtytwo, sixteen)

int main(void) {
  if (thirtytwo(100, 1) + thirtytwo(100, 3) != 128)
    reach_error();
}
