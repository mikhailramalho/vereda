// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[1];
  unsigned char a[1] = {7};
  socklen_t n = 0;
  recvfrom(0, b, 1, 0, (struct sockaddr *)a, &n);
  assert(a[0] == 7);
}
