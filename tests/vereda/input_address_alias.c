// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The reported length is written before a truncated source address;
// its copy size remains an SSA value when the two outputs alias.
#include <assert.h>
#include <sys/socket.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return 0; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) { return 0; }
__attribute__((used)) unsigned int __VERIFIER_nondet_uint(void) { return 17; }
int main(void) {
  struct { socklen_t length; unsigned char tail[4]; } a = {1, {7,7,7,7}};
  recvfrom(0, 0, 0, 0, (struct sockaddr *)&a, &a.length);
  assert((a.length & ~255u) == 0);
  assert(a.tail[0] == 7 && a.tail[3] == 7);
}
