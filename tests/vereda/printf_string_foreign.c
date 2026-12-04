// A foreign object-zero address is different from a known null pointer.
// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: printf string without a bounded object
#include <stdio.h>
#include <stdint.h>
int main(void) {
  printf("%1s", (char *)(uintptr_t)1);
}
