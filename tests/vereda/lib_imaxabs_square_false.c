// As lib_imaxabs_square, but the bound is one too large: 3037000500 squared
// is past INT64_MAX, so the square overflows for that value (#663).
// RUN: --property-file %S/properties/no-overflow.prp
// RUN: -m32 --property-file %S/properties/no-overflow.prp
// EXPECT: ^FALSE_OVERFLOW$
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>

extern long long __VERIFIER_nondet_longlong(void);

int main(void) {
  int64_t data = __VERIFIER_nondet_longlong();
  if (data > LLONG_MIN && imaxabs((intmax_t)data) <= 3037000500LL) {
    int64_t result = data * data;
    return result == 0;
  }
  return 0;
}
