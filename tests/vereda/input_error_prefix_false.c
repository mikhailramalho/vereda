// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  char b[2] = {7, 9};
  ssize_t r = read(0, b, 2);
  __VERIFIER_assume(r == -1);
  assert(b[0] == 7);
}
