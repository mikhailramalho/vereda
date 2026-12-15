// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 16
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 16
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
#include <stdlib.h>
void reach_error(void) { abort(); }

extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  unsigned long entry = __VERIFIER_nondet_ulong() & 14UL;
  unsigned long q = entry, sum = 0;
  for (unsigned i = 0; i < 4; ++i) {
    for (unsigned j = 0; j < 3; ++j) {
      // The inner step is even but the outer backedge changes parity.
      sum += (q << 1) | 3UL;
      q += 2;
    }
    ++q;
  }
  // With zero entry, rows start at 0, 7, 14, 21 and OR gives row
  // sums 21, 57, 105, 141. Addition would give 336 instead of 324.
  // Any allowed even entry adds 24*entry to both totals.
  int ok = sum == 24 * entry + 324UL;
  if (!ok)
    reach_error();
  return 0;
}
