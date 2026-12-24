// RUN: -m32 --property unreach-call --no-scalar-reachability --unwind 8
// RUN: -m64 --property unreach-call --no-scalar-reachability --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The model sees a choice of formats. Every multiple of nine is divisible
// by three, so only the supported conversion and its %n can execute.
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
  int count = snprintf(out, sizeof(out), fmt, 7, &n);
  if (n != 1 || count != 1 || out[0] != '7' || out[1] != 0)
    reach_error();
}
