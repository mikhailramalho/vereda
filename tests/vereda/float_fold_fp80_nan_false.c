// float_fold_fp80_nan.c with bits x87 does not give: each assertion fails.
// RUN: --multi-property
// RUN: --multi-property --fp2bv -DFP2BV
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 9 checked, 0 passed, 9 failed, 0 not checked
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
static int is(long double x, uint16_t se, uint64_t sig) {
  union ld u;
  memset(&u, 0, sizeof u);
  u.x = x;
  return u.b.se == se && u.b.sig == sig;
}
long double zero, one, two, qa, qb, sa, sb;
double ds;
void init(void) {
  zero = 0.0L;
  one = 1.0L;
  two = 2.0L;
  qa = __builtin_nanl("5");
  qb = -__builtin_nanl("9");
  sa = __builtin_nansl("3");
  sb = -__builtin_nansl("7");
  ds = -__builtin_nans("7");
}
int main(void) {
  init();
  __VERIFIER_assert(is(qa + one, 0xffff, 0xc000000000000005ull));
  __VERIFIER_assert(is(sb / two, 0xffff, 0x8000000000000007ull));
  __VERIFIER_assert(is(sa - one, 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(sqrtl(sb), 0xffff, 0xc000000000000000ull));
  __VERIFIER_assert(is(floorl(qa), 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(nextafterl(sa, one), 0x7fff, 0x8000000000000003ull));
  __VERIFIER_assert(is(zero / zero, 0x7fff, 0xc000000000000000ull));
  __VERIFIER_assert(is(qa + qb, 0x7fff, 0xc000000000000005ull));
#ifdef FP2BV
  __VERIFIER_assert(is(ds, 0xffff, 0xc000000000000007ull));
#else
  __VERIFIER_assert(!isnan(qa * two));
#endif
  return 0;
}
