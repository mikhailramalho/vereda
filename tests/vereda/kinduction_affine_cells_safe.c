// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// RUN: -m32 --k-induction --max-k-step 3 -DARRAY
// RUN: -m64 --k-induction --max-k-step 3 -DARRAY
// RUN: -m32 --k-induction --max-k-step 3 -DESCAPED
// RUN: -m64 --k-induction --max-k-step 3 -DESCAPED
// EXPECT: Loop invariant candidate .*cell\(i32,
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The only comparison is after the loop. The scaled relation wraps.
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
#if defined(ARRAY)
unsigned a[5];
#define X a[1]
#define Y a[4]
#elif defined(ESCAPED)
unsigned x, y;
unsigned *left = &x, *right = &y;
__attribute__((noinline)) void advance(unsigned *p, unsigned *q) {
  *p += 2;
  *q += 6;
}
#define X x
#define Y y
#else
struct Pair { unsigned x, y; } pair;
#define X pair.x
#define Y pair.y
#endif

int main(void) {
  X = 1;
  Y = 5;
  while (__VERIFIER_nondet_int()) {
#ifdef ESCAPED
    advance(left, right);
#else
    X += 2;
    Y += 6;
#endif
  }
  assert(Y == 3 * X + 2);
}
