// An unlimited conversion must not acquire a bounded-string terminator guarantee.
// RUN: --unwind 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
int main(void) {
  char b[4] = {'x', 'x', 'x', 'z'};
  if (scanf("%s", b) == 1) printf("%s", b);
}
