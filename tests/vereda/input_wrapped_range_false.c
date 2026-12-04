// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// Checking only endpoints misses a huge prefix that wraps its last
// offset back into the object. Force that error-copy shape explicitly.
#include <stdint.h>
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return -1; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) { return SIZE_MAX; }
int main(void) {
  char b[4];
  read(0, b + 2, SIZE_MAX);
}
