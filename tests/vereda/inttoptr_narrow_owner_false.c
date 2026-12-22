// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// Narrowing loses the high address bits. The cast back cannot recover
// the old pointer solely because the original offset was in bounds.
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned char a[16], b[24], c[32];

int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  unsigned char *p = i == 0 ? a : i == 1 ? b : c;
  uintptr_t base = (uintptr_t)p;
  if (base > UINT16_MAX)
    __VERIFIER_assert((unsigned char *)(uintptr_t)(uint16_t)(base + 1) == p + 1);
}
