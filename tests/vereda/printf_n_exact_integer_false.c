// RUN: -m32 --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Preserve value-dependent digits, prefixes, precision, padding and narrowing.
#include <stdio.h>
#include <limits.h>
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
extern void reach_error(void);

static int decimal_digits(unsigned long long v) {
  return 1 + (v >= 10ull) + (v >= 100ull) + (v >= 1000ull)
    + (v >= 10000ull) + (v >= 100000ull) + (v >= 1000000ull)
    + (v >= 10000000ull) + (v >= 100000000ull) + (v >= 1000000000ull)
    + (v >= 10000000000ull) + (v >= 100000000000ull) + (v >= 1000000000000ull)
    + (v >= 10000000000000ull) + (v >= 100000000000000ull) + (v >= 1000000000000000ull)
    + (v >= 10000000000000000ull) + (v >= 100000000000000000ull)
    + (v >= 1000000000000000000ull) + (v >= 10000000000000000000ull);
}

int main(void) {
  unsigned long long v = __VERIFIER_nondet_ulonglong();
  unsigned x = (unsigned)(v % 1000);
  int d = 1 + (x >= 10) + (x >= 100);
  int n = -1, next = -1;
  printf("a%*u%n%n", -2, x, &n, &next);
  if ((n != -1 && n != 1 + (d < 2 ? 2 : d)) ||
      (n != -1 && next != n))
    reach_error();

  n = -1;
  printf("%#.0o%n", x, &n);
  int oct = 1 + (x >= 8) + (x >= 64) + (x >= 512);
  if (n != -1 && n != (x ? oct + 1 : 1))
    reach_error();
  n = -1;
  printf("%#08.3x%n", x, &n);
  if (n != -1 && n != 8)
    reach_error();

  signed char s = (signed char)x;
  int mag = s < 0 ? -(int)s : s;
  d = 1 + (mag >= 10) + (mag >= 100);
  n = -1;
  printf("%+.0hhd%n", (int)s, &n);
  if (n != -1 && n != 1 + (mag ? d : 0))
    reach_error();

  n = -1;
  printf("%#llx%n", v, &n);
  int hex = 1;
  // Every threshold is representable, including the top hexadecimal digit.
  hex += (v >= (1ull << 4)) + (v >= (1ull << 8)) + (v >= (1ull << 12));
  hex += (v >= (1ull << 16)) + (v >= (1ull << 20)) + (v >= (1ull << 24));
  hex += (v >= (1ull << 28)) + (v >= (1ull << 32)) + (v >= (1ull << 36));
  hex += (v >= (1ull << 40)) + (v >= (1ull << 44)) + (v >= (1ull << 48));
  hex += (v >= (1ull << 52)) + (v >= (1ull << 56)) + (v >= (1ull << 60));
  if (n != -1 && n != hex + (v ? 2 : 0))
    reach_error();

  n = -1;
  printf("%llu%n", v, &n);
  if (n != -1 && n != decimal_digits(v))
    reach_error();
  unsigned long long magnitude = (long long)v < 0 ? 0ull - v : v;
  n = -1;
  printf("%+lld%n", (long long)v, &n);
  if (n != -1 && n != 1 + decimal_digits(magnitude))
    reach_error();

  n = -1;
  printf("%ld%n", LONG_MIN, &n);
  if (n != -1 && n != (sizeof(long) == 8 ? 20 : 11))
    reach_error();
  n = -1;
  printf("%lld%n", LLONG_MIN, &n);
  if (n != -1 && n != 20)
    reach_error();
  n = -1;
  printf("%#x%n", 16u, &n);
  if (n == 4)
    reach_error();
  return 0;
}
