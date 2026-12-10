// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Integer output has a bounded count, even when its value is unknown (#1132).
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = __VERIFIER_nondet_int(), n = 0;
  printf("%d%n", x, &n);
  assert(n >= 0 && n <= 11);
  n = 0;
  printf("%hhd%n", x, &n);
  assert(n >= 0 && n <= 4);
  n = 0;
  printf("%hd%n", x, &n);
  assert(n >= 0 && n <= 6);
  n = 0;
  printf("%lld%n", (long long)x, &n);
  assert(n >= 0 && n <= 21);
  n = 0;
  printf("%zu%n", (size_t)(unsigned)x, &n);
  assert(n >= 0 && n <= (sizeof(size_t) == 4 ? 10 : 20));
  n = 0;
  printf("%#x%n", (unsigned)x, &n);
  assert(n >= 0 && n <= 10);
  n = 0;
  printf("%o%n", (unsigned)x, &n);
  assert(n >= 0 && n <= 11);
  n = 7;
  printf("head%+12.4d%n", x, &n);
  assert(n == 7 || n == 16);
  n = 0;
  printf("%*.*d%n", -8, 4, 7, &n);
  assert(n == 0 || (n >= 8 && n <= 11));
  n = 0;
  printf("%.*d%n", -1, x, &n);
  assert(n >= 0 && n <= 11);
  n = 0;
  printf("%#.0o%n", 0u, &n);
  assert(n >= 0 && n <= 12);
  n = 0;
  printf("%#.0x%n", 0u, &n);
  assert(n >= 0 && n <= 10);
  return 0;
}
