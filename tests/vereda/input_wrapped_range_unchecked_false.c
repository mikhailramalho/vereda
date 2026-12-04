// RUN: -m32 --ub-pointer-check=false
// RUN: -m64 --ub-pointer-check=false
// EXPECT: ^VERIFICATION FAILED$
// The full extent reaches byte zero after wrapping; neither endpoint
// touches it. Disabling checks must not clip the actual memory effect.
#include <assert.h>
#include <stdint.h>
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return -1; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) {
  return SIZE_MAX;
}
int main(void) {
  char b[4] = {7,7,7,7};
  read(0, b + 3, SIZE_MAX);
  assert(b[0] == 7);
}
