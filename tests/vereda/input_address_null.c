// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[1];
  socklen_t n = 123;
  recvfrom(0, b, 1, 0, 0, &n);
  assert(n == 123);
}
