// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <sys/socket.h>
int main(void) {
  char b[2] = {7, 9};
  unsigned char a[4] = {1, 2, 3, 4};
  socklen_t n = 2;
  ssize_t r = recvfrom(0, b, 1, 0, (struct sockaddr *)a, &n);
  assert(b[1] == 9 && a[2] == 3 && a[3] == 4);
  if (r >= 0 && n < 2)
    assert(a[n] == (n == 0 ? 1 : 2));
}
