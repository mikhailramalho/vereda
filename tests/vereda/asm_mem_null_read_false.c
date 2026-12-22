// An MMIO read lowered from inline asm checks its pointer as a C read does:
// a null pointer is an invalid dereference (#2225).
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: (?!unwinding|memory-leak|invalid-pointer-freed|free-non|invalidated-dynamic-object-freed).+$
static unsigned char readb(const volatile void *addr) {
  unsigned char ret;
  __asm__ __volatile__("movb %1,%0" : "=q"(ret) : "m"(*(volatile unsigned char *)addr) : "memory");
  return ret;
}

int main(void) { return readb((void *)0) == 7; }
