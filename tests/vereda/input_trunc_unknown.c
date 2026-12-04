// EXPECT: ^VERIFICATION UNKNOWN: unsupported: recv or recvfrom flags$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  char b[2];
  recv(0, b, 2, MSG_TRUNC);
}
