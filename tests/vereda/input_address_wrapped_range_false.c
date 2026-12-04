// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// The error path's payload and source-address lengths are independent.
// UINT_MAX bytes at offset two wrap the source endpoint on ILP32.
#include <limits.h>
#include <sys/socket.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return -1; }
__attribute__((used)) int __VERIFIER_nondet_int(void) { return 1; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) {
  return UINT_MAX;
}

int main(void) {
  char a[4];
  socklen_t n = UINT_MAX;
  recvfrom(0, 0, 0, 0, (struct sockaddr *)(a + 2), &n);
}
