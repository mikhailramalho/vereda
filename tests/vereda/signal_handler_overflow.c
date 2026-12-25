// RUN: --unwind 4 --property no-overflow
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The error is in the handler itself (#2558).
#include <signal.h>
static int g = 2147483646;
static void h(int k) { g = g + 1; }
int main(void) {
  signal(SIGUSR1, h);
  raise(SIGUSR1);
  return 0;
}
