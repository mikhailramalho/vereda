// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[1];
  struct sockaddr a;
  socklen_t n = 1;
  ssize_t r = recvfrom(0, b, 1, 0, &a, &n);
  if (r >= 0)
    assert(n <= 1);
}
