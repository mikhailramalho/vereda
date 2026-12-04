// RUN: --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  char b[2];
  ssize_t r = read(0, b, 3);
  __VERIFIER_assume(r == 3);
}
