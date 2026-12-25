// RUN: --property termination --max-k-step 20
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The handler sets the counter back, so the loop never ends.
#include <signal.h>
static int i;
static void h(int s) { i = 0; }
int main(void) {
  signal(SIGUSR1, h);
  for (i = 0; i < 10; i++)
    raise(SIGUSR1);
  return 0;
}
