// The twin of the asm_mem_*_false tests: MMIO reads and writes lowered from
// inline asm on a live object, in bounds, are safe.
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>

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
static unsigned char readb(const volatile void *addr) {
  unsigned char ret;
  __asm__ __volatile__("movb %1,%0" : "=q"(ret) : "m"(*(volatile unsigned char *)addr) : "memory");
  return ret;
}
static void writel(unsigned val, volatile void *addr) {
  __asm__ __volatile__("movl %0,%1" : : "r"(val), "m"(*(volatile unsigned *)addr) : "memory");
}

int main(void) {
  unsigned *p = malloc(2 * sizeof *p);
  if (!p)
    return 0;
  writel(1, p + 1);
  unsigned r = readl_m(p + 1) + readl_r(p + 1) + readb(p);
  unsigned local = 0;
  writel(2, &local);
  r += readl_m(&local) + readl_r(&local);
  free(p);
  return r == 0;
}
