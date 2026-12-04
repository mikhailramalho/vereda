// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  ssize_t r = recvfrom(0, 0, 0, 0, 0, 0);
  assert(r == -1 || r == 0);
}
