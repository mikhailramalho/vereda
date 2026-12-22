// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A choice of bases and a runtime displacement below every object's end.
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned char a[16], b[24], c[32], d[40];

__attribute__((noinline)) static unsigned char *field(uintptr_t base, uintptr_t off) {
  return (unsigned char *)(off + base);
}

int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  unsigned char *p = i == 0 ? a : i == 1 ? b : i == 2 ? c : d;
  unsigned n = __VERIFIER_nondet_uint() & 15;
  __VERIFIER_assert(field((uintptr_t)p, n) == p + n);
  __VERIFIER_assert(field((uintptr_t)p + 4, (uintptr_t)-2) == p + 2);
}
