// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// The same displacement is one past the shortest possible object.
// Recovering the owner must not suppress the bounds check.
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned char a[16], b[24], c[32], d[40];

__attribute__((noinline)) static unsigned char *field(uintptr_t base, uintptr_t off) {
  return (unsigned char *)(base + off);
}

int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  unsigned char *p = i == 0 ? a : i == 1 ? b : i == 2 ? c : d;
  *field((uintptr_t)p, 16) = 1;
}
