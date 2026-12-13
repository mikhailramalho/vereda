// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A second address can be hidden behind a full-width integer.
#include <stdint.h>
void drain(unsigned *a, uintptr_t v) {
  while (*a) {
    --*a;
    *(unsigned *)v = 100;
  }
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(a + 1, (uintptr_t)(a + 1));
  return 0;
}
