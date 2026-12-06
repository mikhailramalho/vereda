// EXPECT: ^VERIFICATION UNKNOWN:
// A pointer input printed as a 32-bit register is invalid for cmpxchgq.
static void *slot;
int main(void) {
  void *old;
  __asm__ volatile("lock; cmpxchgq %k2,%1"
                   : "=a"(old), "+m"(*(volatile unsigned long *)&slot)
                   : "r"((void *)0), "0"((void *)0) : "memory");
}
