// An MMIO read lowered from inline asm, through an "m" operand and through
// an address register, checks its pointer as a C read does: a freed object
// is an invalid dereference (#2225).
// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

static unsigned readl_m(const volatile void *addr) {
  unsigned ret;
  __asm__ __volatile__("movl %1,%0" : "=r"(ret) : "m"(*(volatile unsigned *)addr) : "memory");
  return ret;
}
static unsigned readl_r(const volatile void *addr) {
  unsigned ret;
  __asm__ __volatile__("movl (%1),%0" : "=r"(ret) : "r"(addr) : "memory");
  return ret;
}

int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p)
    return 0;
  *p = 3;
  free(p);
  return (__VERIFIER_nondet_int() ? readl_m(p) : readl_r(p)) == 3;
}
