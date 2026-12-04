// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[1];
  struct sockaddr a;
  recvfrom(0, b, 1, 0, &a, 0);
}
