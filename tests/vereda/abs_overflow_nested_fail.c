// A negation next to an abs keeps its own name: only the check of the value
// that abs itself negates is an overflow on abs. The run goes on past a
// failed check, so an outer check fails too.
// RUN: --ub-signed-overflow-check --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: overflow\.1\]\s+line 22\s+arithmetic overflow on abs
// EXPECT: overflow\.2\]\s+line 23\s+arithmetic overflow on neg
// EXPECT: overflow\.3\]\s+line 24\s+arithmetic overflow on neg
// EXPECT: overflow\.4\]\s+line 24\s+arithmetic overflow on abs
// EXPECT: overflow\.5\]\s+line 25\s+arithmetic overflow on abs
// EXPECT: overflow\.6\]\s+line 25\s+arithmetic overflow on abs
// EXPECT: overflow\.7\]\s+line 26\s+arithmetic overflow on abs
// EXPECT: overflow\.8\]\s+line 27\s+arithmetic overflow on abs
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern long __VERIFIER_nondet_long(void);
extern long long __VERIFIER_nondet_longlong(void);

int main(void) {
  int a = __VERIFIER_nondet_int();
  int b = abs(
      -a);
  int c = -abs(a);
  int d = abs(abs(a));
  long e = labs(__VERIFIER_nondet_long());
  long long f = llabs(__VERIFIER_nondet_longlong());
  return b + c + d + e == f;
}
