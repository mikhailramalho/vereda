// EXPECT: ^VERIFICATION UNKNOWN:
// The integer view must have the pointer's actual width.
#include <stdint.h>
static uint32_t word;
int main(void) {
  void *old;
  __asm__ volatile("lock; cmpxchgq %2,%1"
                   : "=a"(old), "+m"(word)
                   : "r"((void *)0), "0"((void *)0) : "memory");
}
