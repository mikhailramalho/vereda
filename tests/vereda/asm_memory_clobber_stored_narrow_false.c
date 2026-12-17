// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
#include <stdlib.h>
void reach_error(void) { abort(); }

int x;
int main(void) {
  unsigned a = (unsigned)(long)&x;
#if __SIZEOF_POINTER__ == 8
  __asm__ volatile("movl %0, %%eax\n\tmovl $1, (%%rax)" : : "r"(a) : "rax", "memory");
#else
  __asm__ volatile("movl %0, %%eax\n\tmovl $1, (%%eax)" : : "r"(a) : "eax", "memory");
#endif
  if (x != 0)
    reach_error();
}
