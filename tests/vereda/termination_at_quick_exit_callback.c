// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// quick_exit runs the registered handler, which never returns, so counting
// it as an end of the process is right only while the registration is refused.
#include <stdlib.h>

static void handler(void) {
  for (;;) {
  }
}

int main(void) {
  at_quick_exit(handler);
  quick_exit(0);
}
