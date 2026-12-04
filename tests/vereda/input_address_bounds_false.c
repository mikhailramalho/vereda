// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[1];
  unsigned char a[1];
  socklen_t n = 2;
  recvfrom(0, b, 1, 0, (struct sockaddr *)a, &n);
}
