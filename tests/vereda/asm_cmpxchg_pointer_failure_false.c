// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
static int a, b, c;
int main(void) {
  void *slot = &a, *old;
  __asm__ volatile("lock; cmpxchgq %2,%1"
                   : "=a"(old), "+m"(*(volatile unsigned long *)&slot)
                   : "r"((void *)&c), "0"((void *)&b) : "memory");
  assert(slot == &c);
}
