// Unknown provenance keeps the plain-read checks, including a possible NULL.
// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION UNKNOWN
#include <stdio.h>
extern char *unknown_string(void);
int main(void) {
  printf("%1s", unknown_string());
}
