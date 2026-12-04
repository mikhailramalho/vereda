// RUN: -m32 --ub-pointer-check=false
// RUN: -m64 --ub-pointer-check=false
// EXPECT: ^VERIFICATION FAILED$
// The request is unsigned: casting SIZE_MAX to ssize_t must not leave
// only -1 and thereby prove the assertion by excluding successful reads.
#include <assert.h>
#include <stdint.h>
#include <unistd.h>
int main(void) {
  char b[1];
  ssize_t r = read(0, b, SIZE_MAX);
  assert(r == -1);
}
