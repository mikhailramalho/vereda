// A byte swap changes a value whose two bytes differ (#756).
// EXPECT: ^VERIFICATION FAILED$
#include <arpa/inet.h>
#include <stdint.h>
extern void __VERIFIER_assert(int);
extern unsigned short __VERIFIER_nondet_ushort(void);

int main(void) {
  uint16_t s = __VERIFIER_nondet_ushort();
  __VERIFIER_assert(ntohs(s) == s);
  return 0;
}
