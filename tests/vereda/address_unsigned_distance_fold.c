// RUN: -m32 --dump-smt-only
// RUN: -m64 --dump-smt-only
// EXPECT: \(check-sat
// EXPECT-NOT: \(bvu(lt|le|gt|ge) [^()]*\((ite|bvsub) 
// Each form clang gives an unsigned distance bound folds away, with the
// constant on either side and >= rewritten as > c - 1.
#include <assert.h>
#include <stdint.h>

char a[3], b[7];

int main(void) {
  uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
  assert((x < y ? y - x : x - y) >= sizeof a);
  assert(x - y >= sizeof a);
  assert(!(x - y <= sizeof a - 1));
  assert(sizeof a - 1 < y - x);
  assert(!(sizeof a - 1 >= y - x));
  return 0;
}
