// An MMIO write lowered from inline asm checks its pointer as a C write
// does: a freed object is an invalid dereference (#2225).
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: (?!unwinding|memory-leak|invalid-pointer-freed|free-non|invalidated-dynamic-object-freed).+$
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
