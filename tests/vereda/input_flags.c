// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <sys/socket.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char b[2] = {7, 9};
  int flags = __VERIFIER_nondet_int();
  flags &= MSG_PEEK | MSG_DONTWAIT | MSG_WAITALL | MSG_OOB;
  ssize_t r = recvfrom(0, b, 1, flags, 0, 0);
  assert(r >= -1 && r <= 1);
  assert(b[1] == 9);
}
