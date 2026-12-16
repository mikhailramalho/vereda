// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
unsigned x, y;
unsigned *left = &x, *right = &y;

__attribute__((noinline)) void advance(unsigned *p, unsigned *q) {
  if (__VERIFIER_nondet_int()) {
    *p += 4;
    *q += 11;
    return;
  }
  *p += 2;
  *q += 6;
}

int main(void) {
  x = 1;
  y = 5;
  while (__VERIFIER_nondet_int())
    advance(left, right);
  assert(y == 3 * x + 2);
}
