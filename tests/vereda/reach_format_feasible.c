// RUN: -m32 --property unreach-call --no-scalar-reachability --unwind 8
// RUN: -m64 --property unreach-call --no-scalar-reachability --unwind 8
// EXPECT: unmodelled buffered formatting conversion
// EXPECT: ^VERIFICATION UNKNOWN
// Both strings can be selected. The unsupported conversion precedes %n.
#include <stdio.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = __VERIFIER_nondet_int();
  const char *fmt = x % 3 == 0 ? "%d%n" : "%Q%d%n";
  if (x % 2 != 0)
    return 0;
  char out[8];
  int n;
  snprintf(out, sizeof(out), fmt, 7, &n);
}
