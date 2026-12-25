// RUN: -m32 --property termination --max-k-step 1 -DTYPE=char -DSTEP=3
// RUN: -m64 --property termination --max-k-step 1 -DTYPE=char -DSTEP=3
// RUN: -m32 --property termination --max-k-step 1 -DTYPE=int -DSTEP=1
// RUN: -m64 --property termination --max-k-step 1 -DTYPE=int -DSTEP=1
// RUN: -m32 --property termination --max-k-step 1 -DTYPE=int64_t -DSTEP=3
// RUN: -m64 --property termination --max-k-step 1 -DTYPE=int64_t -DSTEP=3
// EXPECT: ^TRUE$
// EXPECT: Object-offset orbits and loop bounds prove termination
// The accesses leave no byte between them, so a scan without end would reach
// every address, null included. The size of the object is not needed, and a
// large global elsewhere in the program does not matter.
#include <stddef.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
char other[sizeof(size_t) == 4 ? 3000000000u : 8];

static size_t find(const TYPE *p) {
  size_t i = 0;
  while (p[i])
    i += STEP;
  return i;
}

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 100)
    return 0;
  TYPE *a = __builtin_alloca(n * 3 * sizeof(TYPE));
  for (int i = 0; i < 3 * n; i++)
    a[i] = 1;
  a[3 * n - 3] = 0;
  other[0] = 1;
  return find(a) + find(a) != 2 * (3 * (size_t)n - 3);
}
