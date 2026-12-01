// Juliet's int64_t square, good variant (CWE190 *_square_*_good): imaxabs
// bounds the value before squaring, so nothing overflows (#663).
// RUN: --property-file %S/properties/no-overflow.prp
// RUN: -m32 --property-file %S/properties/no-overflow.prp
// EXPECT: ^TRUE$
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>

extern long long __VERIFIER_nondet_longlong(void);

int main(void) {
  int64_t data = __VERIFIER_nondet_longlong();
  if (data > LLONG_MIN && imaxabs((intmax_t)data) <= sqrtl(LLONG_MAX)) {
    int64_t result = data * data;
    return result == 0;
  }
  return 0;
}
