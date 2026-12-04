// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  char b[8] = {7, 7, 7, 7, 7, 7, 7, 7};
  ssize_t r = recv(0, b + 1, 6, 0);
  __VERIFIER_assume(r >= 0);
  assert(r <= 6);
  assert(b[0] == 7 && b[7] == 7);
}
