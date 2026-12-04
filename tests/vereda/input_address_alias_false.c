// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*main.assertion
// Copying the source address can overwrite the aliased returned length,
// even for an empty datagram. Endpoint values are not observable first.
#include <assert.h>
#include <sys/socket.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return 0; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) { return 0; }
__attribute__((used)) unsigned int __VERIFIER_nondet_uint(void) { return 17; }
int main(void) {
  socklen_t length = 1;
  recvfrom(0, 0, 0, 0, (struct sockaddr *)&length, &length);
  assert(length == 17);
}
