// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 16
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 16
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
#include <stdlib.h>
void reach_error(void) { abort(); }

extern unsigned short __VERIFIER_nondet_ushort(void);
extern short __VERIFIER_nondet_short(void);

int main(void) {
  unsigned short q = __VERIFIER_nondet_ushort() & 65534;
  short r = (short)((__VERIFIER_nondet_short() & 126) - 128);
  unsigned long z = 0, s = 0, ez = 0, es = 0;
  for (unsigned i = 0; i < 12; ++i) {
    // Zero extension and sign extension preserve the two low zero bits
    // after shifting. q wraps in its source width; r may cross zero
    // without signed overflow.
    z += ((unsigned long)q << 1) | 3UL;
    s += ((unsigned long)(long)r << 1) | 3UL;
    ez += 2UL * q + 3;
    es += 2UL * (unsigned long)(long)r + 3;
    q = (unsigned short)(q + 2);
    r = (short)(r + 2);
  }
  int ok = z == ez && s == es;
  if (!ok)
    reach_error();
  return 0;
}
