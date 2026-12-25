// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// RUN: -m64 -DQUICK --property=termination
// EXPECT: ^VERIFICATION FAILED$
// Twin of termination_exit_callback_safe.c: the other branch loops.
#include <stdlib.h>
#include <unistd.h>
#ifdef QUICK
#define _exit quick_exit
#endif

extern int __VERIFIER_nondet_int(void);
static int handler(void) { return 1; }
int (*volatile taken)(void) = handler;
volatile int stay = 1;

int main(void) {
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < n; i++)
    if (i == 7)
      _exit(0);
  while (stay) {
  }
  return taken == 0;
}
