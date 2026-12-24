// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Outside the destination range C leaves the conversion undefined.
// Check glibc's long conversion and subsequent narrowing on both ABIs.
#include <assert.h>
#include <limits.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char src[] = "                                 0074270033045!";
  src[0] = __VERIFIER_nondet_int() ? ' ' : '\t';
  signed char x = 0;
  int n = -1;
  assert(sscanf(src, "%hhi%n", &x, &n) == 1);
  assert(x == (sizeof(long) == 4 ? -1 : 37) && n == 46);
  long long lo, hi;
  unsigned long long u;
  assert(sscanf("-9223372036854775809 184467440737095516160 -18446744073709551616",
                "%lld%lld%llu", &lo, &hi, &u) == 3);
  assert(lo == LLONG_MIN && hi == LLONG_MAX && u == ULLONG_MAX);
  assert(sscanf("-9223372036854775808 -1", "%lld%llu", &lo, &u) == 2);
  assert(lo == LLONG_MIN && u == ULLONG_MAX);
}
