// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[1];
  unsigned char a[2] = {7, 9};
  socklen_t n = 1;
  ssize_t r = recvfrom(0, b, 1, 0, (struct sockaddr *)a, &n);
  if (r == -1)
    assert(a[0] == 7 && n == 1);
}
