// A foreign object-zero address is different from a known null pointer.
// MODE: KNOWNBUG
// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: invalid pointer
// EXPECT-NOT: ^VERIFICATION UNKNOWN
#include <stdio.h>
#include <stdint.h>
int main(void) {
  printf("%1s", (char *)(uintptr_t)1);
}
