// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3 -DMERGE
// EXPECT: Loop invariant candidate .*cell\(i32,
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
unsigned x, y;
unsigned *left = &x, *right = &y;

__attribute__((noinline)) void advance(unsigned *p, unsigned *q) {
#ifdef MERGE
  unsigned delta;
  if (__VERIFIER_nondet_int()) {
    *p += 4;
    delta = 12;
  } else {
    *p += 2;
    delta = 6;
  }
  *q += delta;
#else
  if (__VERIFIER_nondet_int()) {
    *p += 4;
    *q += 12;
    return;
  }
  *p += 2;
  *q += 6;
#endif
}

int main(void) {
  x = 1;
  y = 5;
  while (__VERIFIER_nondet_int())
    advance(left, right);
  assert(y == 3 * x + 2);
}
