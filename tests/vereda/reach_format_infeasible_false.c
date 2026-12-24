// RUN: -m32 --property unreach-call --no-scalar-reachability --unwind 8
// RUN: -m64 --property unreach-call --no-scalar-reachability --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Ruling out the unsupported conversion must leave the other path live.
#include <stdio.h>

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int x = __VERIFIER_nondet_int();
  const char *fmt = x % 3 == 0 ? "%d%n" : "%Q%d%n";
  if (x % 9 != 0)
    return 0;
  char out[8];
  int n = -1;
  snprintf(out, sizeof(out), fmt, 7, &n);
  if (n == 1 && out[0] == '7')
    reach_error();
}
