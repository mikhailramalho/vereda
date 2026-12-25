// RUN: --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A function address split over two integer fields still names the function once
// rebuilt, while its low bits alone name none.
#include <assert.h>
int __VERIFIER_nondet_int(void);
int f0(void) { return 0; }
int f1(void) { return 1; }
int main(void) {
  int i = __VERIFIER_nondet_int();
  unsigned long a = (unsigned long)(i ? f1 : f0);
  struct { unsigned short low; unsigned long high; } part = {(unsigned short)a, a >> 16};
  int (*p)(void) = (int (*)(void))(part.high << 16 | part.low);
  assert(p() == !!i);
  int (*q)(void) = (int (*)(void))(unsigned long)(part.low & 4095);
  assert(q != f0 && q != f1);
  return 0;
}
