// RUN: -m64
// RUN: -m64 -DINDIRECT
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
static int value;
void update(int n) { value = n; }
void (*volatile target)(int) = update;
int main(void) {
#ifdef INDIRECT
  asm volatile("call *%1" : : "D"(42), "r"(target)
#else
  asm volatile("call update" : : "D"(42)
#endif
               : "rax", "rsi", "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc");
  assert(value != 42);
}
