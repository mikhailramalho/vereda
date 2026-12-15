// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 16
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 16
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
#include <stdlib.h>
void reach_error(void) { abort(); }

extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  unsigned long entry = (__VERIFIER_nondet_ulong() & 14UL) | 1UL;
  unsigned long q = entry, sum = 0;
  for (unsigned i = 0; i < 12; ++i) {
    // The even backedge step cannot prove an even phi: its entry is odd.
    sum += (q << 1) | 3UL;
    q += 2;
  }
  // OR contributes 2*entry+4*i+1; addition would give two more.
  int ok = sum == 24 * entry + 276UL;
  if (!ok)
    reach_error();
  return 0;
}
