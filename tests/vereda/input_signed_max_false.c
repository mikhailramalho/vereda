// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// A request above SSIZE_MAX still permits the largest signed result.
#include <limits.h>
#include <stdint.h>
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return LONG_MAX; }
int main(void) {
  char b[4];
  read(0, b + 2, SIZE_MAX);
}
