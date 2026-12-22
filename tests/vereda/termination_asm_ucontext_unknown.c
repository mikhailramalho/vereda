// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// setcontext resumes after getcontext, so this never ends (#1388).
#include <ucontext.h>
ucontext_t ctx;
int main(void) {
  __asm__ __volatile__("call getcontext"
                       :
                       : "D"(&ctx)
                       : "memory", "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11");
  __asm__ __volatile__("call setcontext"
                       :
                       : "D"(&ctx)
                       : "memory", "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11");
  return 0;
}
