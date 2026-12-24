// RUN: --property unreach-call --k-induction --no-scalar-reachability
// EXPECT-NOT: No reachable error calls
// EXPECT: unmodelled buffered formatting conversion
// EXPECT: ^VERIFICATION UNKNOWN
#include <stdio.h>

int main(void) {
  char buf[16];
  sprintf(buf, "%Q");
}
