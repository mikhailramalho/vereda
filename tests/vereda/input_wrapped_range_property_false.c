// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// Filtering bounds checks must not add a safe-range assumption or clip
// the huge write to the remaining object capacity.
#include <assert.h>
#include <stdint.h>
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return -1; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) {
  return SIZE_MAX;
}
void reach_error(void);
int main(void) {
  char b[4] = {7,7,7,7};
  read(0, b + 3, SIZE_MAX);
  if (b[0] != 7)
    reach_error();
}
