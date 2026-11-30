// Long double NaN results that do not fold (#603), each its own run: an
// invalid operation, where x87 gives the negative default NaN but the
// bit-vector encoding a positive one; two NaN operands, where x87 takes the
// larger significand but the encoding the first operand; a NaN subtrahend,
// whose sign the encoding flips but x87 keeps; a non-canonical operand (a
// pseudo-NaN); and a double NaN extended natively, whose bits are any
// NaN's.
// RUN: --dump-smt-only -DCASE=1
// RUN: --dump-smt-only -DCASE=2
// RUN: --dump-smt-only -DCASE=3
// RUN: --dump-smt-only -DCASE=4
// RUN: --dump-smt-only -DCASE=5
// RUN: --dump-smt-only -DCASE=6
// EXPECT: ^\(check-sat\)
// EXPECT-NOT: ^\(assert false\)
#include <math.h>
#include <stdint.h>
#include <string.h>
extern void __VERIFIER_assert(int);
union ld {
  long double x;
  struct {
    uint64_t sig;
    uint16_t se;
  } b;
};
long double zero, one, qa, qb, sa;
union ld pseudo;
double d;
void init(void) {
  zero = 0.0L;
  one = 1.0L;
  qa = __builtin_nanl("5");
  qb = -__builtin_nanl("9");
  sa = __builtin_nansl("3");
  memset(&pseudo, 0, sizeof pseudo);
  pseudo.b.se = 0x7fff;
  pseudo.b.sig = 5;
  d = __builtin_nan("5");
}
int main(void) {
  init();
#if CASE == 1
  long double r = zero / zero;
#elif CASE == 2
  long double r = sqrtl(-one);
#elif CASE == 3
  long double r = qa + qb;
#elif CASE == 4
  long double r = one - sa;
#elif CASE == 5
  long double r = pseudo.x + one;
#else
  long double r = d;
#endif
  union ld u; // its bits: LLVM turns isnan(sqrtl(x)) into x < 0
  memset(&u, 0, sizeof u);
  u.x = r;
  __VERIFIER_assert((u.b.se & 0x7fff) == 0x7fff);
  return 0;
}
