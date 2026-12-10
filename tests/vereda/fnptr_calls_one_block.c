// Several calls through a pointer in one block, each taking the result of
// the one before: lowerCalls splits the block at each, last call first.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
static int inc(int x) { return x + 1; }
static int twice(int x) { return 2 * x; }
int main(void) {
  int (*p)(int) = __VERIFIER_nondet_int() ? inc : twice;
  int (*q)(int) = p == inc ? twice : inc;
  // inc first: ((1 + 1) * 2 + 1) * 2 = 10; twice first: ((1 * 2) + 1) * 2 + 1 = 7
  int r = q(p(q(p(1))));
  assert(r == (p == inc ? 10 : 7));
  assert(q(3) + p(3) == 10);
  return 0;
}
