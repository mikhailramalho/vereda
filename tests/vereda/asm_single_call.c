// RUN: -m64
// RUN: -m64 -DINDIRECT
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>

long sum(long a, long b, long c, long d, long e, long f) {
  return a + 2*b + 3*c + 4*d + 5*e + 6*f;
}
long (*volatile target)(long, long, long, long, long, long) = sum;

int main(void) {
  register long e asm("r8") = 5;
  register long f asm("r9") = 6;
  long result;
#ifdef INDIRECT
  asm volatile("call *%1" : "=a"(result) : "r"(target),
#else
  asm volatile("callq sum" : "=a"(result) :
#endif
               "S"(2L), "D"(1L), "c"(4L), "d"(3L), "r"(e), "r"(f)
               : "r10", "r11", "memory", "cc");
  assert(result == 91);
}
