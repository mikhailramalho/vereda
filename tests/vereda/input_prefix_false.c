// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  char b[2] = {7, 7};
  ssize_t r = recv(0, b, 1, 0);
  __VERIFIER_assume(r == 1);
  assert(b[0] == 7);
}
