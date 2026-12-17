// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The stored integer is the address of y; x's address is never taken.
#include <stdlib.h>
void reach_error(void) { abort(); }

long a;
int main(void) {
  int x = 0, y = 0;
  a = (long)&y;
#if __SIZEOF_POINTER__ == 8
  __asm__ volatile("movq %0, %%rax\n\tmovl $1, (%%rax)" : : "m"(a) : "rax", "memory");
#else
  __asm__ volatile("movl %0, %%eax\n\tmovl $1, (%%eax)" : : "m"(a) : "eax", "memory");
#endif
  if (x != 0)
    reach_error();
}
