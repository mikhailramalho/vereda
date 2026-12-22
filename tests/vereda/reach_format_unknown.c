// RUN: --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT-NOT: No reachable error calls
// EXPECT: unmodelled buffered formatting conversion
// EXPECT: ^VERIFICATION UNKNOWN
#include <stdio.h>

int main(void) {
  char buf[16];
  sprintf(buf, "%Q");
}
