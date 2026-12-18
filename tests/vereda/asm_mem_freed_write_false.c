// An MMIO write lowered from inline asm checks its pointer as a C write
// does: a freed object is an invalid dereference (#2225).
// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
#include <stdlib.h>

static void writel(unsigned val, volatile void *addr) {
  __asm__ __volatile__("movl %0,%1" : : "r"(val), "m"(*(volatile unsigned *)addr) : "memory");
}

int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p)
    return 0;
  free(p);
  writel(1, p);
  return 0;
}
