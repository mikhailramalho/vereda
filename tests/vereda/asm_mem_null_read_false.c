// An MMIO read lowered from inline asm checks its pointer as a C read does:
// a null pointer is an invalid dereference (#2225).
// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
static unsigned char readb(const volatile void *addr) {
  unsigned char ret;
  __asm__ __volatile__("movb %1,%0" : "=q"(ret) : "m"(*(volatile unsigned char *)addr) : "memory");
  return ret;
}

int main(void) { return readb((void *)0) == 7; }
