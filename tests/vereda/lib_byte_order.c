// ntohl, ntohs, htonl and htons swap the bytes on Vereda's little-endian
// targets, and two calls on one value agree: without models each call
// returned its own nondet value, so aws-c-common's byte_cursor_read_be16/32/64
// harnesses failed comparing two conversions of the same bytes (#756).
// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no body for function
#include <arpa/inet.h>
#include <stdint.h>
extern void __VERIFIER_assert(int);
extern uint32_t __VERIFIER_nondet_uint(void);
extern unsigned short __VERIFIER_nondet_ushort(void);

int main(void) {
  __VERIFIER_assert(ntohs(0x1234) == 0x3412 && htons(0x1234) == 0x3412);
  __VERIFIER_assert(ntohl(0x12345678u) == 0x78563412u && htonl(0x12345678u) == 0x78563412u);
  uint32_t l = __VERIFIER_nondet_uint();
  uint16_t s = __VERIFIER_nondet_ushort();
  __VERIFIER_assert(ntohl(htonl(l)) == l && ntohs(htons(s)) == s);
  __VERIFIER_assert(ntohs(s) == ntohs(s) && ntohl(l) == ntohl(l));
  return 0;
}
