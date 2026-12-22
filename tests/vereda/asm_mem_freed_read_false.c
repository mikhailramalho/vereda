// An MMIO read lowered from inline asm, through an "m" operand and through
// an address register, checks its pointer as a C read does: a freed object
// is an invalid dereference (#2225).
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: (?!unwinding|memory-leak|invalid-pointer-freed|free-non|invalidated-dynamic-object-freed).+$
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
