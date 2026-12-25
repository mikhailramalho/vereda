// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// RUN: -m64 -DQUICK --property=termination
// EXPECT: ^VERIFICATION SUCCESSFUL$
// _exit and quick_exit end the process as _Exit does: with no handler
// registered neither runs a function whose address is taken.
#include <stdlib.h>
#include <unistd.h>
#ifdef QUICK
#define _exit quick_exit
#endif

extern int __VERIFIER_nondet_int(void);
static int handler(void) { return 1; }
int (*volatile taken)(void) = handler;

int main(void) {
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < n; i++)
    if (i == 7)
      _exit(0);
  return taken == 0;
}
