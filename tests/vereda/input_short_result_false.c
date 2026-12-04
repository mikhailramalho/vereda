// EXPECT: ^VERIFICATION FAILED$
// A bad-checksum datagram can modify more bytes before the successful
// shorter datagram is returned. Descriptor state is not tracked.
#include <assert.h>
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return 1; }
__attribute__((used)) unsigned char __VERIFIER_nondet_uchar(void) { return 2; }
int main(void) {
  char b[3] = {7, 9, 11};
  read(0, b, 2);
  assert(b[1] == 9);
}
