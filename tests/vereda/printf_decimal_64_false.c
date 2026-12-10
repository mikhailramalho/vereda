// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The pieces of a 64-bit decimal conversion (#1326) join without a gap or a
// lost digit: 10^18 + 10^9 is written in full, so its text can be reached.
#include <stdio.h>
#include <string.h>
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
extern void reach_error(void);

int main(void) {
  char b[32];
  unsigned long long x = __VERIFIER_nondet_ulonglong();
  snprintf(b, sizeof b, "%llu", x);
  if (!strcmp(b, "1000000001000000000"))
    reach_error();
  return 0;
}
