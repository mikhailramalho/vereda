// An unbounded foreign string cannot be checked by a finite scan.
// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: printf string without a bounded object
#include <stdio.h>
extern char *unknown_string(void);
int main(void) {
  printf("%1s", unknown_string());
}
