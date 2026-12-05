// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
static int a, b;
int main(void) {
  void *slot = &a, *old;
  __asm__ volatile("lock; cmpxchgq %2,%1"
                   : "=a"(old), "+m"(*(volatile unsigned long *)&slot)
                   : "r"((void *)&b), "0"((void *)&a) : "memory");
  assert(old == &b);
}
