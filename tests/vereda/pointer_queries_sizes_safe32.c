// RUN: --unwind 5 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer into one of several blocks of different sizes: an empty one, a
// freed one, one allocated on some paths only and an array. Whether len bytes
// lie in a live block depends on the size and life of the one it points into,
// and neither a length nor an offset near the top of the range wraps around.
#include <assert.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int __VERIFIER_is_allocated(const void *, size_t);

int main(void) {
  int i = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (i < 0 || i > 3 || n < 0 || n > 9)
    return 0;
  char array[9];
  char *none = malloc(0), *freed = malloc(33), *some = 0;
  if (!none || !freed)
    return 0;
  free(freed);
  if (i == 2 && !(some = malloc(4)))
    return 0;
  char *blocks[4] = {none, freed, some, array};
  char *p = blocks[i];
  int expect = i == 0 ? n == 0 : i == 1 ? 0 : i == 2 ? n <= 4 : n <= 9;
  assert(!!__VERIFIER_is_allocated(p, n) == expect);
  assert(!__VERIFIER_is_allocated(p, (size_t)-1 - n));
  assert(!__VERIFIER_is_allocated(p - 1, n));
  return 0;
}
