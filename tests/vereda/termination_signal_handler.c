// RUN: --property termination
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The termination proof sees the handler count.
#include <signal.h>
static int i;
static void h(int s) { ++i; }
int main(void) {
  signal(SIGUSR1, h);
  while (i < 10)
    raise(SIGUSR1);
  return 0;
}
